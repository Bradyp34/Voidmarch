#pragma once
#include "CoreMinimal.h"

class AVMState;
class AVMPilot;
struct FVMFoe;
struct FVMKit;

namespace VMReaction
{
    enum EKind:int32 {Shatter,Wildfire,Conduction,Collapse,Steam,Stasis,Count};
    constexpr float Window=3.f, Rest=2.5f;
    int32 Match(int32 Prime,int32 Hit);
    int32 Prime(AVMState& S,AVMPilot& P,FVMFoe& F,int32 Hit);
    void Resolve(AVMState& S,AVMPilot& P,int32 Index,int32 Kind,FVector At);
    void Draw(AVMState& S,int32 Id,FVector At);
    const TCHAR* Name(int32 Kind);
    const TCHAR* Effect(int32 Kind);
    int32 Element(const FVMKit& K,int32 Slot);
    int32 Button(int32 Slot);
    const TCHAR* Item(const FVMKit& K,int32 Slot);
    int32 Follow(const FVMKit& K,int32 Primer);
    float Remaining(const AVMState& S,const FVMFoe& F);
    bool Practice(const AVMState& S);
    void Equip(FVMKit& K,int32 Kind);
#if !UE_BUILD_SHIPPING
    bool Test(AVMPilot& P);
    bool TestArt(AVMState& S);
    bool TestChain(AVMPilot& P);
#endif
}
