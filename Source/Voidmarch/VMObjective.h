#pragma once
#include "CoreMinimal.h"

class AVMState;
class AVMPilot;
struct FVMRun;

namespace VMObjective
{
    struct FVisual;

    struct FNode
    {
        FVector Pos;
        float Radius;
        bool Active;
        bool Complete;
        FString Label;
        uint32 Tint;
        int32 Id;
    };

    TArray<FNode> Nodes(const AVMState* S);
    FVector Center(const FVMRun& R, const FNode& Node);
    FString Title(int32 World);
    bool Tour(const AVMState* S);
    FString Instruction(const AVMState* S, const AVMPilot* P);
    void Strike(AVMPilot* P, const FNode& Target);
    void Melee(AVMPilot* P, FVector Direction);
    void Step(AVMState* S, float Dt);
    void Render(AVMState* S, float Dt);
    void Clear(AVMState* S);
    void DriveTest(AVMState* S, AVMPilot* P);
    bool Test(AVMState* S, AVMPilot* P);
}
