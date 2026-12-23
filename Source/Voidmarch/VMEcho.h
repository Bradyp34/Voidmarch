#pragma once
#include "VMGame.h"
#include "VMEchoPower.h"

namespace VMEcho
{
    bool Site(const FVMRun& R);
    int Offer(const FVMRun& R,const FVMKit& K,int Slot);
    FString Task(const FVMRun& R,int Id);
    FString Tracker(const FVMRun& R,const FVMKit& K);
    void Flash(AVMPilot& P,int Id,FVector At);
    void Event(AVMPilot& P,int Group);
    bool Settle(AVMPilot& P);
    void Accept(AVMPilot& P,int Id);
    void Toggle(AVMPilot& P,int Id);
    int Item(const FVMKit& K,int Index);
    bool Valid(const FVMKit& K);
#if !UE_BUILD_SHIPPING
    bool Test(AVMPilot& P);
#endif
}
