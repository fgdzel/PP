#pragma once
void TestAutomationHotkey() {
    using namespace gm;
    ToggleHotkey key;
    require(!key.Up(VK_F6,true,VK_F6),"orphan hotkey release cannot toggle automation");
    require(key.Down(VK_F6,false,true,VK_F6),"automation hotkey arms on a fresh press");
    for(int i=0;i<30;++i) key.Down(VK_F6,true,true,VK_F6);
    require(key.Up(VK_F6,true,VK_F6)&&!key.Up(VK_F6,true,VK_F6),"held hotkey toggles exactly once on release");
    require(!key.Down(VK_F6,false,false,VK_F6)&&!key.Up(VK_F6,true,VK_F6),"capture or text input cannot arm automation");
    key.Down(VK_F6,false,true,VK_F6); key.Reset();
    require(!key.Up(VK_F6,true,VK_F6),"focus loss cancels an armed automation hotkey");
    key.Down(VK_F6,false,true,VK_F6);
    require(!key.Up(VK_F6,false,VK_F6),"a modifier or text input arriving before release cancels the toggle");
    require(!key.Down(VK_F6,true,true,VK_F6)&&!key.Up(VK_F6,true,VK_F6),"held key cannot rearm after returning from another window");
    key.Down(VK_F6,false,true,VK_F6);
    require(!key.Up(VK_F6,true,VK_F7),"rebinding during a held press cannot fire the old shortcut");
    require(!key.Down(VK_F6,false,true,0)&&!key.Up(VK_F6,true,0),"cleared binding disables the shortcut");
    require(BindableAutomationKey(VK_F6,VK_INSERT)&&BindableAutomationKey('G',VK_INSERT),"function and ordinary keys can be bound");
    require(!BindableAutomationKey(VK_INSERT,VK_INSERT)&&!BindableAutomationKey(VK_ESCAPE,VK_INSERT),"menu shortcut and capture cancel key cannot bind automation");
    require(!BindableAutomationKey(VK_CONTROL,VK_INSERT)&&!BindableAutomationKey(VK_LWIN,VK_INSERT)&&
        !BindableAutomationKey(VK_PROCESSKEY,VK_INSERT)&&!BindableAutomationKey(0,VK_INSERT),"modifiers and IME pseudo keys cannot become automation shortcuts");
    require(BindableFeatureKey(VK_F7,VK_INSERT,VK_F6)&&!BindableFeatureKey(VK_F6,VK_INSERT,VK_F6)&&
        !BindableFeatureKey(VK_INSERT,VK_INSERT,VK_F6),"auto-drop binding rejects both menu and automation conflicts");
    ToggleHotkey automation,drop;
    automation.Down(VK_F7,false,true,VK_F6); drop.Down(VK_F7,false,true,VK_F7);
    for(int i=0;i<20;++i) drop.Down(VK_F7,true,true,VK_F7);
    require(!automation.Up(VK_F7,true,VK_F6)&&drop.Up(VK_F7,true,VK_F7)&&!drop.Up(VK_F7,true,VK_F7),
        "auto-drop key toggles once without toggling automation");
}
