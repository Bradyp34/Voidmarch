#pragma once

#include "CoreMinimal.h"

struct FVMLevel;
struct FVMRun;
struct FVMFoe;

namespace VMNav
{
    FVMFoe MakeFoe(const FVMRun& Run,int32 Index,int32 Allies,bool Boss,FRandomStream& Roll,bool Tour=false);
    float SpawnDelay(const FVMRun& Run,int32 Spawned,int32 Allies);

    // Movement tracks the continuous ramp surface. Sight and weapons instead
    // use AVMState::Clear and Trace, which intersect the floor and ceilings.
    bool Walkable(const FVMLevel& Level,FVector A,FVector B,float Clearance);
    FVector Project(FVector P,const FVMLevel& Level,float Extent);
    FVector Advance(const FVMLevel& Level,FVector P,FVector Step,float Extent);
}
