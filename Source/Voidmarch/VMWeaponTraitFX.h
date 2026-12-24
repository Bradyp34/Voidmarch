#pragma once
#include "CoreMinimal.h"

class AVMState;

namespace VMWeaponTraitFX
{
    // Only the host picks targets. End is the first victim of a chain.
    void Spawn(AVMState& S,int32 Gun,FVector At,FVector End);
    void Tick(AVMState& S,float Dt);
    void Reset(AVMState& S);
#if !UE_BUILD_SHIPPING
    bool Test(AVMState& S);
#endif
}
