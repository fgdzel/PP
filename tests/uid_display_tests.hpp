#pragma once
inline void TestUidDisplay() {
    using namespace gm;
    require(ValidDisplayUid("0")&&ValidDisplayUid("000123")&&ValidDisplayUid("18446744073709551615"),"UID label supports exact digits without numeric rounding or losing leading zeros");
    for(const char* bad:{"","-1","1.2","1e3","123456789012345678901","<size=5>1</size>","123\n456"})
        require(!ValidDisplayUid(bad),"UID label rejects invalid or rich-text input");
    require(DisplayUidText("000123")==u"UID: 000123","UID label preserves entered digits exactly");
    UidDisplaySettings settings{true,"000123"}; UidDisplayRecord record;
    std::u16string shown=u"UID: 987654",real=shown; unsigned writes{},restores{};
    auto write=[&](const std::u16string& value) { ++writes; shown=value; return true; };
    auto restore=[&] { ++restores; shown=real; return true; };
    require(DriveUidDisplay(record,100,settings,shown,write,restore)==UidDisplayResult::Applied&&record.restorePending&&writes==1,
        "UID override writes only when enabled and retains restoration responsibility");
    require(DriveUidDisplay(record,101,settings,shown,write,restore)==UidDisplayResult::Idle&&writes==1,
        "unchanged UID text avoids per-frame setter and string allocation");
    shown=u"UID: 777777";
    require(DriveUidDisplay(record,102,settings,shown,write,restore)==UidDisplayResult::Applied&&writes==2,
        "game UI rebuild or UID refresh re-applies the display label");
    settings.digits="000456";
    require(DriveUidDisplay(record,103,settings,shown,write,restore)==UidDisplayResult::Applied&&shown==u"UID: 000456",
        "applying a new display value updates an already enabled label");
    settings.enabled=false; real=u"UID: 555555";
    require(DriveUidDisplay(record,104,settings,shown,write,restore)==UidDisplayResult::Restored&&shown==real&&!record.restorePending,
        "disable refreshes the current account UID instead of restoring a stale snapshot");
    require(DriveUidDisplay(record,105,settings,shown,write,restore)==UidDisplayResult::Idle&&restores==1,
        "disabled UID feature does not continuously refresh the UI");
    settings.enabled=true;
    auto failedWrite=[&](const std::u16string& value) { shown=value; return false; };
    require(DriveUidDisplay(record,200,settings,shown,failedWrite,restore)==UidDisplayResult::Failed&&record.restorePending,
        "partially failed text setter still schedules restoration");
    settings.enabled=false;
    require(DriveUidDisplay(record,201,settings,shown,write,restore)==UidDisplayResult::Idle,
        "failed UID operation respects retry cooldown");
    require(DriveUidDisplay(record,1200,settings,shown,write,[]{return false;})==UidDisplayResult::Failed&&record.restorePending,
        "failed original refresh retains pending restore");
    require(DriveUidDisplay(record,2200,settings,shown,write,restore)==UidDisplayResult::Restored&&!record.restorePending,
        "original UID refresh retries after temporary failure");
    SharedUidDisplay shared;
    require(!shared.Settings().enabled&&!shared.Request(true,"<b>123"),"UID override defaults off and rejects invalid requests");
    require(shared.Request(true,"0007")&&shared.Settings().digits=="0007","UID settings preserve valid pending edits");
    auto status=shared.Status(); status.available=true; shared.Report(status);
    require(shared.Settings().enabled&&shared.Request(false,"")&&!shared.Settings().enabled,
        "status publication cannot overwrite settings and invalid edited input cannot block disabling");
}
