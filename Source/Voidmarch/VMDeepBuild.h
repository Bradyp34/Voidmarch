#pragma once
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING
#include "VMReward.h"

class AVMPilot;

namespace VMDeepBuild
{
    bool LinkPilot();
    bool RedlinePilot();
    bool Shop(AVMPilot& P,FVMKit& Expected,int& Spent);
    int Pick(const FVMRun& R,const FVMKit& K,const VMReward::FHand& Cards);
    bool Prefer(const FVMRun& R,const FVMKit& K,const VMReward::FCard& Next,const VMReward::FCard& Current);
    void Spend(AVMPilot& P);
}
#endif
