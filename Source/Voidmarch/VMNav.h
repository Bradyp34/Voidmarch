#pragma once

#include "CoreMinimal.h"

struct FVMLevel;
struct FVMRun;
struct FVMFoe;
struct FVMStrike;
class AVMState;

namespace VMNav
{
    FVMFoe MakeFoe(const FVMRun& Run,int32 Index,int32 Allies,bool Boss,FRandomStream& Roll,bool Tour=false);
    float SpawnDelay(const FVMRun& Run,int32 Spawned,int32 Allies);
    bool GroundCue(const FVMFoe& F);
    bool Threatens(const AVMState& State,const FVMFoe& F,const FVMStrike& Zone,FVector Player,float* Until=nullptr);
    // The horizontal right vector stays stable even while aiming down a sight
    // at the floor. Screen Y increases downwards.
    inline FVector2D Bearing(FVector Source,FVector Player,FVector Right)
    {
        const FVector D=Source-Player;
        return FVector2D(D.X*Right.X+D.Y*Right.Y,D.Y*Right.X-D.X*Right.Y).GetSafeNormal();
    }

    // Movement tracks the continuous ramp surface. Sight and weapons instead
    // use AVMState::Clear and Trace, which intersect the floor and ceilings.
    bool Walkable(const FVMLevel& Level,FVector A,FVector B,float Clearance);
    FVector Project(FVector P,const FVMLevel& Level,float Extent);
    FVector Advance(const FVMLevel& Level,FVector P,FVector Step,float Extent);
}
