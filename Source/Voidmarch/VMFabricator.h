#pragma once
#include "VMReward.h"

class AVMPilot;

namespace VMFabricator
{
    constexpr int32 Slots=6;
    struct FOffer
    {
        VMReward::FCard Card{};
        int32 Price=0,Trim=0;
        bool Sold=false;
    };

    FOffer Offer(const FVMRun& R,const FVMKit& K,int32 Slot);
    void Tune(FVMKit& K,int32 Slot);
    struct FChange { FString Name,Before,After; };
    FChange Compare(const FVMKit& K,int32 Slot);
    void Purchase(AVMPilot& P,int32 Slot);
    bool Test();
}
