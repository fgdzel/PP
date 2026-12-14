#pragma once
inline void TestCreatureCollection() {
    using namespace gm;
    CollectFacts creature; creature.valid=creature.active=creature.beach=creature.creatureCatchable=true;
    require(FarPickupKind(creature,1u<<6,FarBeachMask)==CollectKind::Beach,"catchable beach creature with exact pliers slot uses beach route");
    require(FarPickupKind(creature,0,FarBeachMask)==CollectKind::Beach,"native-catchable typed beach creature does not require a visible interaction slot");
    require(FarPickupKind(creature,1u<<6,FarInsectMask)==CollectKind::None,"beach and insect switches are independent");
    require(FarPickupKind(creature,1u<<6,FarBeachMask,true)==CollectKind::None,"new drop scan never captures a living creature");
    creature.naturalMaterial=true;
    require(!FarPickupAllowed(creature,0xff)&&FarPickupKind(creature,0xff,FarMaterialMask)==CollectKind::None,
        "living creature never falls back to generic material pickup");
    creature.naturalMaterial=false;
    for(auto flag:{&CollectFacts::player,&CollectFacts::npc,&CollectFacts::blacklisted,&CollectFacts::furniture,
        &CollectFacts::specialItem,&CollectFacts::tree,&CollectFacts::flower,&CollectFacts::crop,&CollectFacts::drop,&CollectFacts::insect,&CollectFacts::fish}) {
        auto denied=creature; denied.*flag=true;
        require(FarPickupKind(denied,0xff,FarCreatureMask)==CollectKind::None,"excluded or ambiguous target never enters a capture route");
    }
    for(auto flag:{&CollectFacts::valid,&CollectFacts::active,&CollectFacts::creatureCatchable}) {
        auto denied=creature; denied.*flag=false;
        require(FarPickupKind(denied,0xff,FarCreatureMask)==CollectKind::None,"invalid inactive or uncatchable creature is rejected");
    }
    creature.beach=false; creature.insect=true;
    require(FarPickupKind(creature,1u<<7,FarInsectMask)==CollectKind::Insect,"typed insect with exact net slot uses insect route");
    require(FarPickupKind(creature,1u<<6,FarInsectMask)==CollectKind::None,"pliers slot cannot substitute for insect interaction");
    require(FarPickupKind(creature,1u<<7,FarBeachMask)==CollectKind::None,"disabled insect category cannot be captured by beach switch");
    CreatureToolIdentity held{41,9001,3};
    require(held.Same({41,9001,3}),"same equipped tool entity serial and make identity survives revalidation");
    require(!held.Same({42,9001,3})&&!held.Same({41,9002,3})&&!held.Same({41,9001,4})&&!CreatureToolIdentity{}.Same({}),
        "tool switch recycled entity and empty hand all reject stale capture context");
    creature.insect=false; creature.fish=true;
    require(FarPickupKind(creature,0,FarFishMask)==CollectKind::Fish,"identified fish use independent range-fish route without a net slot");
    require(FarPickupKind(creature,0xff,FarBeachMask|FarInsectMask|FarMaterialMask)==CollectKind::None&&
        FarPickupKind(creature,0xff,FarFishMask,true)==CollectKind::None,"disabled fish and drop-only scans cannot capture fish");
    creature.naturalMaterial=true;
    require(!FarPickupAllowed(creature,0xff),"fish never fall back to generic pickup even with material tags");
    for(auto flag:{&CollectFacts::player,&CollectFacts::npc,&CollectFacts::blacklisted,&CollectFacts::furniture,
        &CollectFacts::specialItem,&CollectFacts::tree,&CollectFacts::flower,&CollectFacts::crop,&CollectFacts::drop,&CollectFacts::insect,&CollectFacts::beach}) {
        auto denied=creature; denied.*flag=true;
        require(FarPickupKind(denied,0xff,FarCreatureMask)==CollectKind::None,"fish exclusions and ambiguous families are rejected");
    }
    auto request=MakeRangeFishArgs(10,20,9001);
    require(request.picker==10&&request.target==20&&request.toolMake==9001&&request.operation==1&&
        request.index==0&&!request.enabled&&!request.npc,"range fish uses actual tool make and verified normal fish operation=1 bool=false");
    require(!(farPickupMask.load()&FarCreatureMask)&&CollectDefaults==15,"new creature switches start off and preserve nearby defaults");
    require(RangeDispatchLimit(0)==4&&RangeObservationTime(CollectKind::Insect)==1500&&RangeObservationTime(CollectKind::Beach)==1500,
        "creatures share fast bounded dispatch without waiting on observation or animation");
}
