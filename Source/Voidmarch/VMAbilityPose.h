#pragma once
#include "CoreMinimal.h"

struct FVMesh;

namespace VMArmory
{
    // Shared view-relative gesture. Held effects are resolved from the actual
    // blended palm, so changing the supporting weapon never detaches the glyph.
    struct FAbilityPose
    {
        FVector Palm=FVector::ZeroVector, Lift=FVector::ZeroVector;
        FRotator Wrist=FRotator::ZeroRotator, Face=FRotator::ZeroRotator;
        float Reach=0, Scale=0;
        FTransform Apply(FTransform& Grip,const FTransform& Eye) const;
    };
    FAbilityPose SampleAbility(int32 Index,bool Tactical,float Phase,float Motion);
    void AbilityModel(FVMesh& Mesh,int32 Index,bool Tactical);
}
