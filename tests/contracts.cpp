#include "../src/common.hpp"
#include "../src/il2cpp_table.hpp"
#include "../src/fps_unlocker.hpp"
#include <iostream>
#include <limits>
#include <stdexcept>
#include <fstream>
void require(bool ok,const char* name) { if(!ok) throw std::runtime_error(name); std::cout<<"PASS "<<name<<'\n'; }
#include "discord_tests.hpp"
#include "fishing_tests.hpp"
#include "fishing_instant_tests.hpp"
#include "collect_tests.hpp"
#include "managed_read_tests.hpp"
#include "creature_tests.hpp"
#include "collection_assist_tests.hpp"
#include "dynamic_binding_tests.hpp"
#include "fixed_rva_tests.hpp"
#include "uid_display_tests.hpp"
#include "outfit_tests.hpp"
#include "misc_tests.hpp"
#include "hotkey_tests.hpp"
#include "auto_drop_tests.hpp"
#include "auto_cook_tests.hpp"
#include "card_esp_tests.hpp"
#include "card_live_replay.hpp"
#include "metadata_lookup_tests.hpp"
#include "display_text_tests.hpp"
#include "dialogue_tests.hpp"
#include "build_zoom_tests.hpp"
#include "unstuck_tests.hpp"
void TestEspDrawing();
void TestGraphicsResize();
DWORD WINAPI tlsProbe(void*) {
    if(gm::HasThreadFlag(gm::InRender)) return 1;
    gm::ThreadScope scope(gm::InRuntime);
    return scope.entered&&gm::HasThreadFlag(gm::InRuntime)?0:2;
}
int main() {
    try {
        TestDiscordAuth();
        TestDisplayText();
        TestDialogue();
        TestBuildZoom();
        TestUnstuck();
        TestFishing();
        TestInstantFishing();
        TestCollect();
        TestManagedReads();
        TestCreatureCollection();
        TestCollectionAssist();
        TestDynamicBindings();
        TestUidDisplay();
        TestOutfits();
        TestMisc();
        TestAutomationHotkey();
        TestAutoDrop();
        TestAutoCook();
        TestCardEsp();
        TestCardLiveReplay();
        TestMetadataLookup();
        {
            gm::TreeChopVisibility tree;
            require(tree.Visible()&&tree.Due(100),"unread tree chopping state is not mistaken for depletion");
            tree.Observe(3,100);
            require(tree.Visible()&&!tree.Due(349)&&tree.Due(350),"fresh tree stays visible and polls chopping at 250ms");
            tree.Observe(2,350);
            require(tree.Visible(),"tree ESP remains after the first chop");
            tree.Observe(-1,600);
            require(tree.Visible()&&tree.remaining==2,"transient tree state failure preserves remaining chops");
            tree.Observe(1,850);
            require(tree.Visible(),"tree ESP remains until the last chop");
            tree.Observe(0,1100);
            require(!tree.Visible(),"only confirmed fully chopped tree hides its marker");
            tree.Observe(-1,1350);
            require(!tree.Visible(),"failed read does not revive a confirmed depleted tree");
            tree.Observe(3,1600);
            require(tree.Visible(),"resource reset restores the tree marker");
            tree={};
            require(tree.Visible()&&tree.remaining==-1,"new entity serial cannot inherit old tree depletion");
        }
        {
            gm::EspResourceVisibility plant;
            plant.Classify({true,false}); plant.Flower(true,true); plant.checked=100;
            require(!plant.Visible()&&!plant.Due(349)&&plant.Due(350),"picked flower hides and refreshes independently at 250ms");
            plant.Flower(false,false);
            require(!plant.Visible(),"failed flower state read preserves last confirmed hidden state");
            plant.Flower(true,false);
            require(plant.Visible(),"flower regrowth restores its ESP marker");
            plant.Classify({false,true}); plant.Crop(true,true);
            require(!plant.Visible(),"growing crop is hidden regardless of ESP category switches");
            plant.Crop(false,false);
            require(!plant.Visible(),"failed crop read does not falsely mark it mature");
            plant.Crop(true,false);
            require(plant.Visible(),"crop maturation restores its ESP marker");
            plant.Crop(true,true); plant.Classify({false,false});
            require(plant.Visible()&&!plant.Due(500),"non-plant targets do not inherit plant filtering or query overhead");
            plant={}; plant.Classify({true,false});
            require(plant.Visible()&&plant.Due(501),"fresh entity identity has no stale harvested state and requests a new read");
            plant.Classify({true,false,true}); plant.Flower(true,true);
            require(!plant.Visible(),"watering marker waits for a known live watering state");
            plant.water={true,true,false,true};
            require(plant.Visible(),"unwatered bud marker is independent of the harvest ESP filter");
            plant.water.watered=true;
            require(!plant.Visible(),"watered bud disappears on state update without waiting for name refresh");
            plant.water={};
            require(!plant.Visible(),"failed watering read cannot display an unwatered marker");
            plant.water={true,false,false,true};
            require(!plant.Visible(),"non-bud flower does not use the unwatered bud category");
            gm::CollectFacts flower; flower.valid=flower.active=flower.flower=true; flower.water={true,true,false,true};
            require(gm::FarPickupKind(flower,0,gm::FarWaterMask)==gm::CollectKind::Water,"known dry bud enters watering without a harvest slot");
            require(gm::FarPickupKind(flower,0,gm::FarMaterialMask)==gm::CollectKind::None&&
                gm::FarPickupKind(flower,0,gm::FarWaterMask,true)==gm::CollectKind::None,"watering is opt-in and excluded from drop-only scans");
            for(int deny=0;deny<12;++deny) {
                auto f=flower;
                switch(deny) {
                case 0:f.water.known=false;break; case 1:f.water.bud=false;break; case 2:f.water.watered=true;break;
                case 3:f.water.benefit=false;break; case 4:f.clientOnly=true;break; case 5:f.player=true;break;
                case 6:f.npc=true;break; case 7:f.furniture=true;break; case 8:f.specialItem=true;break;
                case 9:f.valid=false;break; case 10:f.active=false;break; case 11:f.blacklisted=true;break;
                }
                require(gm::FarPickupKind(f,0,gm::FarWaterMask)==gm::CollectKind::None,"watering rejects unknown, watered, denied or excluded targets");
            }
            flower.blacklisted=flower.farmingBlacklist=true;
            require(gm::FarPickupKind(flower,0,gm::FarWaterMask)==gm::CollectKind::Water,"harvest-only blacklist does not override the native watering permission");
            flower.water.benefit=false;
            require(gm::FarPickupKind(flower,0,gm::FarWaterMask)==gm::CollectKind::None,"blacklist exception cannot override native watering denial");
            gm::RangePickupCooldown waterCooldown; waterCooldown.Reserve(42,7,100,30000,2.f,false);
            require(!waterCooldown.Ready(42,7,200,1.f)&&waterCooldown.Ready(42,7,30100,1.f),"moving closer never resends pending watering; timeout target backs off");
        }
        gm::EspMatrix view{}, perspective{};
        view.m[0]=view.m[5]=view.m[15]=1; view.m[10]=-1;
        perspective.m[0]=perspective.m[5]=1; perspective.m[10]=-1; perspective.m[11]=-1; perspective.m[14]=-.2f;
        float vx{},vy{},depth{};
        require(gm::EspWorldViewport(view,perspective,2,1,10,vx,vy,depth)&&std::abs(vx-.6f)<.00001f&&
            std::abs(vy-.55f)<.00001f&&depth==10,"ESP perspective matrix projects the actual anchor without an added height");
        view.m[12]=-2; view.m[13]=-1;
        require(gm::EspWorldViewport(view,perspective,2,1,10,vx,vy,depth)&&vx==.5f&&vy==.5f,"ESP moving camera translation follows column-major layout");
        require(!gm::EspWorldViewport(view,perspective,2,1,-10,vx,vy,depth),"ESP matrix rejects points behind the camera");
        gm::EspMatrix orthographic{}; orthographic.m[0]=orthographic.m[5]=orthographic.m[10]=orthographic.m[15]=1;
        view.m[12]=view.m[13]=0;
        require(gm::EspWorldViewport(view,orthographic,.25f,-.5f,2,vx,vy,depth)&&vx==.625f&&vy==.25f&&depth==2,"ESP orthographic camera projection supported");
        require(!gm::EspWorldViewport(view,perspective,NAN,0,10,vx,vy,depth)&&
            !gm::EspWorldViewport(view,gm::EspMatrix{},0,0,10,vx,vy,depth),"ESP invalid/zero homogeneous coordinates rejected");
        require(gm::EspSettings{}.anchorHeight==0,"ESP default anchor adds no world-space height");
        // Synthetic nonlinear transform tests the production projection path,
        // not an approximation of the game's sphere formula.
        unsigned bends{}; gm::Vec3 input{0,0,10}, observed{};
        auto bend=[&](gm::Vec3 p) { ++bends; observed=p; p.y-=p.z*p.z*.001f; return p; };
        float nearY{},farY{};
        require(gm::EspCurvedViewport(view,perspective,input,0,bend,vx,nearY,depth)&&
            std::abs(nearY-.495f)<.00001f&&bends==1,"ESP bends the near anchor exactly once before projection");
        require(gm::EspCurvedViewport(view,perspective,gm::Vec3{0,0,100},0,bend,vx,farY,depth)&&
            std::abs(farY-.45f)<.00001f&&farY<nearY&&bends==2,"ESP far anchors include increasing nonlinear displacement");
        require(input.x==0&&input.y==0&&input.z==10,"ESP curved projection preserves world coordinates used for range");
        require(gm::EspCurvedViewport(view,perspective,input,2,bend,vx,vy,depth)&&observed.y==2&&
            std::abs(vy-.595f)<.00001f,"ESP anchor height is applied before deformation");
        require(gm::EspCurvedViewport(view,perspective,input,0,[](gm::Vec3 p) { return p; },vx,vy,depth)&&vy==.5f,
            "ESP supports game sphere disabled identity transform");
        require(!gm::EspCurvedViewport(view,perspective,input,0,[](gm::Vec3) { return gm::Vec3{NAN,0,10}; },vx,vy,depth),
            "ESP invalid deformed position is discarded without a flat fallback");
        require(!gm::EspCurvedViewport(view,perspective,input,0,[](gm::Vec3) { return gm::Vec3{0,0,-10}; },vx,vy,depth),
            "ESP visibility uses the deformed position depth");
        float screenX{},screenY{};
        require(gm::EspProject(.25f,.75f,10,{},screenX,screenY)&&screenX==.25f&&screenY==.25f,"ESP projection flips Unity bottom-left Y");
        require(gm::EspProject(.5f,.5f,10,{.25f,.1f,.5f,.6f},screenX,screenY)&&
            std::abs(screenX-.5f)<.00001f&&std::abs(screenY-.6f)<.00001f,"ESP respects camera sub-viewport");
        require(!gm::EspProject(.5f,.5f,-1,{},screenX,screenY)&&!gm::EspProject(.5f,.5f,0,{},screenX,screenY),"ESP excludes behind-camera points");
        require(!gm::EspProject(-.1f,.5f,1,{},screenX,screenY)&&!gm::EspProject(.5f,1.1f,1,{},screenX,screenY)&&
            !gm::EspProject(NAN,.5f,1,{},screenX,screenY)&&!gm::EspProject(.5f,.5f,1,{0,0,0,1},screenX,screenY),"ESP excludes offscreen and invalid projections");
        for(unsigned i=0;i<gm::EspKindCount;++i) for(unsigned j=0;j<gm::EspKindCount;++j)
            require(gm::EspEnabled(1u<<i,static_cast<gm::EspKind>(j))==(i==j),"ESP category switches are independent");
        require(!gm::EspEnabled(gm::EspAll,gm::EspKind::Count),"ESP unknown category rejected");
        require(gm::EspFresh(1500,1000)&&!gm::EspFresh(1501,1000)&&!gm::EspFresh(500,1000)&&!gm::EspFresh(100,0),"ESP stale or future snapshots hidden");
        gm::SharedEsp isolatedEsp; gm::EspSettings settingsCheck;
        settingsCheck.mask=~0u; settingsCheck.maxDistance=NAN; settingsCheck.anchorHeight=NAN; isolatedEsp.Configure(settingsCheck);
        require(isolatedEsp.Settings().mask==gm::EspAll&&isolatedEsp.Settings().maxDistance==300&&isolatedEsp.Settings().anchorHeight==0,"ESP settings sanitized");
        TestEspDrawing();
        gm::FpsUnlocker fps;
        gm::FrameLimits settings{60,1}; int writes{};
        bool failTarget=false;
        auto read=[&] { return settings; };
        auto target=[&](int value) { if(failTarget) throw std::runtime_error("simulated setter failure"); settings.target=value; ++writes; };
        auto vsync=[&](int value) { settings.vsync=value; ++writes; };
        fps.Update(read,target,vsync);
        require(writes==0,"disabled FPS control leaves game settings alone");
        fps.Request(true); fps.Update(read,target,vsync);
        require(settings.target==-1&&settings.vsync==0,"60 FPS cap and vsync both removed");
        int previousWrites=writes; fps.Update(read,target,vsync);
        require(writes==previousWrites,"stable unlocked settings do not cause setter spam");
        settings={60,2}; fps.Update(read,target,vsync);
        require(settings.target==-1&&settings.vsync==0,"game rewriting 60 FPS is corrected");
        fps.Request(false); failTarget=true;
        try { fps.Update(read,target,vsync); } catch(const std::runtime_error&) {}
        require(fps.Restoring()&&settings.vsync==1,"partial restore keeps the original snapshot for retry");
        failTarget=false; fps.Update(read,target,vsync);
        require(!fps.Restoring()&&settings.target==60&&settings.vsync==1,"disable restores original cap and vsync after failure");
        settings={144,0}; fps.Request(true); fps.Update(read,target,vsync);
        fps.Request(false); fps.Update(read,target,vsync);
        require(settings.target==144&&settings.vsync==0,"next enable captures current settings afresh");
        gm::FpsUnlocker partial; settings={60,1}; failTarget=true; partial.Request(true);
        try { partial.Update(read,target,vsync); } catch(const std::runtime_error&) {}
        partial.Request(false); failTarget=false; partial.Update(read,target,vsync);
        require(settings.target==60&&settings.vsync==1,"failed enable can still restore settings");
        gm::FpsUnlocker ignored; ignored.Request(true); bool rejected=false;
        try { ignored.Update(read,[](int){},[](int){}); } catch(const std::runtime_error&) { rejected=true; }
        require(rejected,"setter readback mismatch is reported rather than claimed unlocked");
        gm::threadStateIndex=TlsAlloc(); require(gm::threadStateIndex!=TLS_OUT_OF_INDEXES,"dynamic TLS allocated");
        {
            gm::ThreadScope outer(gm::InRender); require(outer.entered,"outer reentrancy scope entered");
            { gm::ThreadScope inner(gm::InRender); require(!inner.entered,"nested reentrancy blocked"); }
            require(gm::HasThreadFlag(gm::InRender),"nested scope preserves outer guard");
            HANDLE thread=CreateThread(nullptr,0,tlsProbe,nullptr,0,nullptr);
            require(thread&&WaitForSingleObject(thread,3000)==WAIT_OBJECT_0,"TLS thread completed");
            DWORD result{}; GetExitCodeThread(thread,&result); CloseHandle(thread);
            require(result==0&&gm::HasThreadFlag(gm::InRender),"TLS flags isolated across threads");
        }
        require(!gm::HasThreadFlag(gm::InRender),"outer scope clears guard");
        TlsFree(gm::threadStateIndex); gm::threadStateIndex=TLS_OUT_OF_INDEXES;
        require(gm::ValidScale(0)&&gm::ValidScale(10)&&gm::ValidScale(1),"time bounds accepted");
        require(!gm::ValidScale(-1)&&!gm::ValidScale(10.01f)&&!gm::ValidScale(NAN)&&!gm::ValidScale(INFINITY),"invalid time rejected");
        require(gm::ValidPosition({-12,3,1000000}),"negative world coordinates accepted");
        require(!gm::ValidPosition({NAN,0,0})&&!gm::ValidPosition({0,INFINITY,0})&&!gm::ValidPosition({1000001,0,0}),"invalid coordinates rejected");
        gm::SharedState state;
        for(int i=0;i<16;++i) require(state.Push({gm::Action::SetScale,float(i%10)}),"bounded queue accepts command");
        require(!state.Push({gm::Action::RestoreScale}),"queue overflow rejected");
        auto batch=state.Drain(); require(batch.size()==16&&state.Drain().empty(),"queue drains once");
        require(batch.front().issued<=GetTickCount64()&&batch[1].scale==1,"commands stamped and ordered");
        std::ifstream file("api-table-code.bin",std::ios::binary);
        std::vector<unsigned char> code((std::istreambuf_iterator<char>(file)),{});
        require(code.size()==table_api::Resolver::writer_size,"real build profile fixture loaded");
        const size_t imageSize=0x158A3000,writer=0xEE8B90;
        auto image=static_cast<unsigned char*>(VirtualAlloc(nullptr,imageSize,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
        require(image!=nullptr,"profile fixture memory allocated");
        memcpy(image+writer,code.data(),code.size()); table_api::Resolver resolver;
        require(resolver.initialize(image,imageSize,0x6AF5ED26,writer),"verified writer accepted");
        require(resolver.slots[170]-reinterpret_cast<uintptr_t>(image)==0xE29E70,"runtime invoke slot verified");
        require(resolver.slots[161]-reinterpret_cast<uintptr_t>(image)==0xD3BF60,"unbox slot verified");
        require(resolver.slots[90]-reinterpret_cast<uintptr_t>(image)==0xE143A0,"collection static field reader slot matches disassembled build");
        require(reinterpret_cast<uintptr_t>(resolver.find("il2cpp_string_new_utf16"))-reinterpret_cast<uintptr_t>(image)==0x1C400,
            "UID UTF16 allocator resolves the verified anonymous API entry");
        require(reinterpret_cast<uintptr_t>(resolver.find("il2cpp_string_length"))-reinterpret_cast<uintptr_t>(image)==0xE8DF10&&
            reinterpret_cast<uintptr_t>(resolver.find("il2cpp_string_chars"))-reinterpret_cast<uintptr_t>(image)==0xE8DF20,
            "UID string readback resolves verified length and UTF16 chars APIs");
        TestFixedRvas(image,resolver);
        require(resolver.initialize(image,imageSize,0xDEADBEEF,writer),"no timestamp/size/hash gate: arbitrary header values still decode");
        image[writer]^=1; require(!resolver.initialize(image,imageSize,0x6AF5ED26,writer),"structurally broken writer rejected");
        VirtualFree(image,0,MEM_RELEASE);
        TestGraphicsResize();
        std::cout<<"ALL CONTRACT TESTS PASSED\n"; return 0;
    } catch(const std::exception& e) { std::cerr<<"FAIL "<<e.what()<<'\n'; return 1; }
}
