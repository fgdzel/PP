#pragma once
#include <cstddef>
#include <cstdint>
// Derived offline from method table RVA 0x285B400 and .pdata ranges.
namespace gm { namespace fish_profile {
struct Entry { unsigned token, rva, size, hash; };
inline bool Matches(const Entry& entry,const unsigned char* code,size_t length) {
    if(!code||length!=entry.size) return false;
    uint32_t hash=2166136261u;
    for(size_t i=0;i<length;++i) hash=(hash^code[i])*16777619u;
    return hash==entry.hash;
}
inline constexpr Entry AutoNode{0x6019359,0xc56de90,194,0xc277cdc5};
inline constexpr Entry AutoGetter{0x60339de,0xa1d3d30,269,0xcaf75c41};
inline constexpr Entry RealCatch{0x60339e3,0xa1d4220,1898,0xa23283cd};
inline constexpr Entry CatchReply{0x60339f7,0xa1d57c0,918,0x2e35c0b7};
inline constexpr Entry SetBoolOutput{0x0,0xed0f490,177,0xc255e89};
inline constexpr Entry DragTick{0x601e20b,0xcc86b00,5467,0xc9e5641};
inline constexpr Entry DragSuccess{0x601e1eb,0xcc85210,444,0xe879c897};
inline constexpr Entry DragActivate{0x601e1f6,0xcc89d50,557,0x19ecc6b4};
inline constexpr Entry DragAuthorityTick{0x601e20c,0xcc8db10,754,0xca4b17b0};
inline constexpr Entry DragNodeSuccess{0x6014a92,0xbe354f0,181,0x99d56861};
inline constexpr Entry SetAudioRtpc{0x6004972,0x9ae8650,363,0x6f54ad25};
inline constexpr Entry PickupRequest{0x60052c8,0xa5b7c70,479,0xa201ae23};
inline constexpr Entry PickupPreCheck{0x60273d8,0x8af2250,196,0xfbfb046e};
inline constexpr Entry FlowerInfo{0x6017a06,0xc2fee50,196,0x9271838c};
inline constexpr Entry PickSubEntity{0x6019ad7,0xc607cd0,951,0xee4b0095};
inline constexpr Entry PlayAttackRequest{0x600529f,0xa5b1640,552,0x66b335eb};
inline constexpr Entry ShakeReply{0x602fddb,0x9b4a060,253,0x2c244b6c};
inline constexpr Entry CatchByNet{0x602f135,0x9907280,2414,0x13c2bac9};
inline constexpr Entry BeachCatchable{0x602f478,0x9977400,262,0x1197f6b4};
inline constexpr Entry HoldingTool{0x602ff71,0x9b886f0,324,0x3743003d};
inline constexpr Entry ToolMake{0x602ff73,0x9b88840,304,0x5946f91f};
inline constexpr Entry RemoveCreature{0x602f469,0x9974960,843,0xfab186b3};
inline constexpr Entry SeaHunting{0x602fdc8,0x9b46ac0,806,0x3db9dc16};
inline constexpr Entry SeaHuntingReply{0x602fdca,0x9b46e00,130,0x13aea148};
inline constexpr Entry ShakeCall{0x602fdd5,0x9b49030,2546,0xeffc4a90};
inline constexpr Entry FarmingBlacklist{0x600d6a1,0xb2ff050,468,0xf18cf5fa};
inline constexpr Entry AssistStamina{0x602f0ec,0x98fcfc0,305,0xb7704aa0};
inline constexpr Entry AssistToolConfigs{0x602734b,0x8ae33a0,313,0x518032c4};
inline constexpr Entry AssistToolMake{0x602ff79,0x9b89320,545,0x88716f03};
inline constexpr Entry AssistEquip{0x602ffb2,0x9b8e470,570,0xd29d4556};
inline constexpr Entry AssistControl{0x602f335,0x9953040,397,0xb22c8874};
inline constexpr Entry AssistButtons{0x602f336,0x99531d0,398,0x6c813fee};
inline constexpr Entry FoodSlots{0x601bd0c,0xc8acac0,304,0x28ddc037};
inline constexpr Entry FoodSlotGuid{0x601bd07,0xc8ac490,325,0xadd2800b};
inline constexpr Entry FoodItem{0x602735c,0x8ae48d0,316,0xfae2746e};
inline constexpr Entry FoodEat{0x6027313,0x8adf020,316,0x94012264};
inline constexpr Entry FoodPacketEat{0x6024b81,0x877a990,433,0xfc792272};
inline constexpr Entry FoodSlotCleanup{0x6031156,0x9d55020,1180,0x84d52012};
}}
