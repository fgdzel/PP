#pragma once
#include "../src/managed_read.hpp"
inline void TestManagedReads() {
    using gm::ManagedReadError;
    int method{},object{},boxed=42,exception{},calls{},unboxes{};
    bool fail{},nullResult{},nullUnbox{};
    auto invoke=[&](void* m,void* o,void**,void** ex)->void* {
        ++calls; require(m==&method&&o==&object,"transient read preserves method and instance");
        *ex=fail?&exception:nullptr; return nullResult?nullptr:&boxed;
    };
    auto unbox=[&](void* b)->void* { ++unboxes; return nullUnbox?nullptr:b; };
    int value=99; ManagedReadError error{};
    require(gm::ReadManagedValue(&method,&object,nullptr,value,error,invoke,unbox)&&value==42&&error==ManagedReadError::None,
        "successful managed read copies its boxed value");
    fail=true; value=99; int before=unboxes;
    require(!gm::ReadManagedValue(&method,&object,nullptr,value,error,invoke,unbox)&&value==0&&
        error==ManagedReadError::ManagedException&&unboxes==before,
        "entity disappearing during position read returns failure without throwing or unboxing stale output");
    fail=false; nullResult=true; value=99;
    require(!gm::ReadManagedValue(&method,&object,nullptr,value,error,invoke,unbox)&&value==0&&
        error==ManagedReadError::NullValue&&unboxes==before,"null boxed result never becomes a native exception");
    void* reference=&object;
    require(gm::ReadManagedObject(&method,&object,nullptr,reference,error,invoke)&&!reference,
        "null object result remains legitimate for missing world or rod references");
    nullResult=false; nullUnbox=true;
    require(!gm::ReadManagedValue(&method,&object,nullptr,value,error,invoke,unbox)&&error==ManagedReadError::NullValue,
        "null unbox pointer is rejected before memcpy");
    int oldCalls=calls;
    require(!gm::ReadManagedValue(nullptr,&object,nullptr,value,error,invoke,unbox)&&calls==oldCalls&&
        error==ManagedReadError::MissingMethod,"missing method does not call runtime");
    nullUnbox=false;
    require(gm::ReadManagedValue(&method,&object,nullptr,value,error,invoke,unbox)&&value==42,
        "next entity can still be read after a transient managed failure");
    // The same value-reader drives the ESP validity/active/position checks.
    int displayed{},reads{};
    for(int i=0;i<3;++i) {
        fail=i==1; ++reads;
        if(gm::ReadManagedValue(&method,&object,nullptr,value,error,invoke,unbox)) ++displayed;
    }
    require(reads==3&&displayed==2,"removed flower skips only its marker and does not abort later markers");
    // Reproduce the crash trigger: validity succeeded, but the subsequent
    // position call returns a managed exception. Exercise the production
    // position wrapper together with the managed reader and range filter.
    gm::Vec3 boxedPosition{2,3,4}; bool positionException{}; bool positionNull{};
    auto positionInvoke=[&](void*,void*,void**,void** ex)->void* {
        *ex=positionException?&exception:nullptr; return positionNull?nullptr:&boxedPosition;
    };
    auto positionRead=[&](gm::Vec3& p) {
        return gm::ReadManagedValue(&method,&object,nullptr,p,error,positionInvoke,[](void* v){return v;});
    };
    auto position=gm::ReadPositionOrInvalid(positionRead);
    require(gm::ValidPosition(position)&&position.x==2&&position.y==3&&position.z==4,
        "collection position preserves successful game coordinates");
    positionException=true;
    position=gm::ReadPositionOrInvalid(positionRead);
    require(!gm::ValidPosition(position)&&!gm::FarPickupInRange(std::sqrt(position.x*position.x+position.y*position.y+position.z*position.z),30),
        "valid entity whose position raises a managed exception cannot be queued as an origin pickup");
    positionException=false; positionNull=true;
    require(!gm::ValidPosition(gm::ReadPositionOrInvalid(positionRead)),
        "null boxed collection position is rejected without native throw");
    positionNull=false; boxedPosition={0,0,0};
    require(gm::ValidPosition(gm::ReadPositionOrInvalid(positionRead)),
        "real world origin remains a valid collection position");
    for(auto bad:{NAN,INFINITY,1000001.f}) {
        boxedPosition={bad,0,0};
        require(!gm::ValidPosition(gm::ReadPositionOrInvalid(positionRead)),
            "nonfinite or out-of-world position cannot enter collection queue");
    }
    boxedPosition={1,2,3}; int accepted{};
    for(int i=0;i<4;++i) {
        positionException=i==1; positionNull=i==2;
        if(gm::ValidPosition(gm::ReadPositionOrInvalid(positionRead))) ++accepted;
    }
    require(accepted==2,"failed position reads skip individual targets and later targets continue scanning");
    gm::CollectFacts resource; resource.active=true; resource.naturalMaterial=true; resource.drop=true;
    resource.valid=false; // A required classification read failed.
    require(gm::CollectSelect(resource,1u<<4,gm::CollectAll)<0&&
        gm::FarPickupKind(resource,1u<<4,gm::FarMaterialMask)==gm::CollectKind::None,
        "unknown classification never enables nearby or range pickup even with a material pick slot");
    require(gm::ObserveCollection(true,false,false,30266,0,false,-1,-1,100)==gm::CollectObservation::Pending&&
        gm::ObserveCollection(true,false,false,30266,0,false,-1,-1,5000)==gm::CollectObservation::Unconfirmed,
        "failed validity or config read does not falsely count a consumed resource");
}
