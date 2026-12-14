void TestRangeAxe() {
    using namespace gm;
    auto stands=AxeStandOffsets(20,0,1.5f);
    require(stands.size()==32&&std::abs(stands.front()[0]-1.5f)<0.0001f&&std::abs(stands.front()[1])<0.0001f,
        "center anchor is expanded to bounded stand candidates with the player-facing side first");
    require(std::all_of(stands.begin(),stands.end(),[](auto p) {
        std::array<float,4> rotation; float distance=std::sqrt(p[0]*p[0]+p[1]*p[1]);
        return AxeReachReady(distance,true)&&distance>=0.75f&&AxeFacingRotation(-p[0],-p[1],rotation);
    }),"all fallback stands have nonzero facing and stay within axe reach instead of standing inside the node");
    require(AxeStandOffsets(0,0,0).size()==24&&AxeStandOffsets(1,0,NAN).size()==24&&AxeStandOffsets(1,0,100).size()==24,
        "zero missing or extreme recommended radius still permits bounded checked stand proposals");
    require(AxeStandOffsets(NAN,1,1).empty()&&AxeStandOffsets(1,INFINITY,1).empty(),
        "invalid origin cannot generate a stand proposal");
    require(AxeStandOffsets(1,0,1.25f).size()==24,"duplicate recommended stand radius is not retried");
    auto opposite=AxeStandOffsets(-20,0,1.5f);
    require(opposite.front()[0]<-1.49f,"nearest stand side follows player position across quadrants");
    bool fallback=false;
    for(auto p:stands) if(p[0]<-1&&std::abs(p[1])<0.01f) { fallback=true; break; }
    require(fallback,"an obstructed near side has an opposite-side proposal for native placement checks");
    std::array<float,4> facing{};
    for(auto direction:{std::array<float,2>{0,1},{1,0},{0,-1},{-1,0},{3,4}}) {
        bool valid=AxeFacingRotation(direction[0],direction[1],facing);
        float fx=2*facing[1]*facing[3],fz=1-2*facing[1]*facing[1];
        require(valid&&facing[0]==0&&facing[2]==0&&AxeFacingAligned(direction[0],direction[1],fx,fz),
            "game quaternion x/y/z/w rotates local +Z toward the target in each horizontal quadrant");
    }
    require(!AxeFacingRotation(0,0,facing)&&!AxeFacingRotation(NAN,1,facing)&&!AxeFacingRotation(INFINITY,0,facing),
        "overlapping or unknown target cannot create an invalid facing command");
    require(!AxeFacingAligned(0,1,0,-1)&&!AxeFacingAligned(0,1,1,0)&&!AxeFacingAligned(0,1,0,0)&&!AxeFacingAligned(0,1,NAN,1),
        "opposite sideways zero and unknown actual facing cannot authorize an axe attack");
    require(AxeFacingAligned(0,1,0.1f,1)&&!AxeFacingAligned(0,1,0.3f,1),
        "facing readback tolerates small drift but requires alignment within ten degrees");
    // Reproduce the live failure: no current slot at 40m, but a usable planning
    // slot exists. Movement must happen before a current slot can become usable.
    int currentSlot=-1,searches=0,moves=0; float distance=40;
    auto search=[&](std::vector<AxeInteractionSlot>& slots) { ++searches; slots={{7,20},{9,1}}; return true; };
    auto move=[&](int slot) { ++moves; currentSlot=slot; distance=1.5f; return true; };
    auto approach=ResolveAxeApproach(currentSlot>=0&&AxeReachReady(distance,true),false,search,move);
    require(approach==AxePositionResult::Waiting&&currentSlot==9&&moves==1&&searches==1,
        "missing current slot still plans and teleports to lowest-score native slot without attacking");
    require(ResolveAxeApproach(currentSlot>=0&&AxeReachReady(distance,true),true,search,move)==AxePositionResult::Ready&&moves==1&&searches==1,
        "post-sync reachable slot permits attack without a second teleport");
    require(ResolveAxeApproach(false,true,search,move)==AxePositionResult::Rejected&&moves==1&&searches==1,
        "failed post-sync reach check cannot trigger repeated teleport or an attack");
    std::vector<int> tried;
    require(ResolveAxeApproach(false,false,search,[&](int slot) { tried.push_back(slot); return slot==7; })==AxePositionResult::Waiting&&
        tried==std::vector<int>({9,7}),"unusable first candidate falls back to another game-provided slot");
    auto invalid=[](std::vector<AxeInteractionSlot>& slots) { slots={{-1,0},{2,NAN},{3,INFINITY}}; return true; };
    require(ResolveAxeApproach(false,false,invalid,move)==AxePositionResult::Rejected&&moves==1,
        "invalid planning slots cannot cause a teleport");
    require(ResolveAxeApproach(false,false,[](auto& slots) { slots={{1,0}}; return false; },move)==AxePositionResult::Rejected&&moves==1,
        "partial planning read failure cannot move or authorize attack");
    require(ResolveAxeApproach(false,false,[](auto&) { return true; },move)==AxePositionResult::Rejected&&moves==1,
        "empty planning result cannot send an attack");
    int attempts=0;
    require(ResolveAxeApproach(false,false,[](auto& slots) {
        for(int i=0;i<64;++i) slots.push_back({i,float(i)}); return true;
    },[&](int) { ++attempts; return false; })==AxePositionResult::Rejected&&attempts==16,
        "blocked candidates use a bounded search rather than stalling the Unity thread");
    require(AxeReachReady(3,true)&&!AxeReachReady(20,true)&&!AxeReachReady(60,true)&&!AxeReachReady(1,false),
        "axe never attacks a 20-60m target or a position rejected by the game");
    require(!AxeReachReady(NAN,true)&&!AxeReachReady(INFINITY,true)&&!AxeReachReady(-1,true),
        "unknown axe positions cannot reach dispatch");
    require(AxeActionInterval(0)==600&&AxeActionInterval(100)==600&&AxeActionInterval(1500)==1500,
        "axe keeps a bounded cadence and respects slower user intervals");
    RangeAxePipeline pipeline;
    AxeRequestIdentity id{10,20,1,2,true};
    require(pipeline.Ready(100)&&pipeline.Begin(id,100)&&pipeline.Active(),"mine reserves one actual response before dispatch");
    require(!pipeline.Ready(200)&&!pipeline.Begin({10,30,1,3,false},200),"another target cannot overlap an outstanding axe request");
    for(auto other:{AxeRequestIdentity{11,20,1,2,true},AxeRequestIdentity{10,21,1,2,true},
        AxeRequestIdentity{10,20,3,2,true},AxeRequestIdentity{10,20,1,3,true},AxeRequestIdentity{10,20,1,2,false}})
        require(!pipeline.Reply(other,0,250),"unrelated player target serial or axe route cannot confirm the pending hit");
    require(!pipeline.Take(300).id.target,"unchanged mine waits for its reply without requiring disappearance");
    require(pipeline.Reply(id,0,350)&&!pipeline.Reply(id,7,351),"first matched axe response wins over duplicates");
    auto outcome=pipeline.Take(400);
    require(outcome.replied&&outcome.code==0&&outcome.id.Same(id)&&!pipeline.Active()&&pipeline.Ready(400),
        "successful mine reply completes immediately even when the rock is still present");
    require(AxeTargetCooldown(outcome)==200,"successful hits do not inherit the former 5s observation plus 10s penalty");
    require(pipeline.Begin(id,1000)&&!pipeline.Take(2999).id.target,"missing axe response waits a bounded two seconds");
    outcome=pipeline.Take(3000);
    require(outcome.id.Same(id)&&!outcome.replied&&AxeTargetCooldown(outcome)==10000,
        "lost response is a timeout, never a fabricated successful hit");
    require(!pipeline.Reply(id,0,3001)&&!pipeline.Ready(3999)&&pipeline.Ready(4000),
        "late reply cannot complete a timed-out hit and failure pacing prevents request spam");
    require(pipeline.Begin(id,4000)&&pipeline.Reply(id,179,4100),"first server rejection is captured");
    outcome=pipeline.Take(4100);
    require(outcome.code==179&&AxeTargetCooldown(outcome)==30000,"rejected target gets its own backoff");
    require(pipeline.Begin(id,5100)&&pipeline.Reply(id,180,5200),"consecutive rejected request captured");
    pipeline.Take(5200);
    require(!pipeline.Ready(35199)&&pipeline.Ready(35200),"three failures pause axe requests for 30s instead of flooding the generic tip");
    require(pipeline.Begin(id,35200)&&pipeline.Reply(id,0,35300),"successful request can resume after the bounded pause");
    pipeline.Take(35300);
    pipeline.Begin(id,36000); pipeline.Reply(id,179,36100); pipeline.Take(36100);
    require(pipeline.Ready(37100),"success clears the consecutive failure streak");
    pipeline.Begin(id,38000); pipeline.Clear();
    require(pipeline.Ready(38001)&&!pipeline.Active()&&!pipeline.Reply(id,0,38002),"world change cancels old axe replies and wait state");
    require(!pipeline.Begin({0,20,1,2,true},40000)&&!pipeline.Begin({10,0,1,2,true},40000),
        "empty axe identities cannot reserve a request");
    require(RangeWorkBefore({true,false,true,0,2},{false,true,false,1,1}),
        "wood and ore drops are collected before the next focused axe strike");
    require(RangeWorkBefore({false,true,true,2,1},{false,false,false,2,50}),
        "successful nearby node is finished before touring unattempted distant trees");
    require(!RangeWorkBefore({false,true,false,2,1},{true,false,true,0,2}),
        "focused axe cannot starve repeated drop pickups");
    CollectFacts ore; ore.valid=ore.active=ore.canMine=true;
    require(FarPickupKind(ore,CollectMineSlot,FarTreeMask)==CollectKind::Tree,
        "mine-only ore enters the axe category without a pickup slot or material switch");
    ore.naturalMaterial=true;
    require(FarPickupKind(ore,CollectMineSlot|(1u<<4),FarMaterialMask)==CollectKind::None&&
        !FarPickupAllowed(ore,CollectMineSlot|(1u<<4)),"ore never falls through to a generic material pickup");
    require(FarPickupKind(ore,CollectMineSlot,CollectAll,true)==CollectKind::None,
        "drop refresh cannot attack an ore node");
    for(auto flag:{&CollectFacts::player,&CollectFacts::npc,&CollectFacts::blacklisted,&CollectFacts::furniture,
        &CollectFacts::specialItem,&CollectFacts::clientOnly,&CollectFacts::flower,&CollectFacts::crop,
        &CollectFacts::drop,&CollectFacts::fruit,&CollectFacts::tree,&CollectFacts::beach,&CollectFacts::insect,&CollectFacts::fish}) {
        auto denied=ore; denied.*flag=true;
        require(!FarAxeAllowed(denied,FarTreeMask),"excluded or ambiguous mine cannot authorize an axe attack");
    }
    auto inactive=ore; inactive.active=false;
    require(!FarAxeAllowed(inactive,FarTreeMask),"inactive ore cannot reach the axe helper");
    inactive=ore; inactive.valid=false;
    require(!FarAxeAllowed(inactive,FarTreeMask),"recycled ore cannot reach the axe helper");
    CollectFacts tree; tree.valid=tree.active=tree.tree=true; tree.dropCount=3; tree.fruitCount=0;
    require(FarPickupKind(tree,CollectCutSlot,FarTreeMask)==CollectKind::Tree,
        "fruitless tree with chopping drops uses axe without shake permission");
    tree.dropCount=0;
    require(FarPickupKind(tree,CollectCutSlot,FarTreeMask)==CollectKind::None,
        "depleted tree stops even while its cut slot still exists");
    require(CollectInspectAction(true,5)&&CollectInspectAction(true,6)&&!CollectInspectAction(true,7)&&
        !CollectInspectAction(true,4)&&CollectInspectAction(false,7),"tree inspection reads cut as well as shake slots");
    require(CollectSlotBit(6)==CollectCutSlot&&CollectSlotBit(7)==CollectMineSlot&&
        !(CollectCutSlot&((1u<<6)|(1u<<7)))&&!(CollectMineSlot&((1u<<6)|(1u<<7))),
        "axe slots cannot impersonate pliers or insect net slots");
    require(AxeDropsChanged(3,2)&&AxeDropsChanged(1,0)&&!AxeDropsChanged(3,3)&&
        !AxeDropsChanged(-1,0)&&!AxeDropsChanged(3,-1)&&!AxeDropsChanged(0,3),
        "axe observation confirms only a known chopping-count decrease, not failed reads or regrowth");
    unsigned pickups{},axes{},presses{};
    auto kind=FarPickupKind(ore,CollectMineSlot,FarTreeMask);
    require(DispatchFarCollection(kind,[&]{++pickups;},[&]{++pickups;},[&]{++axes;},[&]{++presses;})&&
        axes==1&&pickups==0&&presses==0,"mine-only target dispatches axe without pickup or simulated button press");
}
void TestCollect() {
    TestRangeAxe();
    using namespace gm;
    require(PlantInReach(1.5f)&&PlantInReach(2.5f)&&!PlantInReach(2.501f)&&!PlantInReach(NAN)&&!PlantInReach(-1),
        "plant dispatch requires a finite nearby pose; teleport acknowledgement alone is insufficient");
    WaterBatch waterBatch;
    FlowerWaterState dry{true,true,false,true},wet{true,true,true,true},denied{true,true,false,false};
    require(waterBatch.Add(1,dry,1.5f,true)&&waterBatch.Add(2,dry,2.5f,true),
        "nearby dry buds share a single watering batch");
    require(!waterBatch.Add(1,dry,1,true)&&!waterBatch.Add(0,dry,1,true)&&!waterBatch.Add(3,dry,20,true),
        "water batch excludes duplicate GUIDs, invalid identities and distant targets");
    require(!waterBatch.Add(3,wet,1,true)&&!waterBatch.Add(4,denied,1,true)&&!waterBatch.Add(5,{},1,true)&&
        !waterBatch.Add(6,dry,1,false)&&waterBatch.targets.size()==2,
        "wet, unknown, disallowed and cooling targets cannot enter a water batch");
    for(uint64_t id=3;id<=16;++id) waterBatch.Add(id,dry,2,true);
    require(waterBatch.targets.size()==WaterBatch::Limit&&!waterBatch.Add(17,dry,2,true),
        "dense flower beds remain bounded to sixteen targets per native call");
    RangePickupCooldown batchCooldown;
    for(auto id:waterBatch.targets) batchCooldown.Reserve(id,7,100,30000,0,false);
    require(std::all_of(waterBatch.targets.begin(),waterBatch.targets.end(),[&](auto id) { return !batchCooldown.Ready(id,7,200,1); })&&
        batchCooldown.Ready(17,7,200,1),"all submitted batch members back off independently while unsent buds remain available");
    CollectFacts looseFruit; looseFruit.valid=looseFruit.active=looseFruit.fruit=looseFruit.naturalMaterial=true;
    looseFruit.farmingBlacklist=looseFruit.blacklisted=true;
    require(FruitPickupOverride(looseFruit,1u<<4),"typed loose fruit with pickup slot is not excluded by private farming blacklist");
    require(!FruitPickupOverride(looseFruit,0),"fruit without a normal pickup slot keeps farming exclusion");
    for(auto flag:{&CollectFacts::player,&CollectFacts::npc,&CollectFacts::furniture,&CollectFacts::specialItem,
        &CollectFacts::tree,&CollectFacts::flower,&CollectFacts::crop,&CollectFacts::beach,&CollectFacts::insect,&CollectFacts::fish}) {
        auto denied=looseFruit; denied.*flag=true;
        require(!FruitPickupOverride(denied,1u<<4),"fruit exception cannot admit protected or ambiguous entities");
    }
    auto unknownFruit=looseFruit; unknownFruit.fruit=false;
    require(!FruitPickupOverride(unknownFruit,1u<<4),"generic resources do not inherit the narrow fruit exception");
    looseFruit.blacklisted=looseFruit.farmingBlacklist&&!FruitPickupOverride(looseFruit,1u<<4);
    require(FarPickupKind(looseFruit,1u<<4,FarMaterialMask)==CollectKind::Material&&
        FarPickupKind(looseFruit,1u<<4,FarTreeMask)==CollectKind::None,"eligible fruit enters material pickup under its own category only");
    RangeShakePipeline shakePipeline;
    require(shakePipeline.Ready(100)&&shakePipeline.Begin(10,2,100),"shake pipeline reserves first tree before dispatch");
    require(!shakePipeline.Ready(101)&&!shakePipeline.Begin(20,3,101),"only one tree request waits for response at a time");
    require(!shakePipeline.Reply(20,179,120)&&!shakePipeline.Take(120).guid,"unrelated manual response cannot stall or complete the pending tree");
    require(shakePipeline.Reply(10,0,150)&&!shakePipeline.Reply(10,179,151),"first matching response retained without replaying duplicates");
    auto shakeResult=shakePipeline.Take(151);
    require(shakeResult.guid==10&&shakeResult.serial==2&&shakeResult.replied&&shakeResult.code==0,"matched result retains target identity for scoped cooldown");
    require(!shakePipeline.Ready(300)&&shakePipeline.Ready(301)&&shakePipeline.Begin(20,3,301),"next tree advances after drop refresh grace instead of fixed two seconds");
    require(shakePipeline.Reply(20,179,330),"failed tree reply recorded");
    shakeResult=shakePipeline.Take(331);
    require(shakeResult.guid==20&&shakeResult.code==179&&shakePipeline.Ready(481),"failed tree does not pause every tree for two minutes");
    require(shakePipeline.Begin(30,4,500)&&!shakePipeline.Take(1999).guid,"missing response waits only bounded timeout");
    shakeResult=shakePipeline.Take(2000);
    require(shakeResult.guid==30&&!shakeResult.replied&&shakePipeline.Ready(2150),"timeout releases pipeline without fabricating a successful reply");
    require(shakePipeline.Begin(40,5,2200),"another tree can run after timeout");
    shakePipeline.Clear();
    require(!shakePipeline.Reply(40,0,2250)&&shakePipeline.Ready(2250),"scene reset discards outstanding response tracking");
    require(RangeDropInteraction(true,true,true,0),"nearby ground drop prefers normal game pickup interaction");
    require(!RangeDropInteraction(true,true,false,0)&&!RangeDropInteraction(true,true,true,-1),
        "unreachable or slotless drop retains direct range request path");
    require(!RangeDropInteraction(false,true,true,0)&&!RangeDropInteraction(true,false,true,0),
        "non-drop and failed reads cannot initiate a drop interaction");
    require(!ShakeReplyNeedsBackoff(0)&&!ShakeReplyNeedsBackoff(169)&&ShakeReplyNeedsBackoff(0xC15E)&&ShakeReplyNeedsBackoff(-1),
        "shake failure backoff matches native callback success/ignored codes without treating its generic tip as a specific error");
    RangePickupCooldown rangeRetry;
    require(!farPickupEnabled.load(),"continuous range collection starts disabled");
    require(rangeRetry.Ready(123,7,100)&&!rangeRetry.Ready(0,7,100),"range cooldown permits a valid fresh target only");
    rangeRetry.Reserve(123,7,100);
    require(!rangeRetry.Ready(123,7,101)&&!rangeRetry.Ready(123,7,2099),"ordinary target retry waits two seconds, not thirty");
    require(rangeRetry.Ready(123,7,2100)&&rangeRetry.Ready(123,8,101)&&rangeRetry.Ready(456,7,101),
        "cooldown boundary, replacement serial and different target remain eligible");
    rangeRetry.Reserve(123,7,30100);
    require(!rangeRetry.Ready(123,7,30101),"a retry is reserved again before invoking the game");
    rangeRetry.Clear();
    require(rangeRetry.Ready(123,7,30101),"world change clears old target cooldowns");
    require(!RangePickupRefresh(false,false,249)&&RangePickupRefresh(false,false,250),"completed scans refresh after 250ms without waiting for observations");
    require(!RangePickupRefresh(false,true,16000)&&RangePickupRefresh(true,true,100),
        "scan progress is preserved while walking, but changed settings discard stale targets");
    rangeRetry.Reserve(77,1,1000,2000,20,true);
    require(!rangeRetry.Ready(77,1,1499,2)&&rangeRetry.Ready(77,1,1500,2),"approaching a target permits retry after 500ms but never a same-frame replay");
    require(!rangeRetry.Ready(77,1,1500,19)&&!rangeRetry.Ready(77,1,1500,NAN)&&!rangeRetry.Ready(77,1,1500,-1),
        "small movement and invalid distances cannot bypass retry cooldown");
    rangeRetry.Reserve(88,1,1000,120000,20,false);
    require(!rangeRetry.Ready(88,1,1500,1)&&!rangeRetry.Ready(88,1,120999,1),"walking closer cannot bypass a failed tree's backoff");
    require(rangeRetry.Attempted(77,1)&&!rangeRetry.Attempted(77,2)&&!rangeRetry.Attempted(99,1),"retry history distinguishes fresh and replacement identities");
    require(RangeQueueBefore(false,1,40,true,0,1)&&!RangeQueueBefore(true,0,1,false,1,40),
        "fresh eligible targets are not starved by near unresolved retries");
    require(RangeQueueBefore(false,0,20,false,1,1)&&RangeQueueBefore(false,0,1,false,0,20),
        "equal-attempt targets retain ground-drop and distance priority");
    require(RangeDispatchLimit(0)==4&&RangeDispatchLimit(1)==1&&RangeDispatchLimit(750)==1,
        "zero interval permits bounded multi-target dispatch while positive intervals remain single-call");
    require(RangeObservationTime(CollectKind::Material)==1500&&RangeObservationTime(CollectKind::Flower)==1500&&
        RangeObservationTime(CollectKind::Tree)==5000,"ordinary observations finish sooner without shortening tree fruit-settle observations");
    std::array<uint32_t,6> tags{100,200,300,400,500,600};
    require(CollectActionKind(0,tags)==CollectKind::None&&CollectActionKind(499,tags)==CollectKind::None&&
        CollectActionKind(501,tags)==CollectKind::None,"collection action whitelist rejects unknown, zero and similar IDs");
    require(CollectActionKind(100,tags)==CollectKind::Flower&&CollectActionKind(200,tags)==CollectKind::Crop&&
        CollectActionKind(300,tags)==CollectKind::Crop&&CollectActionKind(400,tags)==CollectKind::Dew&&
        CollectActionKind(500,tags)==CollectKind::Material&&CollectActionKind(600,tags)==CollectKind::Tree,"only exact loaded action IDs select collection categories");
    CollectFacts resource; resource.valid=resource.active=resource.naturalMaterial=true;
    require(CollectAllowed(CollectKind::Material,resource,CollectAll),"collect permits confirmed natural resources");
    require(FarPickupAllowed(resource,1u<<4)&&!FarPickupAllowed(resource,1u<<3)&&!FarPickupAllowed(resource,0),
        "one-shot pickup requires the exact generic pick slot and a known resource");
    auto farDrop=resource; farDrop.naturalMaterial=false; farDrop.drop=true;
    require(FarPickupAllowed(farDrop,0)&&FarPickupKind(farDrop,0,FarMaterialMask)==CollectKind::Material,
        "confirmed ground drop is eligible without a generic interaction slot");
    auto excludedDrop=farDrop; excludedDrop.furniture=true;
    require(!FarPickupAllowed(excludedDrop,0),"slotless ground drop cannot override furniture exclusion");
    excludedDrop=farDrop; excludedDrop.blacklisted=true;
    require(!FarPickupAllowed(excludedDrop,0),"slotless ground drop cannot override the pickup blacklist");
    auto whiteAmaryllis=resource; whiteAmaryllis.naturalMaterial=false; whiteAmaryllis.flower=true;
    whiteAmaryllis.crop=CollectCropIdentity(false,true,0x3);
    whiteAmaryllis.flowerStateKnown=true;
    require(!whiteAmaryllis.crop&&FarPickupKind(whiteAmaryllis,0x3,FarFlowerMask)==CollectKind::Flower,
        "observed white amaryllis slots 0x3 no longer misclassify the flower as a crop");
    require(CollectCropIdentity(true,true,0x3)&&CollectCropIdentity(false,false,0x2)&&!CollectCropIdentity(false,true,0x2),
        "real crop tags remain authoritative while flower harvest slots alone do not identify crops");
    require(RangePickupPriority(CollectKind::Material,true)<RangePickupPriority(CollectKind::Material,false)&&
        RangePickupPriority(CollectKind::Flower,false)<RangePickupPriority(CollectKind::Tree,false),
        "ground drops outrank weeds and flower/material collection outranks additional shaking");
    rangeRetry.Reserve(456,7,1000,120000);
    require(!rangeRetry.Ready(456,7,120999)&&rangeRetry.Ready(456,7,121000),
        "unchanged tree backoff lasts two minutes without blocking other serials");
    require(FarPickupAllowed(farDrop,1u<<4),"actual ground drops use the generic pickup request");
    CollectFacts flowerPlant; flowerPlant.valid=flowerPlant.active=flowerPlant.flower=flowerPlant.flowerStateKnown=true;
    require(FarPickupKind(flowerPlant,0,FarFlowerMask)==CollectKind::Flower,
        "known unharvested flower plant selects the flower route without a visible pickup UI");
    require(FarPickupKind(flowerPlant,0x3f,FarMaterialMask)==CollectKind::None&&
        FarPickupKind(flowerPlant,0x3f,FarFlowerMask,true)==CollectKind::None,"flowers never enter generic pickup or the new-drop pass");
    for(bool CollectFacts::* deny : {&CollectFacts::flowerHarvested,&CollectFacts::crop,&CollectFacts::tree,
        &CollectFacts::blacklisted,&CollectFacts::furniture,&CollectFacts::specialItem,&CollectFacts::player,&CollectFacts::npc}) {
        auto denied=flowerPlant; denied.*deny=true;
        require(FarPickupKind(denied,0x3f,FarFlowerMask)==CollectKind::None,"flower readiness never overrides exclusions or picked state");
    }
    flowerPlant.flowerStateKnown=false;
    require(FarPickupKind(flowerPlant,0x3f,FarFlowerMask)==CollectKind::None,"unknown flower state or unavailable binding does not send an action");
    auto flowerArgs=MakeFlowerPickArgs(0x123456789ABCDEF0ull,0xFEDCBA9876543210ull);
    require(flowerArgs.picker==0x123456789ABCDEF0ull&&flowerArgs.target==0xFEDCBA9876543210ull&&
        flowerArgs.tool==0&&flowerArgs.operation==12&&flowerArgs.index==0&&flowerArgs.enabled&&!flowerArgs.npc,
        "flower call preserves native picker/target order, full GUIDs and task arguments");
    { int pickups=0,flowers=0,shakes=0,presses=0;
    auto route=[&](CollectKind k) { return DispatchFarCollection(k,[&]{++pickups;},[&]{++flowers;},[&]{++shakes;},[&]{++presses;}); };
    require(route(CollectKind::Flower)&&pickups==0&&flowers==1&&shakes==0&&presses==0,"flower route never dispatches a generic pickup or shake");
    require(route(CollectKind::Tree)&&pickups==0&&flowers==1&&shakes==1&&presses==0,"range tree/ore route only dispatches the axe callback");
    require(route(CollectKind::Material)&&pickups==1&&flowers==1&&shakes==1&&presses==0,"material route only dispatches pickup");
    require(route(CollectKind::Crop)&&route(CollectKind::Dew)&&pickups==1&&flowers==1&&shakes==1&&presses==2,
        "crop and dew route through the interaction press, never another action");
    require(!route(CollectKind::None)&&pickups==1&&flowers==1&&shakes==1&&presses==2,
        "unsupported category cannot fall through to another action"); }
    CollectFacts fruitTree; fruitTree.valid=fruitTree.active=fruitTree.tree=fruitTree.shakeAllowed=true; fruitTree.fruitCount=2;
    fruitTree.dropCount=3;
    require(FarPickupKind(fruitTree,0,FarTreeMask)==CollectKind::Tree,
        "F6 chop-ready tree selects the axe action without requiring UI interaction slots");
    require(FarPickupKind(fruitTree,0x3f,FarMaterialMask)==CollectKind::None&&
        FarPickupKind(resource,0x10,FarTreeMask)==CollectKind::None,"F6 material and tree switches are independent");
    require(FarPickupKind(fruitTree,0x3f,FarTreeMask,true)==CollectKind::None&&
        FarPickupKind(resource,0x10,FarMaterialMask,true)==CollectKind::None&&
        FarPickupKind(farDrop,0x10,FarMaterialMask,true)==CollectKind::Material,"follow-up scan selects only drops and cannot shake again");
    { auto drained=fruitTree; drained.dropCount=0;
        require(FarPickupKind(drained,0x3f,FarTreeMask)==CollectKind::None,"trees with no chops left cannot be queued"); }
    { auto unknown=fruitTree; unknown.dropCount=-1;
        require(FarPickupKind(unknown,0x3f,FarTreeMask)==CollectKind::Tree,"unknown chop count still attempts the axe"); }
    auto deniedTree=fruitTree; deniedTree.shakeAllowed=false;
    require(FarPickupKind(deniedTree,0x3f,FarTreeMask)==CollectKind::Tree,"chopping no longer depends on the shake permission");
    deniedTree=fruitTree; deniedTree.furniture=true;
    require(FarPickupKind(deniedTree,0x3f,FarTreeMask)==CollectKind::None,"furniture exclusion still overrides fruit/tree identity");
    for(bool CollectFacts::* deny : {&CollectFacts::player,&CollectFacts::npc,&CollectFacts::blacklisted,
        &CollectFacts::furniture,&CollectFacts::specialItem,&CollectFacts::tree,&CollectFacts::flower,&CollectFacts::crop}) {
        auto denied=resource; denied.*deny=true;
        require(!FarPickupAllowed(denied,0x3f),"one-shot rejects excluded objects and actions requiring harvesting or shaking");
    }
    auto invalid=resource; invalid.active=false;
    require(!FarPickupAllowed(invalid,1u<<4),"one-shot rejects inactive targets at dispatch");
    invalid=resource; invalid.valid=false;
    require(!FarPickupAllowed(invalid,1u<<4),"one-shot rejects recycled/invalid identities at dispatch");
    require(FarPickupInRange(200,200)&&FarPickupInRange(30,30)&&!FarPickupInRange(200.01f,200),"far pickup range supports 200m with an inclusive boundary");
    require(!FarPickupInRange(NAN,30)&&!FarPickupInRange(INFINITY,30)&&!FarPickupInRange(-1,30)&&
        !FarPickupInRange(1,NAN)&&!FarPickupInRange(1,201),"far pickup rejects invalid distances and radius values");
    auto other=resource; other.naturalMaterial=false;
    require(!CollectAllowed(CollectKind::Material,other,CollectAll),"generic pickup without resource type is excluded");
    require(!CollectAllowed(CollectKind::None,resource,CollectAll),"unknown / generic furniture interaction is never selected");
    for(bool CollectFacts::* deny : {&CollectFacts::player,&CollectFacts::npc,&CollectFacts::blacklisted,&CollectFacts::furniture,&CollectFacts::specialItem}) {
        auto blocked=resource; blocked.*deny=true;
        for(unsigned k=0;k<CollectKindCount;++k) {
            blocked.flower=blocked.crop=blocked.tree=blocked.shakeAllowed=true; blocked.fruitCount=3;
            require(!CollectAllowed(static_cast<CollectKind>(k),blocked,CollectAll),"deny classification overrides every collection category");
        }
    }
    auto crop=resource; crop.crop=true;
    require(CollectAllowed(CollectKind::Crop,crop,CollectAll),"harvest action plus crop identity accepted");
    crop.immatureCrop=true;
    require(!CollectAllowed(CollectKind::Crop,crop,CollectAll),"growing or dying crops excluded");
    auto flower=resource; flower.flower=true;
    require(CollectAllowed(CollectKind::Flower,flower,CollectAll),"flower action plus flower identity accepted");
    flower.flower=false;
    require(!CollectAllowed(CollectKind::Flower,flower,CollectAll),"flower action alone cannot classify other objects");
    resource.active=false;
    require(!CollectAllowed(CollectKind::Material,resource,CollectAll),"despawned / inactive target rejected at execution");
    resource.active=true; resource.valid=false;
    require(!CollectAllowed(CollectKind::Material,resource,CollectAll),"invalid serial target rejected at execution");
    resource.valid=true;
    require(!CollectAllowed(CollectKind::Material,resource,7),"category disabled while scanning is rejected");
    require(CollectInRange(60,60)&&CollectInRange(0,1)&&!CollectInRange(60.001f,60)&&!CollectInRange(1,61),"collection radius supports 60m and rejects outside or excessive radius");
    require(!CollectInRange(NAN,5)&&!CollectInRange(INFINITY,5)&&!CollectInRange(-1,5)&&!CollectInRange(2,NAN),"invalid collection positions / radius rejected");
    SharedCollect shared; auto settings=shared.Settings();
    require(!settings.enabled&&settings.radius==5&&settings.mask==CollectDefaults,"collection starts disabled with 5m radius");
    settings.radius=INFINITY; settings.intervalMs=0; settings.mask=~0u; shared.Configure(settings); settings=shared.Settings();
    require(settings.radius==5&&settings.intervalMs==0&&settings.mask==CollectAll,"collection settings preserve zero interval and sanitize radius/mask");
    settings.radius=100; settings.intervalMs=99999; shared.Configure(settings);
    require(shared.Settings().radius==60&&shared.Settings().intervalMs==3000,"collection configuration upper limits enforced");
    CollectFacts tree; tree.valid=tree.active=tree.tree=tree.shakeAllowed=true; tree.fruitCount=3; tree.dropCount=3;
    require(CollectAllowed(CollectKind::Tree,tree,CollectAll),"tree with chops left is eligible for the axe");
    require(!CollectAllowed(CollectKind::Tree,tree,CollectDefaults),"automatic chopping is independently disabled by default");
    tree.dropCount=0;
    require(!CollectAllowed(CollectKind::Tree,tree,CollectAll),"fully chopped tree is rejected when rechecked before interaction");
    tree.dropCount=-1;
    require(CollectAllowed(CollectKind::Tree,tree,CollectAll),"unknown chop count still attempts the axe and lets the game reject it");
    tree.dropCount=2; tree.tree=false;
    require(!CollectAllowed(CollectKind::Tree,tree,CollectAll),"chop count cannot qualify a non-tree object");
    tree.tree=true; tree.shakeAllowed=false;
    require(CollectAllowed(CollectKind::Tree,tree,CollectAll),"tree permission no longer gates chopping");
    require(TreeFruitLabel(-1)=="Fruit: unknown"&&TreeFruitLabel(0)=="No fruit"&&TreeFruitLabel(3)=="Fruit: 3","tree labels distinguish failed reads, empty trees and actual fruit counts");
    CollectCooldown cooldown;
    CollectFacts worldResource; worldResource.valid=worldResource.active=worldResource.naturalMaterial=true;
    require(CollectSelect(worldResource,1u<<4,CollectAll)==4,"resource pickup is selected from actual slots without relying on an unrelated priority tag");
    require(CollectSelect(worldResource,0,CollectAll)==-1,"resource type alone cannot cause an interaction without an allowed slot");
    worldResource.furniture=true;
    require(CollectSelect(worldResource,1u<<4,CollectAll)==-1,"a generic pickup slot cannot override furniture exclusion");
    worldResource.furniture=false; worldResource.crop=true;
    require(CollectSelect(worldResource,1u<<2,CollectAll)==2,"secondary harvest slot is considered when first harvest slot is missing");
    worldResource.immatureCrop=true;
    require(CollectSelect(worldResource,1u<<2,CollectAll)==-1,"available harvest slot does not override an immature crop state");
    CollectFacts drop; drop.valid=drop.active=drop.drop=true;
    require(CollectSelect(drop,1u<<4,CollectAll)==4,"typed drop with pickup slot is eligible without an unrelated natural material tag");
    drop.furniture=true;
    require(CollectSelect(drop,1u<<4,CollectAll)==-1,"typed drop does not override furniture exclusion");
    drop.furniture=false; drop.specialItem=true;
    require(CollectSelect(drop,1u<<4,CollectAll)==-1,"typed drop does not override special item exclusion");
    drop.specialItem=false; drop.blacklisted=true;
    require(CollectSelect(drop,1u<<4,CollectAll)==-1,"typed drop does not override game pickup blacklist");
    drop.blacklisted=false; drop.drop=false;
    require(CollectSelect(drop,1u<<4,CollectAll)==-1,"unrecognized generic gadget with pickup slot remains excluded");
    drop.drop=true;
    require(CollectSelect(drop,0,CollectAll)==-1&&CollectSelect(drop,1u<<4,CollectAll&~(1u<<unsigned(CollectKind::Material)))==-1,
        "typed drops still require a pickup slot and enabled category");
    CollectPressSequence press; unsigned releases{};
    auto release=[&]{++releases;}; press.Begin(1000);
    require(!press.Finish(1000,false,release)&&!press.Finish(1049,false,release)&&releases==0,
        "full collection press is not immediately followed by release in the same heartbeat");
    require(press.Finish(1050,false,release)&&releases==1&&!press.Active()&&!press.Finish(1100,false,release),
        "collection releases exactly once after the next heartbeat");
    press.Begin(2000);
    require(press.Finish(2001,true,release)&&releases==2,"menu opening or disabling collection can release a pending press immediately");
    press.Begin(3000); press.Clear();
    require(!press.Finish(4000,true,release)&&releases==2,"scene/player replacement drops old release identity without acting in new world");
    bool caught=false; volatile bool failRelease=true; press.Begin(5000);
    try { press.Finish(5050,false,[&]{++releases;if(failRelease) throw std::runtime_error("release failed");}); }
    catch(const std::exception&) {caught=true;}
    require(caught&&!press.Active()&&!press.Finish(5100,true,release)&&releases==3,"partial release failure is propagated without a duplicate dispatch");
    require(ObserveCollection(true,true,true,100,100,false,-1,-1,4999)==CollectObservation::Pending&&
        ObserveCollection(true,true,true,100,100,false,-1,-1,5000)==CollectObservation::Unconfirmed,"dispatched interaction with unchanged target times out instead of claiming pickup");
    require(ObserveCollection(true,true,false,100,0,false,-1,-1,100)==CollectObservation::WorldChanged&&
        ObserveCollection(true,true,true,100,100,true,3,0,100)==CollectObservation::WorldChanged,"target disappearance and fruit reduction are observed as world changes only");
    require(ObserveCollection(false,true,false,100,0,false,-1,-1,100)==CollectObservation::Unconfirmed&&
        ObserveCollection(true,false,false,100,0,false,-1,-1,100)==CollectObservation::Pending,"scene switches and read failures never confirm collection");
    require(ObserveCollection(true,true,true,100,100,true,3,0,100,true)==CollectObservation::Interrupted&&
        ObserveCollection(true,true,false,100,0,false,-1,-1,100,true)==CollectObservation::Interrupted,
        "manual input takes precedence over fruit decrease or target disappearance");
    require(ObserveCollection(true,false,true,100,100,true,3,3,100,true)==CollectObservation::Interrupted,
        "manual input cancels attribution even when the target read failed");
    unsigned presses{},shakes{};
    auto pressAction=[&]{++presses;}; auto shakeAction=[&]{++shakes;};
    require(DispatchCollection(CollectKind::Tree,pressAction,shakeAction)&&presses==0&&shakes==1,
        "automatic tree action calls the dedicated shake helper without a duplicate button press");
    require(DispatchCollection(CollectKind::Flower,pressAction,shakeAction)&&DispatchCollection(CollectKind::Material,pressAction,shakeAction)&&
        presses==2&&shakes==1,"flower and material actions preserve the full press route");
    require(!DispatchCollection(CollectKind::None,pressAction,shakeAction)&&presses==2&&shakes==1,
        "excluded collection kind cannot invoke either game action");
    caught=false; volatile bool failShake=true;
    try { DispatchCollection(CollectKind::Tree,pressAction,[&]{++shakes;if(failShake) throw std::runtime_error("shake failed");}); }
    catch(const std::exception&) {caught=true;}
    require(caught&&presses==2&&shakes==2,"shake failure propagates without retrying through a second interaction route");
    require(cooldown.Ready(10,1,1000)&&!cooldown.Ready(0,1,1000),"only nonzero target identities eligible");
    cooldown.Attempt(10,1,1000,750,true);
    require(!cooldown.Ready(11,1,1749)&&cooldown.Ready(11,1,1750),"global interval prevents multiple target requests in a burst");
    require(!cooldown.Ready(10,1,5999)&&cooldown.Ready(10,1,6000),"accepted interaction has 5s per-target cooldown");
    require(cooldown.Ready(10,2,1750),"replacement serial does not inherit previous entity cooldown");
    cooldown.Attempt(10,2,6000,0,false);
    require(cooldown.Ready(11,1,6000)&&!cooldown.Ready(10,2,8999)&&cooldown.Ready(10,2,9000),
        "zero interval permits the next target immediately while the same rejected target still backs off for 3s");
    cooldown.Clear(); require(cooldown.Ready(10,2,7000),"new player or scene clears old collection identities");
    cooldown.Defer(10,2,7000);
    require(!cooldown.Ready(10,2,7999)&&cooldown.Ready(11,1,7000)&&cooldown.Ready(10,2,8000),"unreachable nearest resource backs off without blocking other targets");
}
