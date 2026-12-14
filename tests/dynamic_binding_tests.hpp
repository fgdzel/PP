#pragma once
#include "../src/dynamic_binding.hpp"
inline void TestDynamicBindings() {
    using namespace gm::dynamic_binding;
    Unique<uintptr_t> unique;
    require(!unique.Get(),"missing metadata candidate fails closed");
    unique.Add(12); unique.Add(12);
    require(unique.Get()==12,"repeated identical metadata candidate is stable");
    unique.Add(13); unique.Add(12);
    require(!unique.Get()&&unique.ambiguous,"ambiguous class/method lookup cannot revert to first match");
    auto fixture=[](const char* name) {
        std::ifstream file(std::string("fishing-fixtures/")+name+".bin",std::ios::binary);
        return std::vector<unsigned char>((std::istreambuf_iterator<char>(file)),{});
    };
    auto body=fixture("RuntimeInvokeBody"); size_t offset{};
    require(MethodPointerOffset(body.data(),body.size(),offset)&&offset==24,"actual runtime invoker reveals native pointer offset distinct from invoker pointer");
    std::vector<Instruction> decoded;
    require(Decode(body.data(),body.size(),decoded),"runtime body decoded at instruction boundaries");
    auto shifted=body;
    for(auto i:decoded) if(i.size==4&&!memcmp(shifted.data()+i.offset,"\x49\x8b\x4e",3)) shifted[i.offset+3]=40;
    require(MethodPointerOffset(shifted.data(),shifted.size(),offset)&&offset==40,"native pointer offset is discovered when MethodInfo layout moves");
    for(auto i:decoded) if(i.size==4&&!memcmp(shifted.data()+i.offset,"\x49\x8b\x4e",3)) { shifted[i.offset+3]=48; break; }
    require(!MethodPointerOffset(shifted.data(),shifted.size(),offset),"conflicting native pointer loads reject unsupported ABI");
    require(!MethodPointerOffset(body.data(),160,offset),"truncated invocation flow cannot validate MethodInfo layout");
    auto node=fixture("AutoNode");
    constexpr uintptr_t nodeRva=0xc56de90,getterRva=0xa1d3d30,outputRva=0xed0f490;
    for(uintptr_t base:{uintptr_t(0x180000000),uintptr_t(0x7ffa00000000)})
        require(BoolOutputTarget(node.data(),node.size(),base+nodeRva,base+getterRva,40)==base+outputRva,
            "output helper follows actual relative call chain across image relocations");
    constexpr uintptr_t base=0x700000000000,newGetter=base+0x4500,newOutput=base+0x9800;
    auto moved=node;
    auto branch=[&](size_t at,uintptr_t target) {
        int64_t distance=static_cast<int64_t>(target)-static_cast<int64_t>(base+nodeRva+at+5);
        int32_t d=static_cast<int32_t>(distance); memcpy(moved.data()+at+1,&d,4);
    };
    branch(0x6c,newGetter); branch(0x80,newOutput); moved[0x74]=0x58;
    require(BoolOutputTarget(moved.data(),moved.size(),base+nodeRva,newGetter,0x58)==newOutput,
        "getter/output RVAs and output field can all move independently");
    require(!BoolOutputTarget(moved.data(),moved.size(),base+nodeRva,base+getterRva,0x58),"wrong getter cannot select an unrelated tailcall");
    require(!BoolOutputTarget(moved.data(),moved.size(),base+nodeRva,newGetter,40),"metadata field mismatch rejects output helper");
    auto ambiguous=node; ambiguous.insert(ambiguous.end(),node.begin(),node.end());
    for(auto change:{std::pair<size_t,uintptr_t>{node.size()+0x6c,base+getterRva},
        {node.size()+0x80,newOutput}}) {
        int32_t relative=static_cast<int32_t>(static_cast<int64_t>(change.second)-static_cast<int64_t>(base+nodeRva+change.first+5));
        memcpy(ambiguous.data()+change.first+1,&relative,4);
    }
    require(!BoolOutputTarget(ambiguous.data(),ambiguous.size(),base+nodeRva,base+getterRva,40),
        "two matching bool-output call chains with different destinations fail closed");
    moved[0x75]=0x90;
    require(!BoolOutputTarget(moved.data(),moved.size(),base+nodeRva,newGetter,0x58),"broken argument flow cannot resolve bool helper");
    require(!BoolOutputTarget(node.data(),node.size()-1,base+nodeRva,base+getterRva,40),"truncated instruction is rejected without overread");
    const unsigned char malformed[]={0x48}; std::vector<Instruction> ins;
    require(!Decode(malformed,sizeof(malformed),ins),"bounded decoder rejects incomplete REX instruction");
}
