#pragma once
#include "CoreMinimal.h"

class AVMState;
class AVMPilot;
struct FVMRun;

namespace VMArchive
{
    constexpr int TacticalCost=5;
    constexpr int PassiveCost=4,PassiveLevel=4;
    void OnWeakHit(AVMPilot& P);
    bool Hidden(const FVMRun& Run,int Book,int Slot);
    FString Requirement(const FVMRun& Run,int Book,int Slot);
    void OnKill(AVMPilot& P,bool Boss,int Element,bool Critical);
    void OnClear(AVMState& S);
    void Equip(AVMPilot& P,int Choice);
}
