#pragma once
void TestUnstuck() {
    gm::UnstuckAction action; unsigned calls=0;
    auto accepted=[&](bool& result) { ++calls; result=true; return true; };
    require(action.Run(1000,accepted)==gm::UnstuckResult::Requested&&calls==1,"unstuck issues exactly one native recovery call");
    require(action.Run(1001,accepted)==gm::UnstuckResult::Cooldown&&calls==1,"unstuck duplicate does not invoke native recovery");
    require(action.Run(1999,accepted)==gm::UnstuckResult::Cooldown&&calls==1,"unstuck debounce remains in effect until deadline");
    require(action.Run(2000,accepted)==gm::UnstuckResult::Requested&&calls==2,"unstuck allows a later explicit click");
    auto declined=[&](bool& result) { ++calls; result=false; return true; };
    require(action.Run(3000,declined)==gm::UnstuckResult::Rejected&&calls==3,"game rejection is reported without retry or fallback teleport");
    auto failure=[&](bool&) { ++calls; return false; };
    require(action.Run(4000,failure)==gm::UnstuckResult::Failed&&calls==4,"failed native call is not reported as accepted");
    require(action.Run(4001,accepted)==gm::UnstuckResult::Cooldown&&calls==4,"failed unstuck attempt is also debounced");
}
