#pragma once
#include "CoreMinimal.h"

class AVMState;
class AVMPilot;
struct FVMRun;
struct FVMKit;

namespace VMArchive
{
    constexpr int TacticalCost=5;
    constexpr int PassiveCost=4;
    FString Proof(const FVMRun& Run,int Book,int Slot);
    FString Feat(int Op,bool Passive);
    FString Counter(const FVMKit& K,bool Passive);
    void OnCast(AVMPilot& P);
    constexpr int32 UpgradeCount=14;
    constexpr int32 SecretMask=255;
    int32 FindCount();
    bool Valid(const FVMRun& R);
    bool MayDrop(const FVMRun& R,int32 Book,int32 Id);
    bool ChallengeOnly(int32 Slot);
    bool Observe(FVMRun& R,const FVMKit& K);
    void Restore(FVMRun& R);
    void OnWeakHit(AVMPilot& P);
    bool Hidden(const FVMRun& Run,int Book,int Slot);
    FString Requirement(const FVMRun& Run,int Book,int Slot);
    void OnKill(AVMPilot& P,bool Boss,int Element,bool Critical);
    void OnClear(AVMState& S);
    void Equip(AVMPilot& P,int Choice);
}
