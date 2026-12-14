#pragma once
#include "../src/metadata_lookup.hpp"
namespace lookup_test {
struct Method { const char* name; const char* result; bool stat; std::vector<const char*> args; };
struct Property { const char* name; Method* getter; };
struct Class { const char* name; const char* ns; std::vector<Method*> methods; std::vector<Property*> properties; };
struct Api {
    std::vector<Class*> classes;
    size_t classCount(void*) { return classes.size(); }
    void* classAt(void*,size_t i) { return classes.at(i); }
    const char* className(void* c) { return static_cast<Class*>(c)->name; }
    const char* classNamespace(void* c) { return static_cast<Class*>(c)->ns; }
    void* methods(void* c,void** it) {
        auto& all=static_cast<Class*>(c)->methods; auto i=reinterpret_cast<uintptr_t>(*it);
        if(i>=all.size()) return nullptr;
        *it=reinterpret_cast<void*>(i+1); return all[i];
    }
    const char* methodName(void* m) { return static_cast<Method*>(m)->name; }
    bool generic(void*) { return false; }
    size_t paramCount(void* m) { return static_cast<Method*>(m)->args.size(); }
    uint32_t methodFlags(void* m,uint32_t*) { return static_cast<Method*>(m)->stat?0x10:0; }
    void* returnType(void* m) { return const_cast<char*>(static_cast<Method*>(m)->result); }
    void* param(void* m,unsigned i) { return const_cast<char*>(static_cast<Method*>(m)->args.at(i)); }
    const char* typeName(void* t) { return static_cast<const char*>(t); }
    void* properties(void* c,void** it) {
        auto& all=static_cast<Class*>(c)->properties; auto i=reinterpret_cast<uintptr_t>(*it);
        if(i>=all.size()) return nullptr;
        *it=reinterpret_cast<void*>(i+1); return all[i];
    }
    const char* propertyName(void* p) { return static_cast<Property*>(p)->name; }
    void* getter(void* p) { return static_cast<Property*>(p)->getter; }
};
}
void TestMetadataLookup() {
    using namespace lookup_test;
    Method time{"GetCurrentTime","System.Single",false,{}},mp{"IsInMultiplayerMode","System.Boolean",true,{}};
    Class timer{"Player","",{&time},{}},player{"Player","",{&mp},{}};
    Api api{{&timer,&player}};
    require(gm::metadata::Class(api,&api,"","Player")==nullptr,"duplicate Player classes fail without a C++ exception");
    require(gm::metadata::Class(api,&api,"","Player","IsInMultiplayerMode")==&player,
        "auto-drop selects gameplay Player instead of identically named timer");
    std::reverse(api.classes.begin(),api.classes.end());
    require(gm::metadata::Class(api,&api,"","Player","IsInMultiplayerMode")==&player,
        "anchored Player resolution is independent of metadata order");
    require(gm::metadata::Class(api,&api,"","Player","Missing")==nullptr,
        "missing optional class anchor disables feature without throwing");
    require(gm::metadata::Method(api,&player,"IsInMultiplayerMode",true,"System.Boolean",{})==&mp&&
        !gm::metadata::Method(api,&player,"IsInMultiplayerMode",false,"System.Boolean",{})&&
        !gm::metadata::Method(api,&player,"IsInMultiplayerMode",true,"System.UInt32",{}),
        "optional method lookup validates return type and static flag without throwing");
    Method count{"get_Count","System.Int32",false,{}}; Property cp{"Count",&count};
    Class list{"ProtoList`1","HYGProtoTool",{}, {&cp}};
    require(gm::metadata::Property(api,&list,"Count","System.Int32")==&count&&
        !gm::metadata::Property(api,&list,"Count","System.UInt32")&&
        !gm::metadata::Property(api,&list,"Item","Proto.Item",{"System.Int32"}),
        "temporary bag property mismatch returns unavailable rather than throwing");
}
