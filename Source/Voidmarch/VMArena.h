#pragma once
#include "CoreMinimal.h"

class AVMState;
class AVMPilot;

namespace VMArena
{
    struct FVisual;
    void Step(AVMState* S,float Dt);
    void Visuals(AVMState* S,float Dt);
    void Clear(AVMState* S);
    bool Safe(const AVMState* S,const AVMPilot* P);
    FString Hint(const AVMState* S,const AVMPilot* P);
    bool Test(AVMState* S,AVMPilot* P);
}
