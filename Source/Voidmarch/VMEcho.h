#pragma once
#include "VMGame.h"
#include "VMEchoPower.h"

namespace VMEcho
{
    bool Site(const FVMRun& R);
    int Offer(const FVMRun& R,const FVMKit& K,int Slot);
    struct FStep
    {
        int Action=INDEX_NONE,Hits=0,Start=0;
        FString Text(const FVMKit& K) const;
        FString NextMove(const FVMKit& K) const;
        FString Key(const AVMPilot& P) const;
        // Empty button means the action is temporarily unavailable.
        FString Prompt(const AVMPilot& P,FString& Button) const;
    };
    struct FInstructions
    {
        FStep Steps[3];
        int Count=0,Seconds=0;
        int Current(int Progress) const;
    };
    FInstructions Instructions(const FVMRun& R,int Id);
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
