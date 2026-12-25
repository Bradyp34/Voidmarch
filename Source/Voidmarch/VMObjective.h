#pragma once
#include "CoreMinimal.h"

class AVMState;
class AVMPilot;
struct FVMRun;
struct FVMFoe;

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
        // Optional pilot boundary, independent of the weapon hit sphere.
        float Halo=0;
    };

    TArray<FNode> Nodes(const AVMState* S);
    FVector Center(const FVMRun& R, const FNode& Node);
    FString Title(int32 World);
    FString Title(const FVMRun& R);
    int32 Steps(const FVMRun& R);
    bool Shootable(const FVMRun& R);
    bool BlocksShot(const FVMRun& R,const FNode& Node);
    float BonusLimit(const FVMRun& R);
    bool InRange(const AVMPilot* P,const FNode& Node);
    // Server-side check. Peers use the active pad's replicated hold time.
    bool Contests(const AVMState* S,const FVMFoe& F,const FNode& N);
    bool Relevant(const AVMPilot* P,const FNode& Node,bool Escort=false);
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
