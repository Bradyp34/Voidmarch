#pragma once
#include "CoreMinimal.h"

class AVMState;
class AVMPilot;
struct FVMRun;

namespace VMArena
{
    struct FVisual;
    void Step(AVMState* S,float Dt);
    void Visuals(AVMState* S,float Dt);
    void Clear(AVMState* S);
    bool Safe(const AVMState* S,const AVMPilot* P);
    bool WarningVisible(const AVMState* S);
    float UntilHit(const FVMRun& R);
    const TCHAR* AttackTitle(int32 World);
    const TCHAR* AttackTitle(const FVMRun& R);
    FString Hint(const AVMState* S,const AVMPilot* P);
    bool Test(AVMState* S,AVMPilot* P);
}
