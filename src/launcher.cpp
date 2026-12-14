#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <tlhelp32.h>
#include <psapi.h>
#include <filesystem>
#include <iostream>
#include <string>

// Must stay in sync with OBFS("pp_rdy") in src/main.cpp.
static const wchar_t* kReadyPrefix=L"Local\\pp_rdy-";

uintptr_t RemoteModule(DWORD pid,const wchar_t* name) {
    HANDLE s=CreateToolhelp32Snapshot(TH32CS_SNAPMODULE|TH32CS_SNAPMODULE32,pid);
    if(s==INVALID_HANDLE_VALUE) return 0;
    MODULEENTRY32W e{sizeof(e)}; uintptr_t result{};
    for(BOOL ok=Module32FirstW(s,&e);ok;ok=Module32NextW(s,&e))
        if(!_wcsicmp(e.szModule,name)) { result=reinterpret_cast<uintptr_t>(e.modBaseAddr); break; }
    CloseHandle(s); return result;
}
uintptr_t MappedImage(HANDLE process,const wchar_t* name) {
    uintptr_t cursor=0; MEMORY_BASIC_INFORMATION info{}; void* previous{};
    while(VirtualQueryEx(process,reinterpret_cast<void*>(cursor),&info,sizeof(info))) {
        if(info.Type==MEM_IMAGE&&info.AllocationBase!=previous) {
            previous=info.AllocationBase; wchar_t mapped[32768]{};
            if(K32GetMappedFileNameW(process,info.AllocationBase,mapped,32768)) {
                auto leaf=wcsrchr(mapped,L'\\');
                if(leaf&&!_wcsicmp(leaf+1,name)) return reinterpret_cast<uintptr_t>(info.AllocationBase);
            }
        }
        uintptr_t next=reinterpret_cast<uintptr_t>(info.BaseAddress)+info.RegionSize;
        if(next<=cursor) break; cursor=next;
    }
    return 0;
}
bool InitializeLoader(HANDLE process) {
    auto local=GetModuleHandleW(L"ntdll.dll"); auto exitThread=GetProcAddress(local,"RtlExitUserThread");
    uintptr_t remote=MappedImage(process,L"ntdll.dll"); if(!remote||!exitThread) return false;
    auto entry=remote+reinterpret_cast<uintptr_t>(exitThread)-reinterpret_cast<uintptr_t>(local);
    HANDLE thread=CreateRemoteThread(process,nullptr,0,reinterpret_cast<LPTHREAD_START_ROUTINE>(entry),nullptr,0,nullptr);
    if(!thread) return false;
    bool ok=WaitForSingleObject(thread,30000)==WAIT_OBJECT_0; CloseHandle(thread); return ok;
}
static void RandomLeaf(wchar_t* out,size_t count) {
    LARGE_INTEGER q{}; QueryPerformanceCounter(&q);
    swprintf_s(out,count,L"%08lx%08lx%08lx.tmp",
        static_cast<unsigned long>(q.LowPart),static_cast<unsigned long>(GetTickCount()),
        static_cast<unsigned long>(GetCurrentProcessId()));
}
int wmain(int argc,wchar_t** argv) {
    std::filesystem::path game=argc>1?argv[1]:L"D:/Games/miHoYo Launcher/games/PetitPlanet Game/PetitPlanet.exe";
    wchar_t own[32768]{}; GetModuleFileNameW(nullptr,own,32768);
    auto directory=std::filesystem::path(own).parent_path();
    std::filesystem::path dll=directory/L"dxlayer.dll";
    if(!std::filesystem::is_regular_file(dll)) dll=directory/L"PetitPlanetGM.dll";
    if(!std::filesystem::is_regular_file(game)||!std::filesystem::is_regular_file(dll)) {
        std::wcerr<<L"Game or DLL missing. Drag the game EXE onto this program.\n"; return 1;
    }
    // Anonymous staging copy: the mapped file name no longer identifies the build.
    wchar_t tempDirectory[MAX_PATH]{}; wchar_t leaf[64]{};
    if(!GetTempPathW(MAX_PATH,tempDirectory)) { std::wcerr<<L"No temp path.\n"; return 1; }
    RandomLeaf(leaf,std::size(leaf));
    std::filesystem::path staged=std::filesystem::path(tempDirectory)/leaf;
    if(!CopyFileW(dll.c_str(),staged.c_str(),FALSE)) { std::wcerr<<L"Staging copy failed: "<<GetLastError()<<L"\n"; return 1; }
    game=std::filesystem::absolute(game); staged=std::filesystem::absolute(staged);
    std::wstring command=L"\""+game.wstring()+L"\"";
    if(argc>2) for(int i=2;i<argc;++i) command+=L" \""+std::wstring(argv[i])+L"\"";
    PROCESS_INFORMATION pi{}; STARTUPINFOW si{sizeof(si)};
    if(!CreateProcessW(game.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_SUSPENDED,nullptr,game.parent_path().c_str(),&si,&pi)) {
        std::wcerr<<L"Launch failed: "<<GetLastError()<<L"\n"; DeleteFileW(staged.c_str()); return 2;
    }
    auto finish=[&](bool success) {
        if(!success) TerminateProcess(pi.hProcess,1);
        else MoveFileExW(staged.c_str(),nullptr,MOVEFILE_DELAY_UNTIL_REBOOT);
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess); return success?0:3;
    };
    USHORT processMachine{},nativeMachine{};
    if(!IsWow64Process2(pi.hProcess,&processMachine,&nativeMachine)||processMachine!=IMAGE_FILE_MACHINE_UNKNOWN||nativeMachine!=IMAGE_FILE_MACHINE_AMD64) {
        std::cerr<<"Target must be x64.\n"; return finish(false);
    }
    if(!InitializeLoader(pi.hProcess)) { std::cerr<<"Target loader initialization failed.\n"; return finish(false); }
    wchar_t eventName[96]{};
    swprintf_s(eventName,L"%s%lu",kReadyPrefix,pi.dwProcessId);
    HANDLE ready=CreateEventW(nullptr,TRUE,FALSE,eventName);
    auto path=staged.wstring(); SIZE_T bytes=(path.size()+1)*sizeof(wchar_t);
    void* remote=VirtualAllocEx(pi.hProcess,nullptr,bytes,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
    auto loader=GetProcAddress(GetModuleHandleW(L"kernel32.dll"),"LoadLibraryW");
    HMODULE owner{};
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(loader),&owner);
    wchar_t ownerPath[MAX_PATH]{}; GetModuleFileNameW(owner,ownerPath,MAX_PATH);
    uintptr_t remoteBase=RemoteModule(pi.dwProcessId,std::filesystem::path(ownerPath).filename().c_str());
    if(!ready||!remote||!remoteBase||!WriteProcessMemory(pi.hProcess,remote,path.c_str(),bytes,nullptr)) {
        std::cerr<<"Unable to prepare DLL load: "<<GetLastError()<<"\n";
        if(ready) CloseHandle(ready); return finish(false);
    }
    uintptr_t entry=remoteBase+(reinterpret_cast<uintptr_t>(loader)-reinterpret_cast<uintptr_t>(owner));
    HANDLE thread=CreateRemoteThread(pi.hProcess,nullptr,0,reinterpret_cast<LPTHREAD_START_ROUTINE>(entry),remote,0,nullptr);
    if(!thread) { std::cerr<<"LoadLibrary thread failed.\n"; CloseHandle(ready); return finish(false); }
    DWORD wait=WaitForSingleObject(thread,30000),result{};
    GetExitCodeThread(thread,&result); CloseHandle(thread);
    if(wait!=WAIT_OBJECT_0) { std::cerr<<"DLL load timed out.\n"; CloseHandle(ready); return finish(false); }
    VirtualFreeEx(pi.hProcess,remote,0,MEM_RELEASE);
    if(!result||WaitForSingleObject(ready,30000)!=WAIT_OBJECT_0) { std::cerr<<"DLL could not initialize.\n"; CloseHandle(ready); return finish(false); }
    CloseHandle(ready);
    if(ResumeThread(pi.hThread)==DWORD(-1)) { std::cerr<<"Could not resume target.\n"; return finish(false); }
    std::cout<<"Layer loaded. PID="<<pi.dwProcessId<<"\n";
    return finish(true);
}
