#pragma once
#include "CoreMinimal.h"

class AVMPilot;

namespace VMMastery
{
    void Trigger(AVMPilot& P,int32 Id,FVector At);
#if !UE_BUILD_SHIPPING
    bool Test(AVMPilot& P);
#endif
}
