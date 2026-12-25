#pragma once

#include "CoreMinimal.h"

class AVMPilot;
class AVMState;
struct FVMFoe;
struct FVMKit;

namespace VMTalents
{
    const TCHAR* Name(int Op,int Path);
    FString Benefit(int Op,int Path,int Rank);

    // Combat hooks run on the authority. Read hit conditions before the
    // base element changes the foe, then resolve breaks and kills once.
    float Hit(const AVMPilot& P,const FVMFoe& F,float Amount);
    void Resolve(AVMPilot& P,FVMFoe& F,int Element,bool Critical,bool BrokeShield);
    float Wound(AVMPilot& P,float Damage);
    void Shield(const FVMKit& Caster,AVMPilot& Target,float Amount);
    float MeleeRadius(const FVMKit& K,float Radius);
    float TacticalRadius(const FVMKit& K,float Radius);
    void Tactical(AVMPilot& P);
    void Ordnance(AVMPilot& P);

    bool Test(AVMState* S,AVMPilot* P);
}
