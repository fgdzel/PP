#pragma once
#include "../src/display_text.hpp"
#include "../src/menu_ui.hpp"
#include <cwchar>
inline void TestDisplayText() {
    auto encode=[](const wchar_t* value){return gm::DisplayUtf8(value,int(wcslen(value)));};
    require(encode(L"日本語 プレイヤー 髙橋﨑")==u8"日本語 プレイヤー 髙橋﨑","Japanese dynamic names retain UTF-8 characters");
    require(encode(L"한국어 플레이어 요리")==u8"한국어 플레이어 요리","Korean dynamic names retain UTF-8 characters");
    require(encode(L"Tiếng Việt Nguyễn Đặng Phở")==u8"Tiếng Việt Nguyễn Đặng Phở","Vietnamese extended Latin retains UTF-8 accents");
    require(encode(L"Tie\u0302\u0301ng Vie\u0323\u0302t")==u8"Tiếng Việt","decomposed Vietnamese accents normalize to composed display text");
    require(encode(L"한글")==u8"한글","decomposed Hangul normalizes into syllables");
    require(gm::DisplayUtf8(nullptr,4).empty()&&gm::DisplayUtf8(L"",0).empty(),"empty dynamic names remain empty");
    auto* context=ImGui::CreateContext();
    auto& io=ImGui::GetIO(); io.IniFilename=nullptr; io.LogFilename=nullptr;
    require(gm::ui::LoadFonts(),"system multilingual font chain loads");
    require(io.Fonts->Build(),"merged multilingual font atlas builds");
    ImFont* font=io.Fonts->Fonts[0];
    bool covered=true;
    for(wchar_t value:std::wstring(L"中文繁體 日本語 プレイヤー 髙橋﨑 한국어 플레이어 요리 Tiếng Việt Nguyễn Đặng Phở → ← ★ ℃"))
        covered &= font->FindGlyphNoFallback(ImWchar(value))!=nullptr;
    require(covered,"Japanese Korean Vietnamese and Chinese samples use actual glyphs, not question-mark fallbacks");
    bool hangul=true,vietnamese=true;
    for(unsigned cp=0xAC00;cp<=0xD7A3;++cp) hangul &= font->FindGlyphNoFallback(ImWchar(cp))!=nullptr;
    for(unsigned cp=0x1EA0;cp<=0x1EF9;++cp) vietnamese &= font->FindGlyphNoFallback(ImWchar(cp))!=nullptr;
    require(hangul,"all modern Hangul syllables have glyphs");
    require(vietnamese,"all Vietnamese precomposed vowel accents have glyphs");
    require(io.Fonts->TexWidth<=16384&&io.Fonts->TexHeight<=16384,"multilingual atlas fits Direct3D texture limits");
    std::cout<<"Font atlas: "<<io.Fonts->TexWidth<<" x "<<io.Fonts->TexHeight<<'\n';
    ImGui::DestroyContext(context);
}
