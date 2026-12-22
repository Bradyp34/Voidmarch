#pragma once

#include "CoreMinimal.h"

struct FVMLevel;

namespace VMNav
{
    // Movement tracks the continuous ramp surface. Sight and weapons instead
    // use AVMState::Clear and Trace, which intersect the floor and ceilings.
    bool Walkable(const FVMLevel& Level,FVector A,FVector B,float Clearance);
    FVector Project(FVector P,const FVMLevel& Level,float Extent);
    FVector Advance(const FVMLevel& Level,FVector P,FVector Step,float Extent);
}
