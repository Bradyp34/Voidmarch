#pragma once
#include "CoreMinimal.h"

class AVMState;

namespace VMLinkFX
{
    // End is the last victim of a relay, or the point of impact for a lone hit.
    void Spawn(AVMState& S,int32 Element,FVector At,FVector End);
    void Tick(AVMState& S,float Dt);
    void Reset(AVMState& S);
#if !UE_BUILD_SHIPPING
    float VisibleAge(const AVMState& S,int32 Element);
    bool Test(AVMState& S);
#endif
}
