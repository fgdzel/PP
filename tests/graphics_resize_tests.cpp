// Exercise the production renderer against local WARP swapchains only.
// No game process, native game APIs, injected DLL, or authentication requests.
#include "../src/graphics.cpp"
#include <thread>
#include <exception>
void require(bool ok,const char* name);
namespace {
bool nestedResize{};
unsigned resizeCallbacks{};
HRESULT STDMETHODCALLTYPE NativeResize(IDXGISwapChain* swap,UINT count,UINT w,UINT h,DXGI_FORMAT format,UINT flags) {
    ++resizeCallbacks;
    require(gm::resizeDepth==(nestedResize?2u:1u),"resize scope stays active inside DXGI including nested entry");
    require(!gm::renderer.context&&!gm::overlayActive,"resize releases overlay resources before native call");
    // Reproduce Present on a different thread in the gap between releasing
    // backbuffers and DXGI completing ResizeBuffers. It must not reinitialize.
    std::thread present([&] { gm::Render(swap,0); }); present.join();
    require(!gm::renderer.context&&!gm::overlayActive,"concurrent Present cannot reacquire old backbuffers during resize");
    gm::Render(swap,0);
    require(!gm::renderer.context,"same-thread callback cannot recreate renderer during resize");
    return swap->ResizeBuffers(count,w,h,format,flags);
}
HRESULT STDMETHODCALLTYPE NestedResize(IDXGISwapChain* swap,UINT count,UINT w,UINT h,DXGI_FORMAT format,UINT flags) {
    return gm::ResizeAlt(swap,count,w,h,format,flags);
}
HRESULT STDMETHODCALLTYPE NativeResize1(IDXGISwapChain3* swap,UINT count,UINT w,UINT h,DXGI_FORMAT format,UINT flags,
    const UINT* masks,IUnknown* const* queues) {
    require(gm::resizeDepth==1,"ResizeBuffers1 keeps the same render exclusion");
    gm::Render(swap,0);
    require(!gm::renderer.context,"ResizeBuffers1 blocks overlay recreation");
    return swap->ResizeBuffers1(count,w,h,format,flags,masks,queues);
}
HRESULT STDMETHODCALLTYPE ThrowingResize(IDXGISwapChain*,UINT,UINT,UINT,DXGI_FORMAT,UINT) {
    throw std::runtime_error("simulated resize exception");
}
void CheckRender(IDXGISwapChain* swap,int version) {
    gm::Render(swap,0);
    require(gm::renderer.context&&!gm::renderer.broken&&gm::overlayActive&&gm::renderer.version==version,
        "overlay renders again after native resize returns");
    require(ImGui::GetDrawData()&&ImGui::GetDrawData()->TotalVtxCount>0,"resized renderer submits menu geometry");
}
void Exercise(IDXGISwapChain* swap,HWND window,int version) {
    gm::gameWindow=window;
    gm::menuVisible=true;
    gm::originalResize=NativeResize; gm::originalResizeAlt=NativeResize; gm::originalResize1=NativeResize1;
    CheckRender(swap,version);
    for(unsigned i=0;i<6;++i) {
        // Windowed/borderless style changes and varying dimensions.
        SetWindowLongPtrW(window,GWL_STYLE,i%2?WS_POPUP:WS_OVERLAPPEDWINDOW);
        SetWindowPos(window,nullptr,0,0,800+i*32,600+i*16,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED);
        gm::Check(gm::Resize(swap,2,800+i*32,600+i*16,DXGI_FORMAT_R8G8B8A8_UNORM,0),"Test resize");
        require(gm::resizeDepth==0,"successful resize leaves no stuck pause");
        CheckRender(swap,version);
    }
    nestedResize=true; gm::originalResize=NestedResize;
    gm::Check(gm::Resize(swap,2,960,640,DXGI_FORMAT_R8G8B8A8_UNORM,0),"Nested resize");
    nestedResize=false; gm::originalResize=NativeResize;
    require(gm::resizeDepth==0,"nested DXGI resize unwinds all render pauses");
    CheckRender(swap,version);

    // A legitimate ResizeBuffers failure must permit recreation of the still
    // valid original backbuffers. Retain a reference deliberately to cause it.
    ComPtr<IUnknown> held; gm::Check(swap->GetBuffer(0,IID_PPV_ARGS(&held)),"Hold test buffer");
    HRESULT failed=gm::Resize(swap,2,1024,768,DXGI_FORMAT_R8G8B8A8_UNORM,0);
    require(FAILED(failed)&&gm::resizeDepth==0,"failed native resize propagates its result and releases render pause");
    held.Reset(); CheckRender(swap,version);
    gm::originalResize=ThrowingResize;
    bool caught=false;
    try { gm::Resize(swap,2,960,640,DXGI_FORMAT_R8G8B8A8_UNORM,0); } catch(const std::runtime_error&) { caught=true; }
    require(caught&&gm::resizeDepth==0,"exceptional native resize cannot leave overlay permanently paused");
    gm::originalResize=NativeResize;
    CheckRender(swap,version);
    if(version==12) {
        ComPtr<IDXGISwapChain3> s3; gm::Check(swap->QueryInterface(IID_PPV_ARGS(&s3)),"Swapchain3");
        ComPtr<ID3D12CommandQueue> queue=gm::renderer.queue;
        UINT masks[]={1,1,1}; IUnknown* queues[]={queue.Get(),queue.Get(),queue.Get()};
        gm::Check(gm::Resize1(s3.Get(),3,1000,700,DXGI_FORMAT_R8G8B8A8_UNORM,0,masks,queues),"ResizeBuffers1");
        require(gm::resizeDepth==0,"ResizeBuffers1 releases render pause");
        CheckRender(swap,version);
        require(gm::renderer.count==3,"DX12 recreation follows changed backbuffer count");
    }
    require(gm::ResetRenderer(),"renderer releases final GPU resources");
    require(reinterpret_cast<WNDPROC>(GetWindowLongPtrW(window,GWLP_WNDPROC))==DefWindowProcW,
        "resize and cleanup restore the original window procedure");
}
}
void TestGraphicsResize() {
    gm::threadStateIndex=TlsAlloc();
    require(gm::threadStateIndex!=TLS_OUT_OF_INDEXES,"graphics test TLS initialized");
    WNDCLASSW wc{}; wc.hInstance=GetModuleHandleW(nullptr); wc.lpfnWndProc=DefWindowProcW; wc.lpszClassName=L"IrisResizeRegression";
    require(RegisterClassW(&wc)!=0,"hidden graphics test class registered");
    HWND window=CreateWindowW(wc.lpszClassName,L"Iris resize regression",WS_OVERLAPPEDWINDOW,0,0,960,640,nullptr,nullptr,wc.hInstance,nullptr);
    require(window!=nullptr,"hidden graphics test window created");
    {
        DXGI_SWAP_CHAIN_DESC desc{}; desc.BufferDesc.Width=960; desc.BufferDesc.Height=640;
        desc.BufferDesc.Format=DXGI_FORMAT_R8G8B8A8_UNORM; desc.SampleDesc.Count=1;
        desc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT; desc.BufferCount=2; desc.OutputWindow=window;
        desc.Windowed=TRUE; desc.SwapEffect=DXGI_SWAP_EFFECT_DISCARD;
        ComPtr<IDXGISwapChain> swap; ComPtr<ID3D11Device> device; ComPtr<ID3D11DeviceContext> context;
        gm::Check(D3D11CreateDeviceAndSwapChain(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,D3D11_SDK_VERSION,
            &desc,&swap,&device,nullptr,&context),"D3D11 WARP");
        Exercise(swap.Get(),window,11);
    }
    {
        ComPtr<IDXGIFactory4> factory; gm::Check(CreateDXGIFactory1(IID_PPV_ARGS(&factory)),"DXGI factory");
        ComPtr<IDXGIAdapter> warp; gm::Check(factory->EnumWarpAdapter(IID_PPV_ARGS(&warp)),"DX12 WARP adapter");
        ComPtr<ID3D12Device> device; gm::Check(D3D12CreateDevice(warp.Get(),D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&device)),"DX12 WARP device");
        D3D12_COMMAND_QUEUE_DESC qd{}; ComPtr<ID3D12CommandQueue> queue;
        gm::Check(device->CreateCommandQueue(&qd,IID_PPV_ARGS(&queue)),"DX12 queue");
        DXGI_SWAP_CHAIN_DESC1 desc{}; desc.Width=960; desc.Height=640; desc.BufferCount=2;
        desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM; desc.SampleDesc.Count=1;
        desc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT; desc.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
        ComPtr<IDXGISwapChain1> swap;
        gm::Check(factory->CreateSwapChainForHwnd(queue.Get(),window,&desc,nullptr,nullptr,&swap),"DX12 swapchain");
        gm::queues[gm::Identity(swap.Get())]=queue;
        Exercise(swap.Get(),window,12);
        gm::queues.clear();
    }
    require(resizeCallbacks==16,"both graphics backends exercise normal nested and rejected resize callbacks");
    DestroyWindow(window); UnregisterClassW(wc.lpszClassName,wc.hInstance);
    gm::gameWindow=nullptr;
    TlsFree(gm::threadStateIndex); gm::threadStateIndex=TLS_OUT_OF_INDEXES;
}
