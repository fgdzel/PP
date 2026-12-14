#pragma once
void TestCardEsp() {
    using namespace gm;
    CardTracker t; CardSample s;
    s.table=261; s.time=100; s.local=1; s.hands={{1,7,{}},{2,7,{}}};
    t.Apply(s); require(t.hands.size()==1&&t.hands[0].known.empty(),"initial hidden cards are unknown, not inferred from counts");
    s.events={{2,2,0,0,2,false,{768}}}; s.hands[1].total=8; s.time=200;
    t.Apply(s); t.Apply(s);
    require(t.hands[0].known==std::vector<uint32_t>{768},"duplicate live draw payload counts once");
    s.events[0].index=1; s.hands[1].total=9; s.time=300; t.Apply(s);
    require(t.hands[0].known.size()==2,"separate draws of the same card retain both copies");
    s.events={{2,2,768,2,1,false,{}}}; s.hands[1].total=8; t.Apply(s); t.Apply(s);
    require(t.hands[0].known.size()==1,"playing a known card removes one copy exactly once");
    s.events={{2,2,999,3,1,false,{}}}; s.hands[1].total=7; t.Apply(s);
    require(t.hands[0].known.size()==1,"playing an unknown card preserves other known cards");
    s.events.clear(); s.hands[1].total=6; t.Apply(s);
    require(t.hands[0].known.empty(),"unexplained hand shrink invalidates stale known cards");
    s.round=3; s.events={{2,2,0,0,2,false,{768,769}}}; s.hands[1].total=8; t.Apply(s);
    s.events={{2,2,0,1,6,true,{770}}}; t.Apply(s);
    require(t.hands[0].known==std::vector<uint32_t>{770},"unverified hand-changing effects discard prior assumptions");
    s.round=0; s.events.clear(); s.hands[1].total=7; t.Apply(s);
    require(t.hands[0].known.empty(),"new match round reset clears previous hands");
    s.events={{2,2,0,0,2,false,{768}}}; t.Apply(s);
    auto spectator=s; spectator.table=265; spectator.hands={{4,7,{}},{5,7,{}}}; t.Apply(spectator);
    require(t.table==261&&t.hands[0].known.size()==1,"nearby spectator table cannot overwrite the active match");
    s.active=false; t.Apply(s); require(t.hands.empty()&&!t.table,"settling or leaving clears the overlay");
    s.active=true; s.events={{2,2,0,0,2,false,{768,769}}}; s.hands[1].total=1; t.Apply(s);
    require(t.hands[0].known.empty(),"inconsistent known-card count never produces a fabricated hand");
    t={}; s.events.clear(); s.hands[1].total=3; t.Apply(s);
    s.events={{2,2,0,0,6,false,{}}}; t.Apply(s);
    s.events[0].added={590080,196864,459520,16777473}; s.hands[1].total=7; t.Apply(s); t.Apply(s);
    require(t.hands[0].known.size()==4,"penalty announcement then filled payload adds four cards once");
    CardDecoder d;
    require(d.Decode(768).text=="ID 768","missing encoding metadata falls back to raw card ID");
    // Synthetic layout exercises decoding; actual shifts/enum values are runtime-bound.
    d.shifts={{"Face",0},{"Suit",8},{"Number",16},{"Action",20},{"Wild",24}};
    d.faces={{"Number",0},{"ColoredAction",1},{"Wild",2}}; d.suits={{"Blue",3}};
    d.actions={{"Skip",1}}; d.wilds={{"ColorChange",1}};
    require(d.Decode(768).text=="Blue 0","card number zero remains a valid face");
    require(d.Decode(768|(7u<<16)).text=="Blue 7","card numeric face uses runtime shift layout");
    require(d.Decode(1|768|(1u<<20)).text=="Blue Skip","action face uses action enum");
    require(d.Decode(2|(1u<<24)).text=="ColorChange","wild face does not require a colored suit");
    require(d.Decode(0xFF).text=="ID 255","unrecognized faces stay explicitly undecoded");
}
