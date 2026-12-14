#include "common.hpp"
#include <cstdarg>
#include <cstdio>
#include <filesystem>
#include <winternl.h>

namespace gm {
void PumpDialogueInput() {
    static DialogueSpacePulse pulse;
    static DialogueKeyResult previous=DialogueKeyResult::Idle;
    auto request=dialogueSpace.Read();
    HWND window=gameWindow.load();
    bool allowed=window&&GetForegroundWindow()==window&&dialogueState==1&&
        (autoDialogueEnabled||skipDialogueEnabled)&&!menuVisible&&!menuHotkeyCapturing&&
        !automationHotkeyCapturing&&!autoDropHotkeyCapturing&&
        request.manualEpoch==collectionManualInputEpoch.load()&&
        !(GetAsyncKeyState(VK_LBUTTON)&0x8000)&&!(GetAsyncKeyState(VK_RBUTTON)&0x8000)&&
        !(GetAsyncKeyState(VK_CONTROL)&0x8000)&&!(GetAsyncKeyState(VK_MENU)&0x8000)&&
        !(GetAsyncKeyState(VK_SHIFT)&0x8000)&&!(GetAsyncKeyState(VK_LWIN)&0x8000)&&!(GetAsyncKeyState(VK_RWIN)&0x8000);
    auto send=[](bool release) {
        INPUT input{}; input.type=INPUT_KEYBOARD;
        input.ki.wScan=static_cast<WORD>(MapVirtualKeyW(VK_SPACE,MAPVK_VK_TO_VSC));
        input.ki.dwFlags=KEYEVENTF_SCANCODE|(release?KEYEVENTF_KEYUP:0);
        input.ki.dwExtraInfo=DialogueSpaceInputTag;
        return SendInput(1,&input,sizeof(input))==1;
    };
    auto result=pulse.Drive(GetTickCount64(),request,allowed,(GetAsyncKeyState(VK_SPACE)&0x8000)!=0,
        [&]{return send(false);},[&]{return send(true);});
    if(result==DialogueKeyResult::Pressed) Log("[DIALOGUE] v11 SPACE down; normal game input");
    if(result==DialogueKeyResult::Released) Log("[DIALOGUE] v11 SPACE up");
    if(result!=previous&&(result==DialogueKeyResult::PressFailed||result==DialogueKeyResult::ReleaseFailed))
        Log("[DIALOGUE] v11 SendInput failed: phase=%u Win32=%lu",unsigned(result),GetLastError());
    previous=result;
}
void PumpFishingInput() {
    static FishingMouseGuard guard;
    auto s=fishing.Read(); ULONGLONG now=GetTickCount64();
    HWND w=gameWindow.load(), foreground=GetForegroundWindow();
    bool fresh=s.observed&&now>=s.observed&&now-s.observed<=300;
    bool valid=autoReelEnabled&&!fishingInstantMode&&s.available&&fresh&&!menuVisible&&w&&foreground&&
        GetAncestor(w,GA_ROOT)==GetAncestor(foreground,GA_ROOT);
    bool wasHeld=guard.Held();
    auto send=[](DWORD flags) { INPUT input{}; input.type=INPUT_MOUSE; input.mi.dwFlags=flags; return SendInput(1,&input,sizeof(input))==1; };
    auto result=guard.Drive(now,s.generation,s.wantHold,valid,(GetAsyncKeyState(VK_LBUTTON)&0x8000)!=0,
        [&] { return send(MOUSEEVENTF_LEFTDOWN); },[&] { return send(MOUSEEVENTF_LEFTUP); });
    fishingMouseHeld=guard.Held();
    auto previous=fishingInputResult.exchange(result);
    if(!wasHeld&&guard.Held()) { ++fishingHoldsSent; Log("[FISH] Left mouse DOWN; auto reel #%u",fishingHoldsSent.load()); }
    if(wasHeld&&!guard.Held()) Log("[FISH] Left mouse UP; state=%s, foreground/stale/menu check=%d",s.stage.c_str(),valid);
    if(result!=previous&&result==FishInputResult::Manual) Log("[FISH] Manual left mouse already held; skipping this bite");
    if(result!=previous&&(result==FishInputResult::PressFailed||result==FishInputResult::ReleaseFailed))
        Log("[FISH] SendInput failed (%s), Win32=%lu",result==FishInputResult::PressFailed?"down":"up",GetLastError());
}
namespace {
constexpr UINT TickMessage=WM_APP+0x641;
std::atomic<bool> tickPending{false};
HANDLE instanceGuard{};
HMODULE audioSessionReference{};
bool SameClass(HWND window,const char* narrow) {
    wchar_t actual[128]{}; GetClassNameW(window,actual,128);
    wchar_t wanted[128]{}; if(!MultiByteToWideChar(CP_UTF8,0,narrow,-1,wanted,128)) return false;
    return !wcscmp(actual,wanted);
}
void Unlink(LIST_ENTRY* node) { node->Blink->Flink=node->Flink; node->Flink->Blink=node->Blink; }
// Remove the module from every loader list and erase its PE headers, so an
// enumerating scanner (Toolhelp, EnumProcessModules, PEB walk, header read)
// sees nothing. Must run AFTER the module is pinned: FROM_ADDRESS resolves
// through these very lists.
void HideSelfModule() {
    const auto base=reinterpret_cast<uintptr_t>(selfModule);
    if(!base) return;
    auto peb=NtCurrentTeb()->ProcessEnvironmentBlock;
    if(peb&&peb->Ldr) {
        auto head=&peb->Ldr->InLoadOrderModuleList;
        for(auto it=head->Flink;it&&it!=head;it=it->Flink) {
            auto entry=CONTAINING_RECORD(it,LDR_DATA_TABLE_ENTRY,InLoadOrderLinks);
            if(reinterpret_cast<uintptr_t>(entry->DllBase)!=base) continue;
            Unlink(&entry->InLoadOrderLinks);
            Unlink(&entry->InMemoryOrderLinks);
            Unlink(&entry->InInitializationOrderLinks);
            if(entry->FullDllName.Buffer&&entry->FullDllName.Length) {
                memset(entry->FullDllName.Buffer,0,entry->FullDllName.Length);
                entry->FullDllName.Length=0; entry->FullDllName.MaximumLength=0;
            }
            if(entry->BaseDllName.Buffer&&entry->BaseDllName.Length) {
                memset(entry->BaseDllName.Buffer,0,entry->BaseDllName.Length);
                entry->BaseDllName.Length=0; entry->BaseDllName.MaximumLength=0;
            }
            break;
        }
    }
    auto dos=reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    if(dos->e_magic!=IMAGE_DOS_SIGNATURE) return;
    auto nt=reinterpret_cast<IMAGE_NT_HEADERS*>(base+dos->e_lfanew);
    if(nt->Signature!=IMAGE_NT_SIGNATURE) return;
    DWORD size=nt->OptionalHeader.SizeOfHeaders;
    if(size<sizeof(IMAGE_DOS_HEADER)||size>0x2000) size=0x1000;
    DWORD old{};
    if(VirtualProtect(reinterpret_cast<void*>(base),size,PAGE_READWRITE,&old)) {
        memset(reinterpret_cast<void*>(base),0,size);
        VirtualProtect(reinterpret_cast<void*>(base),size,old,&old);
    }
}
void ReloadAudioSession() {
    HMODULE existing=GetModuleHandleW(L"AudioSes.dll");
    if(existing) {
        Log("[INFO] AudioSes.dll: releasing one existing module reference (%p)",existing);
        if(!FreeLibrary(existing)) Log("[WARN] AudioSes.dll FreeLibrary failed: %lu",GetLastError());
        else Log("[OK] AudioSes.dll reference released; module still resident=%s",GetModuleHandleW(L"AudioSes.dll")?"yes":"no");
    } else Log("[INFO] AudioSes.dll is not loaded; loading it from System32");
    wchar_t systemPath[32768]{};
    UINT length=GetSystemDirectoryW(systemPath,static_cast<UINT>(std::size(systemPath)));
    if(!length||length>=std::size(systemPath)) { Log("[ERROR] Cannot resolve System32 for AudioSes.dll"); return; }
    std::filesystem::path audio=std::filesystem::path(systemPath)/L"AudioSes.dll";
    audioSessionReference=LoadLibraryExW(audio.c_str(),nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(audioSessionReference) Log("[OK] AudioSes.dll loaded from System32: module=%p",audioSessionReference);
    else Log("[ERROR] AudioSes.dll reload failed: Win32 error %lu",GetLastError());
}
DWORD InitializeConsole() { return ERROR_SUCCESS; }
}
LRESULT CALLBACK MessageHook(int code,WPARAM removed,LPARAM data) {
    if(code>=0&&removed==PM_REMOVE) {
        auto msg=reinterpret_cast<MSG*>(data);
        if(msg->message==TickMessage&&msg->hwnd==gameWindow.load()) {
            msg->message=WM_NULL; RuntimeTick(); tickPending=false;
        }
    }
    return CallNextHookEx(nullptr,code,removed,data);
}
BOOL CALLBACK FindWindow(HWND window,LPARAM) {
    DWORD pid{}; GetWindowThreadProcessId(window,&pid);
    if(pid!=GetCurrentProcessId()||GetWindow(window,GW_OWNER)) return TRUE;
    if(!SameClass(window,OBFS("UnityWndClass"))&&!SameClass(window,OBFS("GmRenderHarness"))) return TRUE;
    gameWindow=window; return FALSE;
}
DWORD WINAPI Worker(void*) {
    wchar_t guardName[96]{};
    swprintf_s(guardName,L"Local\\%hs-%lu",OBFS("pp_guard"),GetCurrentProcessId());
    HANDLE guard=CreateMutexW(nullptr,FALSE,guardName);
    DWORD guardError=GetLastError();
    if(!guard||guardError==ERROR_ALREADY_EXISTS) {
        if(guard) CloseHandle(guard);
        if(guard) Log("[WARN] Duplicate DLL initialization blocked in PID=%lu",GetCurrentProcessId());
        else Log("[ERROR] Cannot create process instance guard: Win32 error %lu",guardError);
        return 0;
    }
    instanceGuard=guard;
    DWORD consoleError=InitializeConsole();
    threadStateIndex=TlsAlloc();
    if(threadStateIndex==TLS_OUT_OF_INDEXES) { Log("[ERROR] TlsAlloc failed; initialization stopped"); return 1; }
    // Pin while the loader list still resolves, then disappear from it.
    HMODULE pinned{};
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
        reinterpret_cast<LPCWSTR>(&Worker),&pinned))
        Log("[INFO] Module not registered with the loader; injector owns its lifetime");
    HideSelfModule();
    ReloadAudioSession();
    Log("starting, PID=%lu; Insert toggles panel",GetCurrentProcessId());
    bool installed=InstallGraphicsHooks(); startupReady=true;
    wchar_t eventName[96]{};
    swprintf_s(eventName,L"Local\\%hs-%lu",OBFS("pp_rdy"),GetCurrentProcessId());
    HANDLE ready=OpenEventW(EVENT_MODIFY_STATE,FALSE,eventName);
    if(ready) { SetEvent(ready); CloseHandle(ready); }
    if(!installed) { Log("Graphics hooks failed. No runtime commands will execute."); return 1; }
    HHOOK hook{}; HWND hookedWindow{};
    DWORD lastHookError{};
    ULONGLONG nextStatus=GetTickCount64()+10000;
    for(;;) {
        HWND w=gameWindow.load();
        if(!w||!IsWindow(w)) { gameWindow=nullptr; EnumWindows(FindWindow,0); w=gameWindow.load(); }
        if(w&&w!=hookedWindow) {
            tickPending=false;
            if(hook) UnhookWindowsHookEx(hook);
            DWORD thread=GetWindowThreadProcessId(w,nullptr);
            hook=SetWindowsHookExW(WH_GETMESSAGE,MessageHook,nullptr,thread);
            hookedWindow=hook?w:nullptr;
            if(hook) { lastHookError=0; Log("Main-thread dispatcher attached: TID=%lu, HWND=%p",thread,w); }
            else {
                DWORD error=GetLastError();
                if(error!=lastHookError) Log("[ERROR] Main-thread dispatcher hook failed: Win32 error %lu",error);
                lastHookError=error;
            }
        }
        PumpFishingInput();
        PumpDialogueInput();
        if(w&&hook&&!tickPending.exchange(true)) { if(!PostMessageW(w,TickMessage,0,0)) tickPending=false; }
        if(GetTickCount64()>=nextStatus) {
            nextStatus=GetTickCount64()+10000; LogGraphicsStatus();
            auto s=state.Read();
            if(!s.heartbeat) Log("[WAIT] No main-thread heartbeat yet");
            else if(!s.runtimeReady) Log("[WAIT] IL2CPP not ready: %s",s.error.empty()?s.status.c_str():s.error.c_str());
        }
        Sleep(esp.Settings().mask?8:50);
    }
}
}
BOOL WINAPI DllMain(HINSTANCE instance,DWORD reason,LPVOID) {
    if(reason==DLL_PROCESS_ATTACH) {
        static LONG started{};
        if(InterlockedCompareExchange(&started,1,0)!=0) return TRUE;
        gm::selfModule=instance; DisableThreadLibraryCalls(instance);
        HANDLE thread=CreateThread(nullptr,0,gm::Worker,nullptr,0,nullptr);
        if(thread) CloseHandle(thread);
    }
    return TRUE;
}
