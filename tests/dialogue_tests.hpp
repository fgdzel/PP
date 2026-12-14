#pragma once
#include "../src/dialogue.hpp"
void TestDialogue() {
    using namespace gm;
    for(const char* name:DialogueUiNativeApis) {
        size_t matches{};
        for(const auto& binding:table_api::bindings) if(std::string(name)==binding.name) ++matches;
        require(matches==1,"dialogue observer APIs use existing unique resolver mappings");
    }
    require(SelectDialogueMode(true,false,true,false,true)==DialogueMode::Auto,"auto mode");
    require(SelectDialogueMode(false,true,true,false,true)==DialogueMode::Skip,"skip works independently");
    require(SelectDialogueMode(true,true,false,false,true)==DialogueMode::Off,"authorization gate");
    require(SelectDialogueMode(true,true,true,true,true)==DialogueMode::Off,"menu pauses input");
    require(SelectDialogueMode(true,true,true,false,false)==DialogueMode::Off,"background pauses input");
    require(DialoguePageName(u"DialogPage(Clone)")&&DialoguePageName(u"UIDialogPage"),"observed dialogue root recognized");
    require(!DialoguePageName(u"CookingDialogPage")&&!DialoguePageName(u"GetItemCommonDialog"),"cooking and reward pages excluded");
    for(auto mode:{DialogueMode::Auto,DialogueMode::Skip}) {
        DialogueSpaceRepeater repeat; DialogueSpacePulse pulse;
        unsigned downs=0,ups=0; uint64_t lastDown=0;
        uint64_t interval=mode==DialogueMode::Skip?250:500;
        // A whole conversation can stay on the same page: text, empty bubbles,
        // terminal lines and visible options must not require a new candidate.
        for(uint64_t now=1000;now<4000;now+=10) {
            auto request=repeat.Observe(now,true,mode,7);
            require(request.manualEpoch==7,"repeat refreshes manual input epoch");
            pulse.Drive(now,request,true,false,[&] {
                if(lastDown) require(now-lastDown==interval,"continuous dialogue respects repeat interval");
                lastDown=now; ++downs; return true;
            },[&] {++ups; return true;});
        }
        require(downs==(mode==DialogueMode::Skip?11u:5u),"same page continues pressing across lines and choices");
        require(ups==downs&&!pulse.Held(),"every repeat releases Space");
        auto closed=repeat.Observe(4000,false,mode,7);
        require(!closed.ready,"closing dialogue clears readiness");
        unsigned before=downs;
        pulse.Drive(4000,closed,true,false,[&] {++downs;return true;},[]{return true;});
        require(downs==before,"no input after dialogue closes");
        auto reopened=repeat.Observe(5000,true,mode,8);
        require(reopened.sequence==0,"reopening waits for a fresh interval without reviving old requests");
        auto next=repeat.Observe(5000+interval,true,mode,8);
        require(next.sequence>closed.sequence,"sequence survives close/reopen");
        repeat.Reset();
        require(repeat.Observe(6000,true,DialogueMode::Off,8).ready==false,"disable cancels repeat");
        require(repeat.Observe(9000,true,mode,8).sequence==0,"resume does not replay accumulated presses");
        require(repeat.Observe(19000,true,mode,8).sequence==next.sequence+1,"long stall produces one pulse, never a catch-up burst");
    }
    {
        DialogueSpaceRepeater repeat; DialogueSpacePulse pulse; unsigned downs=0;
        repeat.Observe(1000,true,DialogueMode::Auto,0);
        repeat.Observe(1500,true,DialogueMode::Auto,0); // Worker misses this request.
        repeat.Reset(); // Menu/focus change occurs before the worker sees it.
        auto resumed=repeat.Observe(2000,true,DialogueMode::Auto,0);
        pulse.Drive(2000,resumed,true,false,[&]{++downs;return true;},[]{return true;});
        require(downs==0,"an unconsumed pre-pause request cannot be revived after resume");
        resumed=repeat.Observe(2500,true,DialogueMode::Auto,0);
        pulse.Drive(2500,resumed,true,false,[&]{++downs;return true;},[]{return true;});
        require(downs==1,"fresh post-resume interval produces one Space press");
        auto closed=repeat.Observe(2510,false,DialogueMode::Auto,0);
        require(pulse.Drive(2510,closed,true,false,[]{return true;},[]{return true;})==DialogueKeyResult::Released,
            "closing dialogue mid-pulse releases Space immediately");
    }
    require(DialogueOwnSpace(VK_SPACE,DialogueSpaceInputTag)&&!DialogueOwnSpace(VK_SPACE,0)&&
        !DialogueOwnSpace(VK_RETURN,DialogueSpaceInputTag),"only tagged dialogue Space bypasses Iris flight/hotkey handling");
    {
        DialogueSpacePulse pulse; unsigned downs{},ups{};
        auto down=[&]{++downs; return true;}; auto up=[&]{++ups; return true;};
        DialogueSpaceRequest request{1000,1,true};
        require(pulse.Drive(1000,request,true,false,down,up)==DialogueKeyResult::Pressed&&pulse.Held(),"ready dialogue sends Space down once");
        require(pulse.Drive(1020,request,true,true,down,up)==DialogueKeyResult::Idle&&downs==1,"synthetic held key cannot cause repeated Space downs");
        require(pulse.Drive(1060,request,true,true,down,up)==DialogueKeyResult::Released&&!pulse.Held()&&ups==1,"Space releases after a short pulse");
        require(pulse.Drive(1080,request,true,false,down,up)==DialogueKeyResult::Idle&&downs==1,"one request cannot advance multiple lines");
        request={1100,2,true};
        require(pulse.Drive(1100,request,true,true,down,up)==DialogueKeyResult::Manual,"physical Space is left to the player");
        require(pulse.Drive(1150,request,true,false,down,up)==DialogueKeyResult::Idle,"skipped manual request does not replay after key release");
        request={1200,3,true};
        require(pulse.Drive(1200,request,false,false,down,up)==DialogueKeyResult::Idle,"menu/focus/authorization gate suppresses key down");
        require(pulse.Drive(1210,request,true,false,down,up)==DialogueKeyResult::Idle,"cancelled request cannot replay when focus returns");
        require(pulse.Drive(1500,{1200,4,true},true,false,down,up)==DialogueKeyResult::Idle,"stale UI observation cannot press Space");
        require(pulse.Drive(1500,{1600,5,true},true,false,down,up)==DialogueKeyResult::Idle,"future observation cannot press Space");
        require(pulse.Drive(1700,{1700,6,false},true,false,down,up)==DialogueKeyResult::Idle,"visible choices or blocked UI never request input");
        request={2000,7,true};
        require(pulse.Drive(2000,request,true,false,down,up)==DialogueKeyResult::Pressed,"next independently validated line gets its own pulse");
        require(pulse.Drive(2001,request,false,true,down,up)==DialogueKeyResult::Released,"focus loss or disable releases immediately");
        request={3000,8,true}; pulse.Drive(3000,request,true,false,down,up);
        require(pulse.Drive(4000,request,true,true,down,up)==DialogueKeyResult::Released,"worker releases key even if Unity stops updating");
    }
    {
        DialogueSpacePulse pulse; unsigned ups{};
        auto down=[] {return true;};
        auto retryUp=[&] {return ++ups>1;};
        require(pulse.Drive(1000,{1000,1,true},true,false,[] {return false;},retryUp)==DialogueKeyResult::PressFailed&&!pulse.Held(),"SendInput down failure cannot leave key held");
        pulse.Drive(2000,{2000,2,true},true,false,down,retryUp);
        require(pulse.Drive(2060,{2000,2,true},true,true,down,retryUp)==DialogueKeyResult::ReleaseFailed&&pulse.Held(),"failed key-up retains cleanup ownership");
        require(pulse.Drive(2070,{},false,true,down,retryUp)==DialogueKeyResult::Released&&!pulse.Held(),"key-up retries continue after feature is disabled");
    }
}
