// Offscreen UI validation. No game process, injection, or native game calls.
#include "../src/common.hpp"
#include "../src/menu_ui.hpp"
#include "../src/menu_preferences.hpp"
#include "../src/display_text.hpp"
#include "imgui_internal.h"
#include "backends/imgui_impl_dx11.h"
#include <d3d11.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <filesystem>
#include <fstream>
#include <iostream>
using Microsoft::WRL::ComPtr;
void Check(HRESULT hr) { if(FAILED(hr)) throw std::runtime_error("Preview graphics operation failed"); }
void Png(const std::filesystem::path& path,ID3D11Device* device,ID3D11DeviceContext* context,ID3D11Texture2D* texture) {
    D3D11_TEXTURE2D_DESC desc{}; texture->GetDesc(&desc); desc.Usage=D3D11_USAGE_STAGING; desc.BindFlags=0; desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> copy; Check(device->CreateTexture2D(&desc,nullptr,&copy)); context->CopyResource(copy.Get(),texture);
    D3D11_MAPPED_SUBRESOURCE mapped{}; Check(context->Map(copy.Get(),0,D3D11_MAP_READ,0,&mapped));
    ComPtr<IWICImagingFactory> factory; Check(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)));
    ComPtr<IWICStream> stream; Check(factory->CreateStream(&stream)); Check(stream->InitializeFromFilename(path.c_str(),GENERIC_WRITE));
    ComPtr<IWICBitmapEncoder> encoder; Check(factory->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encoder)); Check(encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache));
    ComPtr<IWICBitmapFrameEncode> frame; Check(encoder->CreateNewFrame(&frame,nullptr)); Check(frame->Initialize(nullptr)); Check(frame->SetSize(desc.Width,desc.Height));
    WICPixelFormatGUID format=GUID_WICPixelFormat32bppBGRA; Check(frame->SetPixelFormat(&format));
    if(format!=GUID_WICPixelFormat32bppBGRA) throw std::runtime_error("Unexpected PNG pixel format");
    std::vector<BYTE> bgra(size_t(desc.Width)*desc.Height*4);
    for(UINT y=0;y<desc.Height;++y) for(UINT x=0;x<desc.Width;++x) {
        const auto* p=static_cast<const BYTE*>(mapped.pData)+size_t(y)*mapped.RowPitch+x*4;
        auto* q=bgra.data()+(size_t(y)*desc.Width+x)*4; q[0]=p[2]; q[1]=p[1]; q[2]=p[0]; q[3]=p[3];
    }
    Check(frame->WritePixels(desc.Height,desc.Width*4,static_cast<UINT>(bgra.size()),bgra.data()));
    Check(frame->Commit()); Check(encoder->Commit()); context->Unmap(copy.Get(),0);
}
#ifdef MENU_PREVIEW_DLL
extern "C" __declspec(dllexport) int RenderMenuPreviews(const wchar_t* directory) {
#else
int wmain(int argc,wchar_t** argv) {
    const wchar_t* directory=argc>=2 ? argv[1] : nullptr;
#endif
    try {
        if(!directory || !*directory) throw std::runtime_error("Expected an output directory");
        std::filesystem::path output=directory; std::filesystem::create_directories(output); Check(CoInitializeEx(nullptr,COINIT_MULTITHREADED));
        ComPtr<ID3D11Device> device; ComPtr<ID3D11DeviceContext> context;
        Check(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&device,nullptr,&context));
        D3D11_TEXTURE2D_DESC desc{}; desc.Width=1000; desc.Height=780; desc.ArraySize=desc.MipLevels=1; desc.SampleDesc.Count=1;
        desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM; desc.BindFlags=D3D11_BIND_RENDER_TARGET;
        ComPtr<ID3D11Texture2D> texture; ComPtr<ID3D11RenderTargetView> target;
        Check(device->CreateTexture2D(&desc,nullptr,&texture)); Check(device->CreateRenderTargetView(texture.Get(),nullptr,&target));
        ImGui::CreateContext(); auto& io=ImGui::GetIO(); io.IniFilename=nullptr; io.LogFilename=nullptr;
        io.DisplaySize=ImVec2(float(desc.Width),float(desc.Height)); io.DeltaTime=1.f/120;
        if(!gm::ui::LoadFonts()) throw std::runtime_error("Chinese font unavailable for preview");
        gm::ui::ApplyTheme(); if(!ImGui_ImplDX11_Init(device.Get(),context.Get())) throw std::runtime_error("Preview backend failed");
        gm::Snapshot snapshot; snapshot.runtimeReady=snapshot.playerReady=snapshot.fpsAvailable=true;
        snapshot.unstuckAvailable=snapshot.unstuckReady=true; snapshot.playerGuid=42; snapshot.playerSerial=1;
        snapshot.fpsRequested=snapshot.fpsUnlocked=true; snapshot.targetFrameRate=-1; snapshot.position={143.25f,9.75f,-62.5f};
        gm::fpsUnlockActive=true; gm::farPickupEnabled=true; gm::autoCollectTools=true; gm::autoEatFood=true;
        gm::autoReelEnabled=true; gm::fishingInstantReady=true;
        gm::miscReady=true;
        gm::autoDropReady=true;
        gm::CollectionAssistSnapshot assist; assist.toolAvailable=assist.eatAvailable=assist.staminaKnown=true; assist.stamina=38; gm::collectionAssist.Write(assist);
        gm::UidDisplayStatus uid; uid.available=true; gm::uidDisplay.Report(uid);
        gm::outfits.SetRuntime(true,true,false,true,100,true,{100,101},0,0,"Local outfit applied",GetTickCount64());
        gm::outfits.PublishCatalog({{100,0,"夏日连衣裙"},{101,0,"探险者外套"},{102,0,"草帽"}});
        gm::EspSettings esp; esp.mask=gm::EspAll; gm::esp.Configure(esp); gm::EspSnapshot world; world.available=true; gm::esp.Write(world);
        bool multilingualPreview=false;
        auto render=[&] {
            snapshot.heartbeat=GetTickCount64(); gm::state.Write(snapshot);
            ImGui_ImplDX11_NewFrame(); ImGui::NewFrame(); gm::DrawPanel("Preview");
            if(multilingualPreview) {
                ImGui::SetNextWindowPos(ImVec2(120,160)); ImGui::SetNextWindowSize(ImVec2(760,350));
                ImGui::Begin("Multilingual dynamic text",nullptr,ImGuiWindowFlags_NoTitleBar|ImGuiWindowFlags_NoResize);
                ImGui::TextUnformatted("Iris / 多语言动态文本"); ImGui::Separator(); ImGui::Spacing();
                for(const wchar_t* sample:{L"中文：玩家名称、菜谱与物品 / 繁體中文",
                    L"日本語：プレイヤー・料理・髙橋﨑",L"한국어: 플레이어 이름 / 요리 / 꽃봉오리",
                    L"Tiếng Việt: Nguyễn Đặng / Phở / Nấu ăn",
                    L"NFD → NFC: Tie\u0302\u0301ng Vie\u0323\u0302t"}) {
                    auto text=gm::DisplayUtf8(sample,int(wcslen(sample)));
                    ImGui::TextUnformatted(text.c_str()); ImGui::Spacing();
                }
                ImGui::End();
            }
            ImGui::Render();
            auto rtv=target.Get(); context->OMSetRenderTargets(1,&rtv,nullptr); const float background[]={.025f,.035f,.05f,1};
            context->ClearRenderTargetView(rtv,background); ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        };
        for(int i=0;i<125;++i) render();
#ifndef MENU_PREVIEW_DLL
        const bool verifyRestore=argc==3&&std::wstring(argv[2])==L"--verify-restore";
        const bool verifySave=argc==3&&std::wstring(argv[2])==L"--verify-save";
        gm::ui::MenuPreferences restoreFixture;
        if(verifyRestore) {
            auto restoredMenu=ImGui::FindWindowByName(gm::ui::MenuWindowName);
            if(!restoredMenu||restoredMenu->Size.x!=580.f||restoredMenu->Size.y!=540.f)
                throw std::runtime_error("Fresh process failed to restore resized menu dimensions");
            auto nearby=gm::collection.Settings();
            auto markers=gm::esp.Settings();
            auto savedUid=gm::uidDisplay.Settings();
            auto commands=gm::state.Drain();
            if(gm::ui::language!=gm::ui::Language::English||!nearby.enabled||nearby.radius!=12.5f||
                nearby.intervalMs!=333||gm::farPickupEnabled||gm::farPickupRadius!=42.25f||gm::automationHotkey!=VK_F8||gm::autoDropHotkey!=VK_F7||gm::autoDropEnabled||gm::autoDropIntervalMs!=12500||
                markers.mask!=(gm::EspBit(gm::EspKind::Tree)|gm::EspBit(gm::EspKind::WaterBud))||markers.maxDistance!=475.f||
                !(gm::farPickupMask.load()&gm::FarWaterMask)||
                gm::autoCollectTools||gm::autoEatFood||gm::autoReelEnabled||gm::fishingInstantMode||
                gm::fishingDelayMs!=155||!gm::zeroGravityEnabled||!gm::flightEnabled||!savedUid.enabled||savedUid.digits!="000000000123"||
                !gm::autoDialogueEnabled||!gm::skipDialogueEnabled||!gm::unlimitedBuildZoom||
                !gm::cardProbeEnabled||gm::autoCookEnabled||gm::autoCook.Settings().ingredient1!=10||
                gm::autoCook.Settings().ingredient2!=20||gm::autoCook.Settings().ware!=30||gm::autoCook.Settings().target!=15||gm::autoCook.Settings().recipe!=1001||
                commands.size()!=1||commands.front().action!=gm::Action::UnlockFps)
                throw std::runtime_error("Fresh process failed to restore saved settings");
            io.DisplaySize=ImVec2(500,400);
            for(int i=0;i<4;++i) render();
            if(restoredMenu->Pos.x<0||restoredMenu->Pos.y<0||
                restoredMenu->Pos.x+restoredMenu->Size.x>io.DisplaySize.x||
                restoredMenu->Pos.y+restoredMenu->Size.y>io.DisplaySize.y)
                throw std::runtime_error("Resized menu extends past a smaller viewport");
            std::cout<<"PASS saved menu size restored and fitted to a smaller viewport\n";
            ImGui_ImplDX11_Shutdown(); ImGui::DestroyContext(); CoUninitialize();
            std::cout<<"PASS fresh process restores settings; no time or teleport action is replayed\n";
            return 0;
        }
#endif
        gm::CookView cookPreview;
        cookPreview.ingredients={{10,35,"苹果 / Apple"},{20,60,"小麦 / Wheat"}};
        cookPreview.wares={{30,0,"煎锅 / Frying pan"},{31,0,"炖锅 / Cooking pot"}};
        cookPreview.ready=true; cookPreview.completed=3; cookPreview.target=15;
        cookPreview.status="Waiting for cooking result / 等待烹饪结果";
        cookPreview.catalogStatus="Learned recipes / 已解锁菜谱: 2";
        cookPreview.recipes={{1001,0,"清蒸鱼 / Steamed fish"},{1002,0,"蔬菜汤 / Vegetable soup"}};
        gm::autoCook.Write(cookPreview); gm::autoCook.Configure({10,20,30,15,1001});
        std::ofstream report(output/"layout-checks.txt");
        for(int language=0;language<2;++language) for(int page=0;page<int(gm::ui::Page::Count);++page) {
            gm::ui::language=static_cast<gm::ui::Language>(language); gm::ui::page=static_cast<gm::ui::Page>(page);
            for(int i=0;i<8;++i) render();
            auto name=std::string(language?"en-":"zh-")+std::to_string(page)+".png";
            Png(output/name,device.Get(),context.Get(),texture.Get());
            if(page==int(gm::ui::Page::Collection)) {
                ImGuiWindow* content=nullptr;
                for(auto w:ImGui::GetCurrentContext()->Windows)
                    if(w->Active&&strstr(w->Name,"page-content")) { content=w; break; }
                if(!content) throw std::runtime_error("Collection scroll area missing");
                ImGuiWindow* targets=nullptr;
                for(auto w:ImGui::GetCurrentContext()->Windows)
                    if(w->Active&&strstr(w->Name,"/collect-targets_")) { targets=w; break; }
                if(targets) {
                    ImGui::SetScrollY(content,targets->Pos.y-content->Pos.y+content->Scroll.y-12);
                    for(int i=0;i<4;++i) render();
                    Png(output/(language?"en-collection-groups.png":"zh-collection-groups.png"),device.Get(),context.Get(),texture.Get());
                }
                ImGui::SetScrollY(content,content->ScrollMax.y);
                for(int i=0;i<4;++i) render();
                Png(output/(language?"en-collection-helpers.png":"zh-collection-helpers.png"),device.Get(),context.Get(),texture.Get());
                ImGui::SetScrollY(content,0);
                for(int i=0;i<4;++i) render();
            }
            for(auto window:ImGui::GetCurrentContext()->Windows) if(window->Active&&!window->Hidden) {
                if(window->ScrollMax.x>1) throw std::runtime_error("Horizontal overflow in preview");
                report<<name<<" "<<window->Name<<" size="<<window->Size.x<<","<<window->Size.y<<" scroll="<<window->ScrollMax.x<<","<<window->ScrollMax.y<<"\n";
            }
        }
        // Drive actual ImGui input, without sending OS input or touching the game.
        auto click=[&](ImVec2 at) {
            io.AddMousePosEvent(at.x,at.y); render(); io.AddMouseButtonEvent(0,true); render(); io.AddMouseButtonEvent(0,false); render(); render();
        };
        auto window=ImGui::FindWindowByName(gm::ui::MenuWindowName);
        if(!window) throw std::runtime_error("Iris menu window was not rendered");
#ifndef MENU_PREVIEW_DLL
        gm::ui::page=gm::ui::Page::General; snapshot.unstuckReady=false;
        for(int i=0;i<8;++i) render();
        ImGuiWindow* unstuckCard=nullptr;
        for(auto w:ImGui::GetCurrentContext()->Windows)
            if(w->Active&&strstr(w->Name,"/unstuck_")) { unstuckCard=w; break; }
        if(!unstuckCard) throw std::runtime_error("Unstuck card missing");
        auto unstuckButton=ImVec2(unstuckCard->Pos.x+unstuckCard->Size.x/2,
            unstuckCard->Pos.y+ImGui::GetStyle().WindowPadding.y+ImGui::GetTextLineHeightWithSpacing()+ImGui::GetFrameHeight()/2);
        gm::state.Drain(); click(unstuckButton);
        if(!gm::state.Drain().empty()) throw std::runtime_error("Unstuck queued while character was unavailable");
        snapshot.unstuckReady=true; render(); click(unstuckButton);
        auto recovery=gm::state.Drain();
        if(recovery.size()!=1||recovery.front().action!=gm::Action::Unstuck||
            recovery.front().playerGuid!=42||recovery.front().playerSerial!=1)
            throw std::runtime_error("Unstuck button did not queue exactly one identity-bound recovery");
        click(unstuckButton);
        if(!gm::state.Drain().empty()) throw std::runtime_error("Unstuck button did not debounce repeat click");
        report<<"PASS unstuck button readiness, identity-bound action, and repeat-click debounce\n";
#endif
        gm::ui::language=gm::ui::Language::Chinese; gm::ui::page=gm::ui::Page::Esp; render();
        auto pos=window->Pos; float right=window->Size.x-ImGui::GetStyle().WindowPadding.x;
        click(ImVec2(pos.x+right-161+54+3+24,pos.y+ImGui::GetStyle().WindowPadding.y+17));
        if(gm::ui::language!=gm::ui::Language::English||gm::ui::page!=gm::ui::Page::Esp) throw std::runtime_error("Live language switch failed");
#ifndef MENU_PREVIEW_DLL
        if(verifySave) {
            gm::ui::MenuPreferences saved;
            const auto path=gm::ui::MenuPreferencesPath();
            if(!gm::ui::ReadMenuPreferences(path,saved)||!saved.english)
                throw std::runtime_error("Language click did not save the preferences immediately");
            click(ImVec2(pos.x+right-161+27,pos.y+ImGui::GetStyle().WindowPadding.y+17));
            if(!gm::ui::ReadMenuPreferences(path,saved)||saved.english)
                throw std::runtime_error("Second language click did not update the preferences");
            click(ImVec2(pos.x+right-161+54+3+24,pos.y+ImGui::GetStyle().WindowPadding.y+17));
            gm::automationHotkeyCapturedValue=VK_F8; gm::automationHotkeyCaptured=true; render();
            if(gm::automationHotkey!=VK_F8||!gm::ui::ReadMenuPreferences(path,saved)||saved.automationHotkey!=VK_F8)
                throw std::runtime_error("Automation binding was not applied and saved outside its page");
            const unsigned menuKey=gm::menuHotkey;
            gm::menuHotkeyCapturedValue=VK_F8; gm::menuHotkeyCaptured=true; render();
            gm::automationHotkeyCapturedValue=menuKey; gm::automationHotkeyCaptured=true; render();
            if(gm::menuHotkey!=menuKey||gm::automationHotkey!=VK_F8)
                throw std::runtime_error("Conflicting menu/automation bindings were accepted");
            gm::autoDropHotkeyCapturedValue=VK_F7; gm::autoDropHotkeyCaptured=true; render();
            if(gm::autoDropHotkey!=VK_F7||!gm::ui::ReadMenuPreferences(path,saved)||saved.autoDropHotkey!=VK_F7)
                throw std::runtime_error("Auto-drop hotkey was not applied and saved");
            for(unsigned conflict:{menuKey,unsigned(VK_F8)}) {
                gm::autoDropHotkeyCapturedValue=conflict; gm::autoDropHotkeyCaptured=true; render();
                if(gm::autoDropHotkey!=VK_F7) throw std::runtime_error("Auto-drop accepted a conflicting hotkey");
            }
            gm::menuHotkeyCapturedValue=VK_F7; gm::menuHotkeyCaptured=true; render();
            gm::automationHotkeyCapturedValue=VK_F7; gm::automationHotkeyCaptured=true; render();
            if(gm::menuHotkey!=menuKey||gm::automationHotkey!=VK_F8)
                throw std::runtime_error("Menu/automation accepted the auto-drop key");
            gm::menuVisible=false;
            const bool areaBefore=gm::farPickupEnabled,nearbyBefore=gm::collection.Settings().enabled;
            gm::autoDropEnabled=false;
            ++gm::autoDropToggleRequests; render();
            if(!gm::autoDropEnabled||gm::farPickupEnabled!=areaBefore||gm::collection.Settings().enabled!=nearbyBefore)
                throw std::runtime_error("Hidden-menu auto-drop toggle affected automation");
            ++gm::autoDropToggleRequests; render();
            if(gm::autoDropEnabled) throw std::runtime_error("Auto-drop hotkey did not switch off");
            report<<"PASS auto-drop hotkey autosave, conflicts and independent hidden-menu toggles\n";
            const auto actionMask=gm::farPickupMask.load();
            for(bool nearbyMode:{true,false}) {
                auto config=gm::collection.Settings(); config.enabled=nearbyMode; gm::collection.Configure(config);
                gm::farPickupEnabled=!nearbyMode;
                ++gm::automationToggleRequests; render();
                if(gm::farPickupEnabled||gm::collection.Settings().enabled||!gm::ui::ReadMenuPreferences(path,saved)||saved.collecting)
                    throw std::runtime_error("Hidden-menu hotkey failed to disable and save automation");
                ++gm::automationToggleRequests; render();
                if(gm::farPickupEnabled==nearbyMode||gm::collection.Settings().enabled!=nearbyMode||
                    !gm::ui::ReadMenuPreferences(path,saved)||!saved.collecting||saved.collectionMode!=unsigned(nearbyMode)||gm::farPickupMask!=actionMask)
                    throw std::runtime_error("Hidden-menu hotkey failed to restore the selected automation mode and actions");
            }
            gm::menuVisible=true; render();
            report<<"PASS automation hotkey binding, conflicts, hidden-menu toggles, both modes and autosave\n";
            saved.english=true; saved.unlockFps=true; saved.scale=2.25f; saved.target={10.25f,-2.5f,3.75f};
            saved.collecting=true; saved.collectionMode=1; saved.nearby.radius=12.5f; saved.nearby.intervalMs=333;
            saved.areaRadius=42.25f; saved.areaMask|=gm::FarWaterMask;
            saved.esp.mask=gm::EspBit(gm::EspKind::Tree)|gm::EspBit(gm::EspKind::WaterBud); saved.esp.maxDistance=475.f;
            saved.instantCatch=false; saved.biteDelay=155; saved.uidDraft="000000000124"; saved.uid={true,"000000000123"};
            saved.outfitId=100; saved.outfitManual="0000100";
            saved.zeroGravity=true; saved.flight=true;
            saved.autoDropIntervalMs=12500;
            saved.autoDialogue=true; saved.skipDialogue=true;
            saved.unlimitedBuildZoom=true;
            saved.cardEsp=true;
            saved.cook={10,20,30,15,1001};
            if(!gm::ui::WriteMenuPreferences(path,saved)) throw std::runtime_error("Preferences replacement failed");
            restoreFixture=saved;
            {
                std::ofstream config(path,std::ios::app);
                config<<"cook_silent=1\ntime_scale=nan\nnearby_radius=-2\nbite_delay=9000\nuid_value=invalid\nchat_color_rgb=16777216\nchat_color_enabled=2\n";
                config<<"auto_drop_interval_ms=0\nauto_drop_interval_ms=60001\n";
            }
            gm::ui::MenuPreferences loaded;
            if(!gm::ui::ReadMenuPreferences(path,loaded)||loaded.scale!=2.25f||
                loaded.target.x!=10.25f||loaded.target.y!=-2.5f||loaded.target.z!=3.75f||
                loaded.nearby.radius!=12.5f||loaded.biteDelay!=155||loaded.automationHotkey!=VK_F8||loaded.autoDropHotkey!=VK_F7||loaded.autoDropIntervalMs!=12500||
                loaded.uidDraft!="000000000124"||loaded.uid.digits!="000000000123"||
                loaded.outfitId!=100||loaded.outfitManual!="0000100"||!loaded.zeroGravity||!loaded.flight||
                !loaded.autoDialogue||!loaded.skipDialogue||!loaded.unlimitedBuildZoom||!loaded.cardEsp||loaded.cook.ingredient1!=10||
                loaded.cook.ingredient2!=20||loaded.cook.ware!=30||loaded.cook.target!=15||loaded.cook.recipe!=1001)
                throw std::runtime_error("Preferences did not preserve valid values or ignore invalid entries");
            report<<"PASS immediate menu autosave, atomic replacement, numeric round-trip, and invalid values\n";
        }
#endif
        const int pageCount=int(gm::ui::Page::Count);
        float width=(window->Size.x-2*ImGui::GetStyle().WindowPadding.x-8*(pageCount-1))/pageCount;
        const bool beforeArea=gm::farPickupEnabled,beforeTools=gm::autoCollectTools;
        const unsigned beforeEsp=gm::esp.Settings().mask;
        click(ImVec2(pos.x+20+2*(width+8)+width/2,pos.y+18+52+19));
        if(gm::ui::page!=gm::ui::Page::Collection||gm::farPickupEnabled!=beforeArea||
            gm::autoCollectTools!=beforeTools||gm::esp.Settings().mask!=beforeEsp)
            throw std::runtime_error("Tab navigation changed feature settings");
        report<<"PASS live language switching and tab navigation preserve enabled features\n";
        gm::ui::language=gm::ui::Language::Chinese; gm::ui::page=gm::ui::Page::Collection;
        ImGui::SetWindowSize(gm::ui::MenuWindowName,ImVec2(580,540));
        for(int i=0;i<8;++i) render(); Png(output/"zh-compact.png",device.Get(),context.Get(),texture.Get());
        for(auto w:ImGui::GetCurrentContext()->Windows) if(w->Active&&!w->Hidden&&w->ScrollMax.x>1) throw std::runtime_error("Compact layout horizontal overflow");
        report<<"PASS compact layout uses vertical scrolling without horizontal overflow\n";
        gm::cardProbeEnabled=true; gm::cardProbeState=1; gm::menuVisible=false;
        gm::WriteCardEsp({GetTickCount64(),{{1,7,4,{{768,0x70B8FF,"Blue 0"},{196864,0xFF7070,"Red 3"},{536870914,0xBBBBBB,"PenaltyWheel"}}},{2,5,5,{}}}});
        for(int i=0;i<4;++i) render();
        Png(output/"card-esp-overlay.png",device.Get(),context.Get(),texture.Get());
        if(!ImGui::FindWindowByName("Card ESP##hands")) throw std::runtime_error("Card ESP overlay was not rendered");
        gm::ui::language=gm::ui::Language::English;
        for(int i=0;i<4;++i) render();
        Png(output/"en-card-esp-overlay.png",device.Get(),context.Get(),texture.Get());
#ifdef IRIS_AUTH_TESTING
        gm::authTestAccess=false; gm::menuVisible=true;
        for(int language=0;language<2;++language) {
            gm::ui::language=static_cast<gm::ui::Language>(language);
            for(auto status:{gm::discord::Status::SignedOut,gm::discord::Status::Browser,gm::discord::Status::Denied,gm::discord::Status::NetworkError}) {
                gm::discord::session.Begin(status);
                for(int i=0;i<8;++i) render();
                auto login=ImGui::FindWindowByName("Iris Beta###DiscordLogin");
                if(!login||!login->Active||login->Hidden||login->ScrollMax.x>1) throw std::runtime_error("Discord login layout failed");
                for(const auto* protectedWindow:{gm::ui::MenuWindowName,"FPS##PetitPlanetHUD","Card ESP##hands"}) {
                    auto hidden=ImGui::FindWindowByName(protectedWindow);
                    if(hidden&&hidden->Active&&!hidden->Hidden) throw std::runtime_error("Protected UI rendered while signed out");
                }
                Png(output/(std::string(language?"en-discord-":"zh-discord-")+std::to_string(int(status))+".png"),device.Get(),context.Get(),texture.Get());
            }
        }
        report<<"PASS bilingual Discord login states hide all protected UI\n";
        gm::authTestAccess=true;
#endif
        gm::menuVisible=false; gm::cardProbeEnabled=false; multilingualPreview=true;
        for(int i=0;i<4;++i) render();
        Png(output/"multilingual-text.png",device.Get(),context.Get(),texture.Get());
#ifndef MENU_PREVIEW_DLL
        if(verifySave) {
            gm::ui::MenuPreferences resized;
            auto path=gm::ui::MenuPreferencesPath();
            if(!gm::ui::ReadMenuPreferences(path,resized)||resized.menuWidth!=580.f||resized.menuHeight!=540.f)
                throw std::runtime_error("Compact menu resize was not saved automatically");
            // Layout previews also resize the real menu, so retain that result
            // while restoring the other round-trip fixture values for restart.
            restoreFixture.menuWidth=resized.menuWidth; restoreFixture.menuHeight=resized.menuHeight;
            if(!gm::ui::WriteMenuPreferences(path,restoreFixture)) throw std::runtime_error("Restore fixture write failed");
            report<<"PASS resized menu dimensions saved automatically for fresh-process restore\n";
        }
#endif
        ImGui_ImplDX11_Shutdown(); ImGui::DestroyContext(); CoUninitialize();
        std::cout<<"PASS 10 bilingual page previews, card ESP overlay, compact layout, live language and tab interactions\n"; return 0;
    } catch(const std::exception& e) { std::cerr<<"FAIL "<<e.what()<<"\n"; return 1; }
}

