#pragma once
inline void TestOutfits() {
    using namespace gm;
    require(!ValidOutfitId(0)&&ValidOutfitId(1)&&ValidOutfitId(0xFFFFFFFFu),"outfit id rejects zero and accepts UInt32 values");
    uint32_t id{};
    require(ParseOutfitId("1",id)&&id==1,"outfit id parses one");
    require(ParseOutfitId("4294967295",id)&&id==0xFFFFFFFFu,"outfit id parses UInt32 maximum");
    for(const char* bad:{"","0","000","4294967296","-1","12a","12345678901"," 12"})
        require(!ParseOutfitId(bad,id),"outfit id rejects invalid or out-of-range input");
    require(OutfitIdText("")&&OutfitIdText("000123")&&OutfitIdText("4294967295"),
        "outfit draft accepts empty and up to ten digits");
    require(!OutfitIdText("12345678901")&&!OutfitIdText("12 3")&&!OutfitIdText("-1"),
        "outfit draft rejects overlong or non-digit text");
    OutfitEntry dress{100,7,"连衣裙"};
    require(OutfitMatches(dress,"")&&OutfitMatches(dress,"连")&&OutfitMatches(dress,"100"),
        "outfit search matches empty query, name substring and id digits");
    require(!OutfitMatches(dress,"999")&&!OutfitMatches(dress,"衬衫"),"outfit search rejects unrelated text");
    OutfitEntry english{101,0,"Summer Dress"};
    require(OutfitMatches(english,"summer")&&OutfitMatches(english,"DRESS"),
        "outfit search folds ASCII case for names");
    require(OutfitLabel(dress)=="连衣裙 (100)"&&OutfitLabel(OutfitEntry{})=="ID 0",
        "outfit labels always include the numeric id");
    require(OutfitNameLooksInternal("")&&OutfitNameLooksInternal("outfit_summer")&&
        OutfitNameLooksInternal("Dress01")&&!OutfitNameLooksInternal("连衣裙")&&
        !OutfitNameLooksInternal("Summer Dress"),
        "internal outfit keys fall back to the shared localized name only when needed");
    require(WearingOutfit({1,2,3},2)&&!WearingOutfit({1,2,3},4),"worn check finds only reported ids");
    auto plan=BuildOutfitRestorePlan({1,2,3},{1,4,5,5,0});
    require(plan.takeOff==std::vector<uint32_t>({4,5}),"restore takes off new clothes without duplicates or zero ids");
    require(plan.putOn==std::vector<uint32_t>({1,2,3}),"restore puts the captured original clothes back");
    auto emptyPlan=BuildOutfitRestorePlan({},{1,2});
    require(emptyPlan.takeOff==std::vector<uint32_t>({1,2})&&emptyPlan.putOn.empty(),
        "restore without a snapshot removes the current clothes");
    auto duplicatePlan=BuildOutfitRestorePlan({1,1,0},{1});
    require(duplicatePlan.takeOff.empty()&&duplicatePlan.putOn==std::vector<uint32_t>({1}),
        "restore deduplicates original ids and ignores zero");
    SharedOutfits shared;
    auto status=shared.Status();
    require(!status.initialized&&!status.available&&status.worn.empty(),"shared outfit state starts uninitialized and unavailable");
    shared.SetRuntime(true,true,false,true,100,true,{1,2},201,202,"applied",42);
    status=shared.Status();
    require(status.initialized&&status.available&&!status.faulted&&status.applied&&status.appliedId==100&&
        status.originalCaptured&&status.worn.size()==2&&status.observed==42,
        "shared outfit runtime status publishes native copies only");
    shared.SetCatalog(true,true,false,5,10,"");
    status=shared.Status();
    require(status.catalogAvailable&&status.catalogLoading&&!status.catalogReady&&
        status.catalogLoaded==5&&status.catalogTotal==10,"shared outfit catalog progress is independent of runtime state");
    uint64_t version{}; std::vector<OutfitEntry> catalog;
    require(!shared.CopyCatalog(version,catalog),"unpublished outfit catalog stays empty");
    shared.PublishCatalog({dress,english});
    require(shared.CopyCatalog(version,catalog)&&catalog.size()==2&&catalog[0].id==100,
        "published outfit catalog is copied once per version");
    require(!shared.CopyCatalog(version,catalog),"unchanged outfit catalog avoids repeated copies");
    version=0;
    require(shared.CopyCatalog(version,catalog)&&catalog.size()==2,"explicit version reset requests a new copy");
    status=shared.Status();
    require(status.catalogReady&&!status.catalogLoading&&status.catalogTotal==2,
        "published catalog marks loading complete");
    SharedOutfits requested;
    require(!requested.TakeCatalogRequest(),"outfit catalog is never read without a manual request");
    requested.RequestCatalog();
    require(requested.TakeCatalogRequest(),"manual outfit catalog request is delivered once");
    require(!requested.TakeCatalogRequest(),"manual outfit catalog request is consumed exactly once");
}
