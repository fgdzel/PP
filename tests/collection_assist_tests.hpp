#pragma once
inline void TestCollectionAssist() {
    using namespace gm;
    AutoEatCycle eat;
    require(!eat.Step(100,false,0,true),"unknown stamina never triggers food");
    require(!eat.Step(150,true,0,false),"zero stamina waits for allowed game context");
    require(eat.Step(200,true,0,true),"confirmed zero stamina reserves one native food call");
    require(!eat.Step(250,true,0,true)&&!eat.Step(4199,true,0,true),"zero stamina cannot retry before recovery timeout");
    require(!eat.Step(4200,false,0,true)&&eat.Attempts()==1,"unknown read cannot trigger a food retry");
    require(!eat.Step(4300,true,0,false)&&eat.Attempts()==1,"focus/menu pause cannot consume retry budget");
    require(eat.Step(4400,true,0,true)&&eat.Attempts()==2,"unconfirmed first EatFood call can retry after four seconds at confirmed zero");
    require(!eat.Step(4500,true,1,true)&&!eat.Step(4600,true,0,true)&&eat.Attempts()==2,"brief positive fluctuation does not reset attempts");
    require(!eat.Step(8399,true,0,true)&&eat.Step(8400,true,0,true)&&eat.Exhausted(),"third food attempt respects its own four-second delay");
    require(!eat.Step(12400,true,0,true)&&!eat.Step(90000,true,0,true),"empty food slot cannot cause unbounded repeated consumption");
    eat.Step(91000,true,10,true); eat.Step(91500,true,10,true);
    require(eat.Attempts()==0&&eat.Step(91600,true,0,true),"sustained recovery rearms a new depletion");
    AutoEatCycle recovered; recovered.Step(100,true,0,true);
    require(!recovered.Step(4100,true,5,true)&&!recovered.Step(4600,true,5,true),"observed positive stamina cancels a due retry");
    AssistFoodItem food{71,81,91,2};
    require(FoodMatchesSlot(71,food),"configured stocked item resolves by inventory GUID, retaining separate MakeGUID");
    require(!FoodMatchesSlot(81,food),"quickbar inventory GUID cannot be confused with MakeGUID");
    require(!FoodMatchesSlot(0,food)&&!FoodMatchesSlot(72,food),"empty or stale slot never authorizes eating another item");
    food.count=0; require(!FoodMatchesSlot(71,food),"depleted item cannot be eaten");
    food.count=2; food.make=0; require(!FoodMatchesSlot(71,food),"missing MakeGUID cannot reach the food ability");
    food.make=81; food.config=0; require(!FoodMatchesSlot(71,food),"missing config cannot reach the food ability");
    AutoEatCycle missing;
    for(uint64_t t=100;t<10000;t+=500) missing.Step(t,true,0,false);
    require(missing.Attempts()==0&&missing.Ready(10000),"missing food does not consume any native-call retry budget");
    require(missing.Step(10000,true,0,true)&&!missing.Ready(13999)&&missing.Ready(14000),"native call reserves cooldown before dispatch, including a failed dispatch");
    CollectFacts f; f.valid=f.active=f.insect=true;
    require(CreatureToolCandidate(f,FarInsectMask)==CollectKind::Insect,"insect can enter tool planning before a net-dependent slot exists");
    require(FarPickupKind(f,0,FarInsectMask)==CollectKind::None,"tool planning never bypasses capture slot/catchability checks");
    f.creatureCatchable=true;
    require(FarPickupKind(f,1u<<7,FarInsectMask)==CollectKind::Insect,"net capture requires refreshed catchability and its exact slot");
    for(auto flag:{&CollectFacts::player,&CollectFacts::npc,&CollectFacts::blacklisted,&CollectFacts::furniture,&CollectFacts::specialItem,
        &CollectFacts::tree,&CollectFacts::flower,&CollectFacts::crop,&CollectFacts::drop,&CollectFacts::beach,&CollectFacts::fish}) {
        auto bad=f; bad.*flag=true;
        require(CreatureToolCandidate(bad,FarCreatureMask)==CollectKind::None,"protected or ambiguous targets cannot trigger tool switching");
    }
    require(CreatureToolCandidate(f,FarBeachMask)==CollectKind::None,"disabled category cannot request a tool");
    CollectionToolSwitch tools;
    require(!tools.Begin(CollectKind::Material,99,100)&&!tools.Begin(CollectKind::Beach,0,100),"ordinary resources and nonexistent tools cannot start equip");
    require(tools.Begin(CollectKind::Beach,99,100),"owned pliers reserve an equip before dispatch");
    require(!tools.Begin(CollectKind::Insect,88,101),"only one tool switch may be outstanding");
    require(!tools.Observe(CollectKind::Beach,98,false,200)&&tools.Pending()==CollectKind::Beach,"same type but wrong make GUID does not confirm equip");
    require(!tools.Observe(CollectKind::Beach,99,true,300),"correct held tool still waits for switching/busy state to finish");
    require(tools.Observe(CollectKind::Beach,99,false,400)&&tools.Pending()==CollectKind::None,"actual make GUID and idle state confirm tool switch");
    require(tools.Cooling(CollectKind::Beach,500)&&tools.Ready(CollectKind::Insect,500),"failed/recent category cooldown does not block other tools");
    tools.Begin(CollectKind::Insect,88,1000);
    require(!tools.Observe(CollectKind::None,0,false,3999)&&tools.Pending()==CollectKind::Insect,"tool wait is bounded but does not prematurely time out");
    tools.Observe(CollectKind::None,0,false,4000);
    require(tools.Pending()==CollectKind::None&&!tools.Ready(CollectKind::Insect,4001),"equip timeout clears pending state while retaining category backoff");
    require(tools.Ready(CollectKind::Insect,6000),"timed out tool becomes eligible after bounded backoff");
    tools={}; require(tools.Ready(CollectKind::Beach,10),"new player/world clears previous switch state");
    require(tools.Begin(CollectKind::Tree,123,100),"tree and ore category can request an owned axe");
    require(!tools.Observe(CollectKind::Insect,123,false,200)&&tools.Pending()==CollectKind::Tree,
        "a net cannot confirm the pending axe even with a matching make GUID");
    require(!tools.Observe(CollectKind::Tree,124,false,250)&&tools.Observe(CollectKind::Tree,123,false,300),
        "axe equip waits for the exact owned tool make GUID");
    require(tools.Begin(CollectKind::Water,456,400),"watering shares the owned-tool switch scheduler");
    require(!tools.Observe(CollectKind::Tree,456,false,450)&&!tools.Observe(CollectKind::Water,455,false,500),
        "watering waits for the exact watering can, not an axe or another item");
    require(tools.Observe(CollectKind::Water,456,false,550),"confirmed watering can completes tool switch");
}
