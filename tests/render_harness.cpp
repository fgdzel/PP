// A real DX12 swapchain to validate overlay capture, GPU fences, resize and input.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <wrl/client.h>
#include <cstdio>
#include <stdexcept>
#include <filesystem>
#include <fstream>
#include <vector>
using Microsoft::WRL::ComPtr;
static UINT newWidth{},newHeight{};
LRESULT CALLBACK WndProc(HWND w,UINT m,WPARAM p,LPARAM l) {
    if(m==WM_DESTROY) { PostQuitMessage(0); return 0; }
    if(m==WM_SIZE&&p!=SIZE_MINIMIZED) { newWidth=LOWORD(l); newHeight=HIWORD(l); return 0; }
    return DefWindowProcW(w,m,p,l);
}
void check(HRESULT r) { if(FAILED(r)) throw std::runtime_error("DX12 harness failure"); }
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int) {
    try {
        WNDCLASSW wc{}; wc.hInstance=instance; wc.lpfnWndProc=WndProc; wc.lpszClassName=L"GmRenderHarness";
        RegisterClassW(&wc); HWND window=CreateWindowW(wc.lpszClassName,L"GM overlay DX12 validation",WS_OVERLAPPEDWINDOW|WS_VISIBLE,100,100,1100,760,nullptr,nullptr,instance,nullptr);
        ComPtr<IDXGIFactory4> factory; check(CreateDXGIFactory1(IID_PPV_ARGS(&factory)));
        ComPtr<ID3D12Device> device; check(D3D12CreateDevice(nullptr,D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&device)));
        D3D12_COMMAND_QUEUE_DESC qd{}; ComPtr<ID3D12CommandQueue> queue; check(device->CreateCommandQueue(&qd,IID_PPV_ARGS(&queue)));
        DXGI_SWAP_CHAIN_DESC1 sd{}; sd.BufferCount=2; sd.Format=DXGI_FORMAT_R8G8B8A8_UNORM; sd.SampleDesc.Count=1;
        sd.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT; sd.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
        ComPtr<IDXGISwapChain1> first; check(factory->CreateSwapChainForHwnd(queue.Get(),window,&sd,nullptr,nullptr,&first));
        ComPtr<IDXGISwapChain3> swap; check(first.As(&swap));
        D3D12_DESCRIPTOR_HEAP_DESC hd{}; hd.Type=D3D12_DESCRIPTOR_HEAP_TYPE_RTV; hd.NumDescriptors=2;
        ComPtr<ID3D12DescriptorHeap> heap; check(device->CreateDescriptorHeap(&hd,IID_PPV_ARGS(&heap)));
        ComPtr<ID3D12Resource> buffers[2]; D3D12_CPU_DESCRIPTOR_HANDLE views[2];
        auto targets=[&] { auto h=heap->GetCPUDescriptorHandleForHeapStart(); for(int i=0;i<2;++i) { check(swap->GetBuffer(i,IID_PPV_ARGS(&buffers[i]))); device->CreateRenderTargetView(buffers[i].Get(),nullptr,h); views[i]=h; h.ptr+=device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV); } };
        targets();
        ComPtr<ID3D12CommandAllocator> allocator; check(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&allocator)));
        ComPtr<ID3D12GraphicsCommandList> list; check(device->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,allocator.Get(),nullptr,IID_PPV_ARGS(&list))); check(list->Close());
        ComPtr<ID3D12Fence> fence; check(device->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fence))); HANDLE event=CreateEventW(nullptr,FALSE,FALSE,nullptr); UINT64 value{};
        auto wait=[&] { check(queue->Signal(fence.Get(),++value)); check(fence->SetEventOnCompletion(value,event)); if(WaitForSingleObject(event,3000)!=WAIT_OBJECT_0) throw std::runtime_error("GPU timed out"); };
        bool late=wcsstr(GetCommandLineW(),L"--late")!=nullptr;
        bool selfTest=wcsstr(GetCommandLineW(),L"--self-test")!=nullptr;
        bool renderOnly=wcsstr(GetCommandLineW(),L"--render-only")!=nullptr;
        bool duplicate=wcsstr(GetCommandLineW(),L"--duplicate")!=nullptr;
        wchar_t executable[32768]{}; GetModuleFileNameW(nullptr,executable,32768);
        auto directory=std::filesystem::path(executable).parent_path();
        unsigned frames{}; MSG msg{}; bool running=true;
        while(running) {
            if(selfTest) Sleep(10); // Hidden swapchains may ignore vsync; allow async hook initialization.
            while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)) { if(msg.message==WM_QUIT) running=false; TranslateMessage(&msg); DispatchMessageW(&msg); }
            if(!running) break;
            if(newWidth&&newHeight) { wait(); for(auto& b:buffers)b.Reset(); check(swap->ResizeBuffers(2,newWidth,newHeight,sd.Format,0)); targets(); newWidth=newHeight=0; }
            check(allocator->Reset()); check(list->Reset(allocator.Get(),nullptr));
            UINT index=swap->GetCurrentBackBufferIndex(); D3D12_RESOURCE_BARRIER barrier{};
            barrier.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION; barrier.Transition.pResource=buffers[index].Get(); barrier.Transition.Subresource=D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            barrier.Transition.StateBefore=D3D12_RESOURCE_STATE_PRESENT; barrier.Transition.StateAfter=D3D12_RESOURCE_STATE_RENDER_TARGET;
            list->ResourceBarrier(1,&barrier); const float color[]={.025f,.045f,.07f,1}; list->ClearRenderTargetView(views[index],color,0,nullptr);
            std::swap(barrier.Transition.StateBefore,barrier.Transition.StateAfter); list->ResourceBarrier(1,&barrier); check(list->Close());
            ID3D12CommandList* commands[]={list.Get()}; queue->ExecuteCommandLists(1,commands); check(swap->Present(1,0)); wait();
            // Exercise a second resize after the overlay has initialized.
            if(++frames==120) SetWindowPos(window,nullptr,0,0,1200,800,SWP_NOMOVE|SWP_NOZORDER);
            if(late&&frames==50) {
                // One deliberate reference for the DLL's requested one-release reload test.
                if(!LoadLibraryExW(L"AudioSes.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32)) throw std::runtime_error("AudioSes test preload failed");
            }
            if(late&&frames==60) {
                if(!LoadLibraryW((directory/L"PetitPlanetGM.dll").c_str())) throw std::runtime_error("Late DLL load failed");
            }
            if(duplicate&&frames==180) {
                auto copy=directory/L"PetitPlanetGM.DuplicateTest.dll";
                if(!CopyFileW((directory/L"PetitPlanetGM.dll").c_str(),copy.c_str(),FALSE)||!LoadLibraryW(copy.c_str()))
                    throw std::runtime_error("Duplicate DLL test load failed");
            }
            if(selfTest&&frames==400) PostMessageW(window,WM_KEYUP,VK_INSERT,0);
            if(selfTest&&(frames==360||frames==480)) {
                // Read actual GPU pixels after Present. Uniform background means no overlay was drawn.
                auto desc=buffers[index]->GetDesc(); D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint{};
                UINT64 bytes{}; device->GetCopyableFootprints(&desc,0,1,0,&footprint,nullptr,nullptr,&bytes);
                D3D12_HEAP_PROPERTIES hp{}; hp.Type=D3D12_HEAP_TYPE_READBACK;
                D3D12_RESOURCE_DESC rd{}; rd.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER; rd.Width=bytes; rd.Height=1;
                rd.DepthOrArraySize=rd.MipLevels=1; rd.SampleDesc.Count=1; rd.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
                ComPtr<ID3D12Resource> readback;
                check(device->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&rd,D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(&readback)));
                check(allocator->Reset()); check(list->Reset(allocator.Get(),nullptr));
                barrier.Transition.StateBefore=D3D12_RESOURCE_STATE_PRESENT; barrier.Transition.StateAfter=D3D12_RESOURCE_STATE_COPY_SOURCE;
                list->ResourceBarrier(1,&barrier);
                D3D12_TEXTURE_COPY_LOCATION src{},dst{}; src.pResource=buffers[index].Get(); src.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
                dst.pResource=readback.Get(); dst.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT; dst.PlacedFootprint=footprint;
                list->CopyTextureRegion(&dst,0,0,0,&src,nullptr);
                std::swap(barrier.Transition.StateBefore,barrier.Transition.StateAfter); list->ResourceBarrier(1,&barrier);
                check(list->Close()); queue->ExecuteCommandLists(1,commands); wait();
                unsigned char* pixels{}; D3D12_RANGE range{0,static_cast<SIZE_T>(bytes)}; check(readback->Map(0,&range,reinterpret_cast<void**>(&pixels)));
                size_t drawn{},hudPixels{};
                for(UINT y=80;y<600&&y<desc.Height;++y) for(UINT x=24;x<510&&x<desc.Width;++x) {
                    auto pixel=pixels+footprint.Offset+y*footprint.Footprint.RowPitch+x*4;
                    if(pixel[0]>15||pixel[1]>20||pixel[2]>27) ++drawn;
                }
                for(UINT y=10;y<45&&y<desc.Height;++y) for(UINT x=10;x<350&&x<desc.Width;++x) {
                    auto pixel=pixels+footprint.Offset+y*footprint.Footprint.RowPitch+x*4;
                    if(pixel[0]>40||pixel[1]>60||pixel[2]>60) ++hudPixels;
                }
                D3D12_RANGE noWrite{}; readback->Unmap(0,&noWrite);
                bool pixelsOk=(frames==360?drawn>5000:drawn==0)&&hudPixels>100;
                std::ofstream output(directory/(late?L"render-late-test.txt":L"render-early-test.txt"),frames==360?std::ios::out:std::ios::app);
                output<<(pixelsOk?"PASS":"FAIL")<<" DX12 GPU readback after resize; menu="<<(frames==360?"visible":"hidden")
                    <<"; panel pixels="<<drawn<<"; independent FPS HUD pixels="<<hudPixels<<"\n";
                output.close(); if(!pixelsOk) throw std::runtime_error("Panel / independent FPS HUD GPU readback failed");
                // Current builds deliberately disable AllocConsole. This mode
                // validates actual DLL loading/rendering without that legacy assertion.
                if(renderOnly) { if(frames==480) running=false; continue; }
                HANDLE console=CreateFileW(L"CONOUT$",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr);
                CONSOLE_SCREEN_BUFFER_INFO info{}; std::wstring consoleText;
                if(console!=INVALID_HANDLE_VALUE&&GetConsoleScreenBufferInfo(console,&info)) {
                    std::vector<wchar_t> chars(static_cast<size_t>(info.dwSize.X)*info.dwSize.Y); DWORD read{};
                    if(ReadConsoleOutputCharacterW(console,chars.data(),static_cast<DWORD>(chars.size()),COORD{0,0},&read))
                        consoleText.assign(chars.data(),read);
                }
                if(console!=INVALID_HANDLE_VALUE) CloseHandle(console);
                bool consoleOk=consoleText.find(L"[OK] DLL injected")!=std::wstring::npos&&consoleText.find(L"Overlay active")!=std::wstring::npos;
                bool duplicateOk=!duplicate||consoleText.find(L"Duplicate DLL initialization blocked")!=std::wstring::npos;
                bool audioOk=consoleText.find(L"AudioSes.dll loaded from System32")!=std::wstring::npos&&
                    (!late||consoleText.find(L"AudioSes.dll reference released")!=std::wstring::npos);
                std::ofstream consoleReport(directory/(late?L"console-late-test.txt":L"console-early-test.txt"));
                consoleReport<<(consoleOk&&duplicateOk&&audioOk?"PASS":"FAIL")<<" AllocConsole output; injected="<<consoleOk<<"; duplicate guard="<<duplicateOk<<"; AudioSes reload="<<audioOk<<"\n";
                consoleReport.close();
                if(!consoleOk||!duplicateOk||!audioOk) throw std::runtime_error("Console / duplicate guard / AudioSes reload test failed");
                if(frames==480) running=false;
            }
        }
        wait(); CloseHandle(event); return 0;
    } catch(const std::exception& e) { MessageBoxA(nullptr,e.what(),"Harness failure",MB_OK); return 1; }
}
