#pragma once
void TestAutoCook() {
    using namespace gm;
    require(ExpandCookUses({{11,3,3},{12,1,7}})==std::vector<uint64_t>({11,11,11,12}),
        "native cooking list preserves every ingredient unit, including repeated stack GUIDs");
    require(ExpandCookUses({}).empty()&&ExpandCookUses({{0,1,1}}).empty()&&ExpandCookUses({{11,0,1}}).empty(),
        "native cooking list rejects empty or invalid ingredient reservations");
    require(ExpandCookUses({{11,2,1}}).empty(),"native cooking list cannot exceed reserved inventory stock");
    require(ExpandCookUses({{11,32,40}}).size()==32&&ExpandCookUses({{11,33,40}}).empty()&&
        ExpandCookUses({{11,20,40},{12,13,40}}).empty(),"native cooking list enforces total ingredient limit across stacks");
    std::vector<CookStack> stock{{11,10,1,false},{12,20,1,false},{13,30,3,true}};
    auto assigned=AllocateCookRecipe(stock,{{0,1},{0}});
    require(assigned.size()==2&&assigned[0].count==1&&assigned[1].count==1,
        "recipe allocation reassigns flexible ingredients instead of starving a restrictive slot");
    require(AllocateCookRecipe(stock,{{0},{0}}).empty(),"recipe slots cannot reuse one inventory unit");
    require(AllocateCookRecipe(stock,{{2}}).empty(),"recipe allocation excludes locked stacks");
    stock[0].count=3;
    assigned=AllocateCookRecipe(stock,{{0},{0},{0}});
    require(assigned.size()==1&&assigned[0].guid==11&&assigned[0].count==3&&assigned[0].before==3,
        "recipe minimum quantities aggregate into a single counted inventory use");
    require(AllocateCookRecipe(stock,{{99}}).empty()&&AllocateCookRecipe(stock,{}).empty(),"invalid recipe candidate or missing requirements cannot submit");
    require(AllocateCookRecipe(stock,std::vector<std::vector<size_t>>(33,{0})).empty(),"unexpected recipe size fails closed");
    require(ResolveCookStove(0,false,42,true)==42,"manager cooking screen works with an empty module GUID");
    require(ResolveCookStove(17,true,42,true)==17,"active module target has priority over cached table");
    require(ResolveCookStove(17,false,42,true)==0,"invalid named module target cannot fall back to a different table");
    require(ResolveCookStove(0,false,42,false)==0&&ResolveCookStove(0,false,0,true)==0,
        "missing or stale manager context cannot become a cooking target");
    std::vector<CookStack> merged;
    require(MergeCookStack(merged,{1,10,1,false})&&MergeCookStack(merged,{2,20,1,false})&&merged.size()==2,
        "cooking combines normal and biota inventory stacks");
    require(MergeCookStack(merged,{1,10,1,false})&&merged.size()==2&&ChooseCookIngredients(merged,10,10).empty(),
        "overlapping inventory views cannot double the available ingredient quantity");
    require(!MergeCookStack(merged,{1,10,2,false})&&!MergeCookStack(merged,{1,99,1,false})&&!MergeCookStack(merged,{1,10,1,true}),
        "inconsistent duplicate inventory snapshots fail closed");
    require(MergeCookStack(merged,{0,10,3,false})&&MergeCookStack(merged,{3,10,0,false})&&merged.size()==2,
        "empty inventory entries do not appear as ingredients");
    std::vector<CookStack> bag{{1,10,1,false},{2,10,5,true},{3,20,5,false}};
    require(ChooseCookIngredients(bag,10,10).empty(),"same cooking ingredient twice requires two unlocked units");
    bag.push_back({4,10,1,false});
    auto split=ChooseCookIngredients(bag,10,10);
    require(split.size()==2&&split[0].guid==1&&split[1].guid==4,"same ingredients can come from separate stacks");
    bag[0].count=2;
    auto same=ChooseCookIngredients(bag,10,10);
    require(same.size()==1&&same[0].count==2,"same ingredient stack aggregates to count two");
    auto uses=ChooseCookIngredients(bag,10,20);
    require(uses.size()==2&&uses[0].guid==1&&uses[1].guid==3,"different cooking ingredients reserve one each");
    require(ChooseCookIngredients(bag,0,20).empty()&&ChooseCookIngredients(bag,10,99).empty(),"invalid or missing cooking ingredients never dispatch");
    CookProgress p; p.target=2;
    require(p.Begin(100,40,uses)&&!p.Begin(60000,40,uses),"delayed cooking never sends another pending request");
    require(!p.Accept(41,uses,50,1),"another stove's cooking cannot complete this job");
    auto other=uses; other[0].guid=99;
    require(!p.Accept(40,other,50,1),"different ingredient request cannot complete this job");
    require(!p.Accept(40,uses,0,1)&&!p.Accept(40,uses,50,0),"empty cooking output is not success");
    require(p.Accept(40,uses,50,1)&&!p.Accept(40,uses,50,1),"cooking result is accepted once");
    require(!p.Confirm(bag)&&p.completed==0,"success reply waits for ingredient inventory synchronization");
    --bag[0].count; --bag[2].count;
    require(p.Confirm(bag)&&p.completed==1&&p.pending.empty(),"confirmed ingredient consumption resumes cooking");
    uses=ChooseCookIngredients(bag,10,20);
    require(p.Begin(100000,40,uses)&&!p.Accept(40,uses,50,1),"old reward cannot be counted for a new request");
    require(p.Accept(40,uses,51,1),"next distinct cooking result is accepted");
    bag.erase(bag.begin()); --bag[1].count;
    require(p.Confirm(bag)&&p.completed==2&&!p.Begin(100500,40,uses),"target completion prevents an extra cooking request");
    require(!p.Confirm(bag)&&p.completed==2,"repeat inventory samples cannot double count output");
    auto reversed=uses; std::reverse(reversed.begin(),reversed.end());
    require(CookUsesMatch(uses,reversed),"server ingredient pair ordering does not affect correlation");
    reversed[0].count++;
    require(!CookUsesMatch(uses,reversed),"ingredient quantity mismatch rejects unrelated replies");
    require(!autoCookEnabled,"cooking is off on startup");
    CookProgress direct; direct.target=10;
    std::vector<CookStack> directBag{{70,10,10,false}};
    bool directReady=true;
    for(unsigned n=0;n<10;++n) {
        std::vector<CookUse> currentUses{{70,1,10-n}};
        directReady &= direct.Begin(10+n,40,currentUses);
        directReady &= direct.Accept(40,currentUses,1000+n,1);
        directReady &= !direct.Confirm(directBag); // Still waiting for stock.
        --directBag[0].count;
        directReady &= direct.Confirm(directBag);
    }
    require(directReady&&direct.completed==10,
        "ten recipe portions returning to selection without a dialog reach the target");
    // Regression: target confirmation used to disable the tick while the native
    // cooking session still owned its UI/input. Model a delayed final reply + bag update.
    CookSessionEnd end;
    end.Stop();
    require(end.Next(false,true,true)==CookEndAction::None,"an untouched manual cooking session is never finished by automation");
    CookProgress last; last.target=1;
    std::vector<CookStack> finalBag{{70,10,2,false}};
    const std::vector<CookUse> finalUse{{70,1,2}};
    require(last.Begin(1,40,finalUse),"final portion begins before teardown");
    end.Started(); end.Stop(); // User switches off while the last portion is in flight.
    require(end.Next(!last.pending.empty(),true,true)==CookEndAction::WaitForResult,
        "stopping waits for in-flight cooking rather than tearing down its result callback");
    last.Accept(40,finalUse,71,1);
    require(!last.Confirm(finalBag)&&end.Next(!last.pending.empty(),true,true)==CookEndAction::WaitForResult,
        "a success reply alone cannot finish the native session before stock synchronization");
    finalBag[0].count=1;
    require(last.Confirm(finalBag)&&last.completed==last.target&&end.Next(false,true,true)==CookEndAction::RequestFinish,
        "last confirmed portion requires native Finish instead of immediately becoming idle");
    end.requested=true;
    require(end.Next(false,true,true)==CookEndAction::WaitForSession,
        "successful Finish invocation remains busy until the native session ends");
    for(int i=0;i<20;++i) end.Stop();
    require(end.Next(false,true,true)==CookEndAction::WaitForSession,
        "repeated disabled ticks do not submit duplicate Finish events");
    require(end.Next(false,false,false)==CookEndAction::WaitForSession,
        "failed session reads cannot be mistaken for completed teardown");
    require(end.Next(false,true,false)==CookEndAction::RequestClose,
        "native session termination still requires closing the cooking page");
    require(end.Next(false,false,false)==CookEndAction::WaitForSession,
        "unknown native session state must not close the cooking page");
    end.closeRequested=true;
    require(end.Next(false,true,false)==CookEndAction::Complete,
        "page close is requested once before releasing automation ownership");
    require(end.Next(false,true,true)==CookEndAction::WaitForSession,
        "an active session cannot be declared complete after requesting page close");
    end={}; end.Started(); end.Stop();
    require(end.Next(false,true,false)==CookEndAction::RequestClose,
        "an already ended owned session closes its remaining page without another Finish");
    require(end.Next(true,true,false)==CookEndAction::WaitForResult,
        "a delayed inventory confirmation still blocks cooking page closure");
    end={};
    require(end.Next(false,true,true)==CookEndAction::None,
        "scene invalidation discards ownership without finishing a new world's cooking session");
}
