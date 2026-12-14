#pragma once
inline void TestFishing() {
    using gm::FishStage;
    gm::FishingController controller;
    auto step=[&](FishStage stage,uint64_t now,bool allowed=true) { return controller.Step(stage,now,10,2,100,allowed,100); };
    require(gm::ParseFishStage("Eat")==FishStage::Eat&&gm::ParseFishStage("Touch")==FishStage::Touch&&
        gm::ParseFishStage("4")==FishStage::Unknown,"fishing uses names and refuses unknown numeric states");
    require(!step(FishStage::Wait,1000)&&!step(FishStage::Touch,1100),"fishing never reels during waiting or nibbling");
    require(!step(FishStage::Eat,1200)&&!step(FishStage::Eat,1299)&&step(FishStage::Eat,1300),"fishing bite delay then hold");
    uint64_t generation=controller.Generation();
    require(step(FishStage::Struggle,2000)&&step(FishStage::Eat,2100)&&controller.Generation()==generation,"fishing sustains one hold through struggle");
    require(!step(FishStage::Success,2500)&&!step(FishStage::Eat,2600),"fishing releases on result and does not repeat same cast");
    step(FishStage::Throw,3000); step(FishStage::Wait,3100); step(FishStage::Eat,3200);
    require(step(FishStage::Eat,3300)&&controller.Generation()==generation+1,"next cast rearms fishing");
    require(!step(FishStage::Struggle,3400,false)&&!step(FishStage::Eat,3500),"focus or menu cancellation prevents same-cast resume");
    step(FishStage::Wait,4000); step(FishStage::Eat,4100); step(FishStage::Eat,4200);
    require(!step(FishStage::Struggle,34200)&&controller.TimedOut(),"fishing releases at 30 second timeout");
    require(!controller.Step(FishStage::Struggle,35000,11,3,200,true,100),"new player in struggle does not start a hold");
    require(!controller.Step(FishStage::Eat,35100,11,3,200,true,100)&&controller.Step(FishStage::Eat,35200,11,3,200,true,100),"new player's bite gets a fresh delay");
    require(!controller.Step(FishStage::Unknown,35300,11,3,200,true,100),"unknown state releases fishing");
    gm::FishingMouseGuard output; int downs{},ups{};
    auto down=[&] { ++downs; return true; }; auto up=[&] { ++ups; return true; };
    auto drive=[&](uint64_t now,uint64_t gen,bool want,bool valid,bool manual=false) { return output.Drive(now,gen,want,valid,manual,down,up); };
    drive(1000,1,true,true); drive(1050,1,true,true);
    require(output.Held()&&downs==1&&ups==0,"mouse backend emits one DOWN for a sustained hold");
    drive(1100,1,true,false);
    require(!output.Held()&&ups==1,"watchdog releases mouse when state is stale or game loses focus");
    drive(1200,1,true,true);
    require(downs==1,"cancelled output generation cannot restart");
    require(drive(1300,2,true,true,true)==gm::FishInputResult::Manual&&downs==1&&ups==1,"manual mouse hold is not taken over or released");
    drive(1400,2,true,true); require(downs==1,"manual hold skips entire bite");
    drive(1500,3,true,true); drive(31500,3,true,true);
    require(!output.Held()&&ups==2,"independent mouse watchdog enforces hold timeout");
    drive(32000,4,true,true);
    auto failUp=[] { return false; };
    require(output.Drive(32100,4,false,false,false,down,failUp)==gm::FishInputResult::ReleaseFailed&&output.Held(),"failed mouse release remains pending for retry");
    drive(32200,4,false,false); require(!output.Held()&&ups==3,"mouse release retry succeeds");
    auto failDown=[] { return false; };
    require(output.Drive(33000,5,true,true,false,failDown,up)==gm::FishInputResult::PressFailed&&!output.Held(),"failed DOWN does not claim mouse held");
    drive(33100,5,true,true); require(downs==3,"failed DOWN is not spammed");
}
