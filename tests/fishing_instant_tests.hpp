#pragma once
#include "native_profile.hpp"
#include "MinHook.h"
namespace instant_test {
struct Node { void* port; bool output; unsigned originalCalls, outputCalls; };
struct Entity { uint64_t guid; uint32_t serial, padding; };
struct Reply { int retcode; };
struct Closure { unsigned calls; int received; };
struct Drag { unsigned activations{}, ticks{}, successes{}; };
using NodeFn=void(*)(void*);
using CatchFn=void(*)(const Entity*,const Entity*);
using ReplyFn=void(*)(void*,void*);
using DragFn=bool(*)(void*);
NodeFn originalNode{}; CatchFn originalCatch{}; ReplyFn originalReply{};
NodeFn originalActivate{}; DragFn originalDrag{};
gm::InstantDragClaims dragClaims;
bool enabled{}; unsigned catchCalls{}; uint64_t fisherGuid{}, fishGuid{};
__declspec(noinline) void GameNode(void* object) {
    auto& n=*static_cast<Node*>(object); ++n.originalCalls; n.output=false;
}
__declspec(noinline) void SetBool(void* object,void* port,bool value) {
    auto& n=*static_cast<Node*>(object);
    if(port!=n.port) throw std::runtime_error("incorrect boolean port argument");
    n.output=value; ++n.outputCalls;
}
__declspec(noinline) void GameCatch(const Entity* fisher,const Entity* fish) {
    ++catchCalls; fisherGuid=fisher->guid; fishGuid=fish->guid;
}
__declspec(noinline) void GameReply(void* object,void* response) {
    auto& c=*static_cast<Closure*>(object); ++c.calls; c.received=static_cast<Reply*>(response)->retcode;
}
void NodeHook(void* object) {
    gm::EvaluateInstantFishingNode(enabled,[&]{originalNode(object);},[&](bool value){
        SetBool(object,static_cast<Node*>(object)->port,value);
    });
}
void CatchHook(const Entity* fisher,const Entity* fish) { originalCatch(fisher,fish); }
void ReplyHook(void* object,void* response) { originalReply(object,response); }
__declspec(noinline) void GameActivate(void* object) { ++static_cast<Drag*>(object)->activations; }
__declspec(noinline) bool GameDrag(void* object) { ++static_cast<Drag*>(object)->ticks; return true; }
void ActivateHook(void* object) { dragClaims.Activate(reinterpret_cast<uintptr_t>(object)); originalActivate(object); }
bool DragHook(void* object) {
    return gm::EvaluateInstantFishingDrag(enabled,dragClaims,{reinterpret_cast<uintptr_t>(object),10,20,1,2},
        [&] {return originalDrag(object);},[&] {++static_cast<Drag*>(object)->successes; return false;});
}
void NativeSmoke() {
    require(MH_Initialize()==MH_OK,"instant native smoke initializes MinHook in test process only");
    struct Cleanup { ~Cleanup(){MH_DisableHook(MH_ALL_HOOKS); MH_Uninitialize();} } cleanup;
    require(MH_CreateHook(reinterpret_cast<void*>(GameNode),reinterpret_cast<void*>(NodeHook),reinterpret_cast<void**>(&originalNode))==MH_OK&&
        MH_CreateHook(reinterpret_cast<void*>(GameCatch),reinterpret_cast<void*>(CatchHook),reinterpret_cast<void**>(&originalCatch))==MH_OK&&
        MH_CreateHook(reinterpret_cast<void*>(GameReply),reinterpret_cast<void*>(ReplyHook),reinterpret_cast<void**>(&originalReply))==MH_OK&&
        MH_CreateHook(reinterpret_cast<void*>(GameActivate),reinterpret_cast<void*>(ActivateHook),reinterpret_cast<void**>(&originalActivate))==MH_OK&&
        MH_CreateHook(reinterpret_cast<void*>(GameDrag),reinterpret_cast<void*>(DragHook),reinterpret_cast<void**>(&originalDrag))==MH_OK&&
        MH_EnableHook(MH_ALL_HOOKS)==MH_OK,"instant native smoke installs five x64 detours");
    NodeFn volatile runNode=GameNode; CatchFn volatile runCatch=GameCatch; ReplyFn volatile runReply=GameReply;
    Node n{&enabled,false,0,0};
    enabled=false; runNode(&n);
    require(n.originalCalls==1&&!n.output&&!n.outputCalls,"disabled native detour preserves original node result");
    enabled=true; runNode(&n);
    require(n.originalCalls==2&&n.output&&n.outputCalls==1,"enabled native detour calls original once then writes bool through matching port");
    Entity player{0x1122334455667788,7,0}, fish{0x8877665544332211,9,0};
    runCatch(&player,&fish);
    require(catchCalls==1&&fisherGuid==player.guid&&fishGuid==fish.guid,"catch trampoline preserves two indirect Entity arguments without duplicate calls");
    Closure closure{}; Reply response{17}; runReply(&closure,&response);
    require(closure.calls==1&&closure.received==17&&response.retcode==17,"reply trampoline preserves rejection code and original callback");
    response.retcode=0; runReply(&closure,&response);
    require(closure.calls==2&&closure.received==0,"reply trampoline preserves success callback");
    NodeFn volatile activate=GameActivate; DragFn volatile tick=GameDrag; Drag drag{};
    enabled=false; activate(&drag);
    require(tick(&drag)&&drag.activations==1&&drag.ticks==1&&!drag.successes,"disabled drag detours preserve activation and bool tick ABI");
    enabled=true;
    require(!tick(&drag)&&drag.ticks==1&&drag.successes==1,"enabled drag detour invokes success instead of minigame tick");
    require(!tick(&drag)&&drag.successes==1,"duplicate native drag tick does not broadcast success twice");
    activate(&drag);
    require(!tick(&drag)&&drag.activations==2&&drag.successes==2,"reactivated native drag task can complete its next cycle");
}
}
inline void TestInstantFishing() {
    for(auto stage:{gm::FishStage::Unknown,gm::FishStage::Idle,gm::FishStage::Throw,gm::FishStage::Wait,
        gm::FishStage::Touch,gm::FishStage::Success,gm::FishStage::Lose,gm::FishStage::GetEmpty,gm::FishStage::Perform})
        require(!gm::InstantFishingBiteStage(stage),"instant node refuses non-bite states even when assistance remains enabled");
    require(gm::InstantFishingBiteStage(gm::FishStage::Eat)&&gm::InstantFishingBiteStage(gm::FishStage::Struggle),
        "normal bite and repeated reeling remain eligible");
    {
        bool stillFishing=true; unsigned calls{},writes{};
        gm::EvaluateInstantFishingNode(true,[&]{++calls; stillFishing=false;},[&](bool){++writes;},[&]{return stillFishing;});
        require(calls==1&&!writes,"node switching interaction during original evaluation never gets an instant-success override");
        stillFishing=true;
        gm::EvaluateInstantFishingNode(true,[&]{++calls;},[&](bool){++writes;},[&]{return stillFishing;});
        require(calls==2&&writes==1,"unchanged active bite overrides only after original and revalidation");
    }
    require(!gm::autoReelEnabled&&gm::fishingInstantMode&&!gm::fishingInstantReady,"fishing assistance starts disabled with instant mode selected but unverified");
    unsigned eligible{};
    for(unsigned bits=0;bits<128;++bits) {
        bool result=gm::InstantFishingEligible(bits&1,bits&2,bits&4,bits&8,bits&16,bits&32,10,7,10,7,bits&64);
        if(result) { ++eligible; require(bits==111,"instant eligibility requires all gates and a closed menu"); }
    }
    require(eligible==1&&!gm::InstantFishingEligible(true,true,true,true,false,true,10,7,11,7,true)&&
        !gm::InstantFishingEligible(true,true,true,true,false,true,10,7,10,8,true)&&
        !gm::InstantFishingEligible(true,true,true,true,false,true,0,7,0,7,true),"instant mode excludes other players, reused entity identities and missing player");
    int originals{}, setters{}; bool output=false;
    auto original=[&]{++originals; output=false;}; auto set=[&](bool v){++setters; output=v;};
    gm::EvaluateInstantFishingNode(false,original,set);
    gm::EvaluateInstantFishingNode(true,original,set);
    require(originals==2&&setters==1&&output,"node output override follows original evaluation only when eligible");
    bool caught=false;
    volatile bool failOriginal=true;
    try { gm::EvaluateInstantFishingNode(true,[&]{if(failOriginal) throw std::runtime_error("original exception");},set); }
    catch(const std::runtime_error&){caught=true;}
    require(caught&&setters==1,"original node failure propagates without falsely setting success output");
    unsigned dragEligible{};
    for(unsigned bits=0;bits<64;++bits) {
        if(gm::InstantDragEligible(bits&1,bits&2,bits&4,bits&8,bits&16,bits&32)) {
            ++dragEligible; require(bits==61,"drag success requires local active initialized bite and valid fish, excluding remote task");
        }
    }
    require(dragEligible==1,"drag eligibility rejects every incomplete prerequisite combination");
    gm::InstantDragClaims claims; gm::InstantDragKey key{100,20,30,4,5};
    unsigned oldTicks{},successes{};
    auto oldTick=[&] {++oldTicks; return true;};
    auto success=[&] {++successes; return false;};
    require(gm::EvaluateInstantFishingDrag(false,claims,key,oldTick,success)&&oldTicks==1&&!successes,"ineligible drag preserves original result and creates no claim");
    bool nested=true;
    require(!gm::EvaluateInstantFishingDrag(true,claims,key,oldTick,[&] {
        ++successes; nested=gm::EvaluateInstantFishingDrag(true,claims,key,oldTick,success); return false;
    })&&!nested&&successes==1&&oldTicks==1,"drag claim is recorded before synchronous graph reentrancy");
    require(!gm::EvaluateInstantFishingDrag(true,claims,key,oldTick,success)&&successes==1,"repeated drag ticks suppress duplicate success events");
    claims.Activate(key.task);
    require(!gm::EvaluateInstantFishingDrag(true,claims,key,oldTick,success)&&successes==2,"task reactivation clears only its previous completion claim");
    ++key.fishSerial;
    require(!gm::EvaluateInstantFishingDrag(true,claims,key,oldTick,success)&&successes==3,"recycled fish GUID with new serial is a distinct target");
    ++key.task; bool failed=false;
    try { gm::EvaluateInstantFishingDrag(true,claims,key,oldTick,[]()->bool { throw std::runtime_error("partial broadcast"); }); }
    catch(const std::runtime_error&) { failed=true; }
    require(failed&&!gm::EvaluateInstantFishingDrag(true,claims,key,oldTick,success)&&successes==3&&oldTicks==1,
        "partial success exception does not replay the event or execute the original tick");
    gm::InstantReelCleanup audio;
    require(!audio.Pending(100)&&!audio.Step(100,10,2,30,gm::FishStage::Idle),"ordinary fishing never arms instant audio cleanup");
    audio.Arm(10,2,30,100);
    require(!audio.Step(101,10,2,30,gm::FishStage::Struggle)&&audio.Pending(101),"pending audio cleanup waits through the same drag without repeatedly writing audio");
    require(audio.Step(102,10,2,30,gm::FishStage::Success)&&!audio.Step(103,10,2,30,gm::FishStage::Idle),"terminal state consumes audio cleanup exactly once before its callback");
    for(auto stage:{gm::FishStage::Throw,gm::FishStage::Wait,gm::FishStage::Touch}) {
        audio.Arm(10,2,30,100);
        require(!audio.Step(101,10,2,30,stage)&&!audio.Pending(101),"next cast cancels stale audio cleanup");
    }
    for(auto stage:{gm::FishStage::Idle,gm::FishStage::Perform,gm::FishStage::Lose,gm::FishStage::GetEmpty}) {
        audio.Arm(10,2,30,100);
        require(audio.Step(101,10,2,30,stage)&&!audio.Pending(101),"terminal fishing stages clean up even after assistance or focus is disabled");
    }
    audio.Arm(10,2,30,100);
    require(!audio.Step(101,11,2,30,gm::FishStage::Success)&&!audio.Pending(101),"changed player cancels audio cleanup");
    audio.Arm(10,2,30,100);
    require(!audio.Step(101,10,3,30,gm::FishStage::Success)&&!audio.Pending(101),"reused player GUID cancels audio cleanup");
    audio.Arm(10,2,30,100);
    require(!audio.Step(101,10,2,31,gm::FishStage::Success)&&!audio.Pending(101),"changed rod cancels audio cleanup");
    audio.Arm(10,2,30,100);
    require(audio.Step(101,10,2,0,gm::FishStage::Unknown),"same local player releasing the rod completes cleanup");
    audio.Arm(10,2,30,100);
    require(!audio.Step(8101,10,2,30,gm::FishStage::Success)&&!audio.Pending(8101),"expired cleanup cannot affect later fishing");
    audio.Arm(10,2,30,100);
    require(!audio.Pending(99),"clock rollback cancels audio cleanup");
    using namespace gm::fish_profile;
    auto fixture=[](const char* name,const Entry& entry) {
        std::ifstream f(std::string("fishing-fixtures/")+name+".bin",std::ios::binary);
        std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(f)),{});
        require(Matches(entry,bytes.data(),bytes.size()),name);
        auto modified=bytes; modified[modified.size()/2]^=1;
        require(!Matches(entry,modified.data(),modified.size())&&!Matches(entry,bytes.data(),bytes.size()-1),"modified or truncated native function rejected");
        return bytes;
    };
    auto node=fixture("AutoNode",AutoNode);
    fixture("AutoGetter",AutoGetter); auto get=fixture("RealCatch",RealCatch);
    fixture("CatchReply",CatchReply); fixture("SetBoolOutput",SetBoolOutput);
    auto dragTick=fixture("DragTick",DragTick),dragSuccess=fixture("DragSuccess",DragSuccess);
    fixture("DragActivate",DragActivate);
    auto authority=fixture("DragAuthorityTick",DragAuthorityTick),dragNode=fixture("DragNodeSuccess",DragNodeSuccess);
    auto rtpc=fixture("SetAudioRtpc",SetAudioRtpc);
    auto pickup=fixture("PickupRequest",PickupRequest);
    fixture("PickupPreCheck",PickupPreCheck);
    auto flowerInfo=fixture("FlowerInfo",FlowerInfo),flowerTask=fixture("PickSubEntity",PickSubEntity);
    auto playRequest=fixture("PlayAttackRequest",PlayAttackRequest);
    auto shakeReply=fixture("ShakeReply",ShakeReply);
    auto netCapture=fixture("CatchByNet",CatchByNet),removeCreature=fixture("RemoveCreature",RemoveCreature);
    auto sea=fixture("SeaHunting",SeaHunting),seaReply=fixture("SeaHuntingReply",SeaHuntingReply);
    auto shakeCall=fixture("ShakeCall",ShakeCall),farmingBlacklist=fixture("FarmingBlacklist",FarmingBlacklist);
    fixture("BeachCatchable",BeachCatchable); fixture("HoldingTool",HoldingTool); fixture("ToolMake",ToolMake);
      fixture("AssistStamina",AssistStamina); fixture("AssistToolConfigs",AssistToolConfigs);
      fixture("AssistToolMake",AssistToolMake); fixture("AssistEquip",AssistEquip);
      fixture("AssistControl",AssistControl); fixture("AssistButtons",AssistButtons);
    fixture("FoodSlots",FoodSlots); fixture("FoodSlotGuid",FoodSlotGuid); fixture("FoodItem",FoodItem);
    auto foodEat=fixture("FoodEat",FoodEat),packetEat=fixture("FoodPacketEat",FoodPacketEat),foodCleanup=fixture("FoodSlotCleanup",FoodSlotCleanup);
    const unsigned char shakeReplyCode[]={0x8b,0x42,0x28,0x85,0xc0,0x74,0x72,0x3d,0xa9,0,0,0,0x74,0x6b};
    require(!memcmp(shakeReply.data()+0x9B4A07C-ShakeReply.rva,shakeReplyCode,sizeof(shakeReplyCode)),
        "native shake callback reads retcode at +28 and uses one failure tip except for codes 0 and 169");
    auto branch=[](const std::vector<unsigned char>& bytes,unsigned start,unsigned instruction,unsigned char opcode,unsigned target) {
        size_t offset=instruction-start; if(offset+5>bytes.size()||bytes[offset]!=opcode) return false;
        int32_t displacement{}; memcpy(&displacement,bytes.data()+offset+1,4);
        return int64_t(instruction)+5+displacement==target;
    };
    require(branch(foodEat,FoodEat.rva,0x8ADF0E7,0xE9,FoodPacketEat.rva)&&
        branch(packetEat,FoodPacketEat.rva,0x877AAA5,0xE9,0x9A1FA60),
        "normal EatFood wrapper reaches PacketModule then PlayerEatOneFood, retaining ability flow");
    require(branch(foodCleanup,FoodSlotCleanup.rva,0x9D551C6,0xE8,0x87695F0),
        "quickbar cleanup resolves inventory GUID via GetItemByGUID, not MakeGUID");
    const unsigned char foodIdentity[]={0x48,0x8b,0x8e,0x50,0x01,0,0,0x8b,0x96,0xe0,0,0,0};
    require(!memcmp(packetEat.data()+0x877AA92-FoodPacketEat.rva,foodIdentity,sizeof(foodIdentity)),
        "native food action forwards item's separate MakeGUID and config ID");
    require(branch(node,AutoNode.rva,0xC56DEFC,0xE8,AutoGetter.rva)&&
        branch(node,AutoNode.rva,0xC56DF10,0xE9,SetBoolOutput.rva),"real AutoGetFish node calls boolean getter then tailcalls boolean output setter");
    require(branch(netCapture,CatchByNet.rva,0x9907568,0xE8,ToolMake.rva)&&
        branch(netCapture,CatchByNet.rva,0x9907604,0xE8,PlayAttackRequest.rva)&&
        branch(netCapture,CatchByNet.rva,0x99074CB,0xE8,0xA5CB010),"insect native helper preserves tool GUID and both game request branches");
    require(branch(removeCreature,RemoveCreature.rva,0x9974B51,0xE8,PlayAttackRequest.rva)&&
        branch(removeCreature,RemoveCreature.rva,0x9974B83,0xE8,0xAAC6280),"generic creature helper sends request then destroys locally and must not be used as capture confirmation");
    require(branch(get,RealCatch.rva,0xA1D472B,0xE8,0xA5B1640),"real catch implementation calls PlayAttackReq settlement path");
    require(branch(sea,SeaHunting.rva,0x9B46CBF,0xE8,PlayAttackRequest.rva),"dedicated pliers utility reaches normal PlayAttackReq");
    require(branch(shakeCall,ShakeCall.rva,0x9B496F8,0xE8,0xA5C7F10),"shake pipeline retains the full game request with direction/drop placement payload");
    require(branch(farmingBlacklist,FarmingBlacklist.rva,0xB2FF118,0xE8,0xB5887F0)&&
        branch(farmingBlacklist,FarmingBlacklist.rva,0xB2FF14E,0xE8,0xB5887F0)&&
        branch(farmingBlacklist,FarmingBlacklist.rva,0xB2FF188,0xE9,0xB5887F0),
        "private farming blacklist is three configuration tag checks, not a server pickup result");
    const unsigned char catchArgs[]={0xc6,0x44,0x24,0x30,0,0xc7,0x44,0x24,0x28,0,0,0,0,
        0xc7,0x44,0x24,0x20,1,0,0,0};
    require(!memcmp(sea.data()+0x9B46C9E-SeaHunting.rva,catchArgs,sizeof(catchArgs))&&
        !memcmp(get.data()+0xA1D470A-RealCatch.rva,catchArgs,sizeof(catchArgs)),
        "actual pliers and fish success requests use false, index zero and operation one instead of generic collect fourteen");
    const unsigned char seaCode[]={0x83,0x7a,0x28,0,0x75,0x3f,0x48,0x8b,0x71,0x10};
    require(!memcmp(seaReply.data()+0x9B46E0A-SeaHuntingReply.rva,seaCode,sizeof(seaCode)),
        "pliers callback reads retcode at +28 and captures target GUID at +10 only on server success");
    require(branch(authority,DragAuthorityTick.rva,0xCC8DC53,0xE8,DragTick.rva)&&
        branch(dragTick,DragTick.rva,0xCC87001,0xE8,DragSuccess.rva),"real authority drag tick reaches the normal task success helper");
    require(branch(dragSuccess,DragSuccess.rva,0xCC85309,0xE8,0xB600280)&&
        branch(dragNode,DragNodeSuccess.rva,0xBE3555D,0xE8,0x9F44F50),"real drag success broadcasts task event and node emits graph execution output");
    require(branch(rtpc,SetAudioRtpc.rva,0x9AE8731,0xE8,0xC9A6450)&&
        branch(dragTick,DragTick.rva,0xCC876D0,0xE8,0xC9A6450),"audio cleanup wrapper and game's drag input branch use the same audio manager SetRTPC");
    const unsigned char idleInput[]={0x80,0xbe,0x86,0x01,0,0,0,0x75,0x04,0x45,0x0f,0x57,0xc0};
    const unsigned char rtpcArgs[]={0xba,0x13,0x7d,0x50,0x40,0x41,0x0f,0x28,0xd0,0x45,0x31,0xc9};
    require(!memcmp(dragTick.data()+0xCC876AE-DragTick.rva,idleInput,sizeof(idleInput))&&
        !memcmp(dragTick.data()+0xCC876C4-DragTick.rva,rtpcArgs,sizeof(rtpcArgs)),
        "native idle input selects zero for RTPC 40507D13 and playing ID zero");
    const unsigned char pickupFields[]={0x4c,0x89,0x70,0x20,0x4c,0x89,0x78,0x30,0x88,0x58,0x28};
    require(!memcmp(pickup.data()+0xA5B7D57-PickupRequest.rva,pickupFields,sizeof(pickupFields)),
        "full pickup entry writes fromGuid, target entityGuid and isFromNpc into distinct verified protocol fields");
    require(branch(pickup,PickupRequest.rva,0xA5B7D21,0xe8,PickupPreCheck.rva)&&
        branch(pickup,PickupRequest.rva,0xA5B7DE7,0xe9,0x8AF1A00),
        "pickup entry preserves network precheck and supports its original null-callback Send path");
    require(branch(flowerInfo,FlowerInfo.rva,0xC2FEEBF,0xe8,0x9A04FE0),"flower state is queried from actual entity data by GUID");
    require(branch(flowerTask,PickSubEntity.rva,0xC607F91,0xe8,PlayAttackRequest.rva)&&
        branch(playRequest,PlayAttackRequest.rva,0xA5B1773,0xe8,0xA5B1870)&&
        branch(playRequest,PlayAttackRequest.rva,0xA5B1805,0xe9,0x8AF1A00),
        "pick-sub-entity task uses original attack packing and supported null-callback Send");
    const unsigned char flowerNativeArgs[]={0xc6,0x44,0x24,0x30,0x01,0xc7,0x44,0x24,0x28,0,0,0,0,
        0xc7,0x44,0x24,0x20,0x0c,0,0,0,0x48,0x89,0xf9,0x4c,0x89,0xf2,0x45,0x31,0xc0,0x49,0x89,0xd9};
    require(!memcmp(flowerTask.data()+0xC607F70-PickSubEntity.rva,flowerNativeArgs,sizeof(flowerNativeArgs)),
        "real sub-entity task passes true, index zero, operation 12, picker GUID, tool zero and target GUID");
    instant_test::NativeSmoke();
}
