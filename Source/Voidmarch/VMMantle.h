#pragma once

#include "CoreMinimal.h"

struct FVMFoe;
struct FVMLevel;

namespace VMMantle
{
    // Support checks the actual foot height, so merely passing over a crate
    // does not lure a pursuer onto it.
    int32 Support(const FVMLevel& Level,FVector Feet);
    FVector OnTop(const FBox& Cover,FVector Point,float Clearance);
    bool Plan(const FVMLevel& Level,FVMFoe& F,FVector Feet,int32 SupportIndex,float Clearance);
    FVector At(const FVMFoe& F);
}
