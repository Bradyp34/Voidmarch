#pragma once
#include "CoreMinimal.h"

class AVMPilot;
class AVMState;

namespace VMRedlineFX
{
    // Send final contacts once from authority. No damage or target selection here.
    void Burst(AVMPilot& P,int Id,FVector At,const TArray<FVector>& OtherTargets);
    void Reset(AVMState& S);
    void Tick(AVMState& S,float Dt);
#if !UE_BUILD_SHIPPING
    float VisibleAge(const AVMState& S,int Id);
    bool Test(AVMState& S,AVMPilot& P);
#endif
}
