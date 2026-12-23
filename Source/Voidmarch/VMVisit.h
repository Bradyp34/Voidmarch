#pragma once
#include "VMGame.h"

// Only the host rolls a seed. Derive each feature independently, so inspecting
// a gate or reloading a checkpoint never advances the loot or spawn streams.
namespace VMVisit
{
    inline uint32 Draw(const FVMRun& R,uint32 Salt)
    {
        uint32 X=uint32(R.Seed) ^ (uint32(R.World+1)*0x9e3779b9u) ^ Salt;
        X=(X^(X>>16))*0x7feb352du;
        X=(X^(X>>15))*0x846ca68bu;
        return X^(X>>16);
    }

    // The six non-uniform three-bit masks all include both encounters.
    inline bool Mixed(const FVMRun& R,uint32 Salt)
    {
        return R.VisitVersion && ((1u+Draw(R,Salt)%6) & (1u<<(R.Leg/4)));
    }
    inline bool Alternate(const FVMRun& R) {return Mixed(R,0xd71a29u);}
    inline bool AlternateBoss(const FVMRun& R) {return Mixed(R,0x52b2f1u);}

    inline EVMPlan Plan(const FVMRun& R)
    {
        if(!R.VisitVersion || R.Leg<=0 || R.Cache()) return EVMPlan::Dock;
        if(R.Boss()) return Mixed(R,0x6af45bu)?EVMPlan::Pit:EVMPlan::Colonnade;
        if(R.Hold() && R.Route!=0) return EVMPlan::Redoubt;
        // A random start and an odd stride visit all four plans before a
        // repeat. Easy missions use the spare plan after their assault.
        const uint32 Roll=Draw(R,0xec322du);
        const uint32 Index=R.Leg/4+int(R.Hold());
        return EVMPlan(int(EVMPlan::Canyon)+((Roll+Index*((Roll&4)?3:1))&3));
    }

    inline int32 NewSeed(const FVMRun& Previous)
    {
        FVMRun First;
        First.VisitVersion=1;
        First.World=0;
        First.Leg=1;
        First.Seed=Previous.Seed;
        const EVMPlan Last=Plan(First);
        do First.Seed=FMath::RandRange(100000,999999);
        while(Previous.VisitVersion && Plan(First)==Last);
        return First.Seed;
    }

    // One optional contract on a Medium or Hard gate after a depot, or none.
    // Easy and mandatory gates always stay free of reinforcements.
    enum class EPatrol { None, IronGuard, Spellguard };
    inline EPatrol Patrol(const FVMRun& R,int32 Leg,int32 Route)
    {
        if(!R.VisitVersion || (Leg!=5 && Leg!=9) || Route<1 || Route>2) return EPatrol::None;
        const uint32 Roll=Draw(R,0x162a55u);
        if(Roll%6!=uint32((Leg==5?0:2)+Route-1)) return EPatrol::None;
        return (Roll/6)%2?EPatrol::IronGuard:EPatrol::Spellguard;
    }
    inline EPatrol Patrol(const FVMRun& R) {return Patrol(R,R.Leg,R.Route);}
    inline const TCHAR* Name(EPatrol Kind)
    {
        return Kind==EPatrol::IronGuard?TEXT("Iron guard"):TEXT("Spellguard");
    }
    constexpr int32 Escorts=4;
    constexpr int32 Bounty=24;
}
