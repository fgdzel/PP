#pragma once
#include "../src/build_zoom.hpp"
void TestBuildZoom() {
    using namespace gm;
    require(BuildingZoomEditorActive(true,1000,1001),"fresh editing session allows spherical zoom");
    require(!BuildingZoomEditorActive(false,1000,1001),"normal gameplay cannot extend shared spherical camera");
    require(!BuildingZoomEditorActive(true,0,1001),"unsampled editor cannot extend spherical camera");
    require(!BuildingZoomEditorActive(true,1000,1500),"stale editor cannot extend spherical camera");
    require(!BuildingZoomEditorActive(true,1000,999),"invalid editor clock cannot extend spherical camera");
    require(BuildingZoomLimit(30.f,30.f,false)==30.f,"disabled building zoom preserves native cap");
    require(BuildingZoomLimit(30.f,30.f,true)>30.f,"building zoom extends native limit");
    float distance=30.f;
    for(int i=0;i<8;++i) {
        float limit=BuildingZoomLimit(30.f,distance,true);
        require(std::isfinite(limit)&&limit>distance,"building zoom continues growing beyond prior limit");
        distance=limit;
    }
    require(BuildingZoomLimit(30.f,1e6f,true)==1e6f,"extreme building zoom remains numerically bounded");
    require(std::isfinite(BuildingZoomLimit(30.f,std::numeric_limits<float>::max(),true)),"extreme distance never overflows zoom limit");
    require(BuildingZoomLimit(30.f,NAN,true)==30.f&&BuildingZoomLimit(30.f,-1.f,true)==30.f,"invalid distance retains native zoom behavior");
    require(BuildingZoomLimit(-1.f,30.f,true)==-1.f&&std::isinf(BuildingZoomLimit(INFINITY,30.f,true)),"native sentinel bounds stay untouched");
    require(RestoreBuildingZoom(500.f,30.f)==30.f,"disabling returns extended camera inside original range");
    require(RestoreBuildingZoom(10.f,30.f)==10.f,"disabling preserves a camera already inside native range");
    require(RestoreBuildingZoom(500.f,-1.f)==500.f,"invalid native bound does not move camera");
}
