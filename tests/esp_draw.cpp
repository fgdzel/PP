#include "../src/common.hpp"
#include "imgui.h"
void require(bool ok,const char* name);
void TestEspDrawing() {
    auto context=ImGui::CreateContext(); auto& io=ImGui::GetIO();
    io.IniFilename=nullptr; io.LogFilename=nullptr; io.DisplaySize=ImVec2(1280,720); io.DeltaTime=1.f/60;
    unsigned char* pixels{}; int width{},height{}; io.Fonts->GetTexDataAsRGBA32(&pixels,&width,&height);
    gm::menuVisible=false;
    auto render=[] {
        ImGui::NewFrame(); gm::DrawPanel("DX12 test"); ImGui::Render();
        return ImGui::GetDrawData()->TotalVtxCount;
    };
    // Warm the FPS window auto-size and rolling frame statistics.
    for(int i=0;i<125;++i) render();
    int baseline=render();
    gm::EspSnapshot snapshot; snapshot.available=snapshot.cameraReady=true;
    for(unsigned i=0;i<gm::EspKindCount;++i)
        snapshot.points.push_back({static_cast<gm::EspKind>(i),.2f+float(i)*.12f,.5f,25,uint64_t(i+1),"Test entity"});
    snapshot.updated=GetTickCount64(); gm::esp.Write(snapshot);
    gm::EspSettings settings;
    gm::esp.Configure(settings);
    require(render()==baseline,"ESP with all categories off produces no marker geometry");
    int expectedAll=baseline;
    for(unsigned i=0;i<gm::EspKindCount;++i) {
        settings.mask=1u<<i; gm::esp.Configure(settings);
        int count=render(); require(count>baseline,"each ESP category draws while the main menu is hidden");
        expectedAll+=count-baseline;
    }
    settings.mask=gm::EspAll; gm::esp.Configure(settings);
    require(render()==expectedAll,"all-category geometry equals independent category geometry");
    settings.mask=0; gm::esp.Configure(settings);
    require(render()==baseline,"disabling ESP immediately hides an existing snapshot");
    settings.mask=gm::EspAll; settings.maxDistance=25; gm::esp.Configure(settings);
    for(auto& point:snapshot.points) point.distance=26;
    gm::esp.Write(snapshot); require(render()==baseline,"ESP range filter excludes distant markers");
    for(auto& point:snapshot.points) point.distance=10;
    snapshot.updated=GetTickCount64()-1000; gm::esp.Write(snapshot);
    require(render()==baseline,"stale ESP snapshot draws no markers");
    snapshot.updated=GetTickCount64(); snapshot.cameraReady=false; gm::esp.Write(snapshot);
    require(render()==baseline,"missing camera draws no markers");
    settings.mask=gm::EspBit(gm::EspKind::Tree); settings.names=false; settings.distances=false;
    gm::esp.Configure(settings); snapshot.cameraReady=true; snapshot.updated=GetTickCount64();
    snapshot.points={{gm::EspKind::Tree,.5f,.5f,10,123,"Tree",3}};
    auto treeFrame=[&](int count,ImU32 color) {
        snapshot.points[0].fruitCount=count; gm::esp.Write(snapshot); int vertices=render(); bool found=false;
        auto data=ImGui::GetDrawData();
        for(int n=0;n<data->CmdListsCount;++n) for(const auto& vertex:data->CmdLists[n]->VtxBuffer) if(vertex.col==color) found=true;
        return vertices>baseline&&found;
    };
    require(treeFrame(3,IM_COL32(250,180,65,255)),"fruit tree draws orange marker and fruit label even when names are off");
    require(treeFrame(0,IM_COL32(150,160,165,255)),"fruitless tree still draws gray while chopping resources remain");
    require(treeFrame(-1,IM_COL32(120,185,230,255)),"unknown tree fruit state is visually distinct from an empty tree");
    settings.mask=gm::EspBit(gm::EspKind::Collectable); gm::esp.Configure(settings);
    require(render()==baseline,"trees have a separate category and do not leak into generic collectables");
    snapshot.points={{gm::EspKind::WaterBud,.5f,.5f,10,124,"Bud"}};
    gm::esp.Write(snapshot);
    require(render()==baseline,"unwatered buds have a separate switch from harvest collectables");
    settings.mask=gm::EspBit(gm::EspKind::WaterBud); gm::esp.Configure(settings);
    require(treeFrame(-1,IM_COL32(80,220,240,255)),"unwatered bud category draws cyan markers with names disabled");
    gm::esp.Configure({}); gm::esp.Write({}); gm::menuVisible=true;
    ImGui::DestroyContext(context);
}
