#pragma once
#include "../src/fixed_rva.hpp"
#include "native_profile.hpp"
void TestFixedRvas(unsigned char* image,const table_api::Resolver& decoded) {
    using namespace gm;
    require(fixed_rva::BuildMatches(0x158a3000,0x6af5ed26),"fixed RVA profile accepts the verified PE build");
    require(!fixed_rva::BuildMatches(0x158a3000,0xdeadbeef)&&!fixed_rva::BuildMatches(0x158a4000,0x6af5ed26),
        "fixed RVA profile rejects changed version headers");
    fixed_rva::Resolver fixed;
    require(!fixed.find("il2cpp_runtime_invoke")&&!fixed.method(0x6019359)&&!fixed.boolOutput(),"fixed addresses unavailable until profile validation");
    fixed.base=reinterpret_cast<uintptr_t>(image); fixed.ready=true;
    bool identical=true;
    for(const auto& binding:table_api::bindings) if(fixed.find(binding.name)!=decoded.find(binding.name)) identical=false;
    require(identical,"all fixed API RVAs match the original verified writer fixture");
    const fish_profile::Entry historical[]={fish_profile::AutoNode,fish_profile::AutoGetter,fish_profile::RealCatch,fish_profile::CatchReply,
        fish_profile::DragTick,fish_profile::DragSuccess,fish_profile::DragActivate,fish_profile::DragAuthorityTick,fish_profile::DragNodeSuccess,
        fish_profile::SetAudioRtpc,fish_profile::PickupRequest,fish_profile::PickupPreCheck,fish_profile::FlowerInfo,fish_profile::PickSubEntity,
        fish_profile::PlayAttackRequest,fish_profile::ShakeReply,fish_profile::CatchByNet,fish_profile::BeachCatchable,fish_profile::HoldingTool,
        fish_profile::ToolMake,fish_profile::RemoveCreature,fish_profile::SeaHunting,fish_profile::SeaHuntingReply,fish_profile::ShakeCall,
        fish_profile::FarmingBlacklist,fish_profile::AssistStamina,fish_profile::AssistToolMake,fish_profile::AssistEquip,fish_profile::AssistControl,
        fish_profile::AssistButtons,fish_profile::FoodSlots,fish_profile::FoodSlotGuid,fish_profile::FoodItem,fish_profile::FoodEat,
        fish_profile::FoodPacketEat,fish_profile::FoodSlotCleanup};
    identical=true; for(const auto& entry:historical)
        if(reinterpret_cast<uintptr_t>(fixed.method(entry.token))-fixed.base!=entry.rva) identical=false;
    require(identical,"fixed native methods preserve historical gameplay and callback entry points");
    require(reinterpret_cast<uintptr_t>(fixed.boolOutput())-fixed.base==fish_profile::SetBoolOutput.rva,
        "fixed fishing output preserves the verified helper without decoding node code");
    require(!fixed.find("missing_api")&&!fixed.method(0)&&!fixed.method(0x06000000)&&!fixed.method(0x0603721b),
        "unknown APIs and out-of-profile method tokens have no fallback");
    bool bounded=true,hasAbsent=false;
    for(auto rva:fixed_rva::profile::Methods) { if(rva>=fixed_rva::profile::ImageSize) bounded=false; if(!rva) hasAbsent=true; }
    require(bounded&&hasAbsent,"offline method table is bounded and retains unavailable entries as zero");
    require(!fixed.initialize(image,fixed_rva::profile::ImageSize,0xdeadbeef)&&!fixed.ready&&!fixed.find("il2cpp_runtime_invoke"),
        "failed profile initialization clears previously usable fixed addresses");
    require(!fixed_rva::FileMatches(GetModuleHandleW(nullptr)),"SHA-256 check rejects a different executable without loading game code");
}
