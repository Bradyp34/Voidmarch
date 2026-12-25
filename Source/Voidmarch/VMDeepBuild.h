#pragma once
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING
#include "VMReward.h"

class AVMPilot;

namespace VMDeepBuild
{
    int Pick(const FVMRun& R,const FVMKit& K,const VMReward::FHand& Cards);
    void Spend(AVMPilot& P);
}
#endif
