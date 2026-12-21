#pragma once
#include "CoreMinimal.h"

// All transforms are relative to the optical axis. Both perspectives sample
// the same normalized timer, including the interval when the cell is in hand.
namespace VMArmory
{
    struct FWeaponPose
    {
        FTransform Cell=FTransform::Identity, Bolt=FTransform::Identity, Support=FTransform::Identity;
        FVector Offset=FVector::ZeroVector;
        FRotator Rotation=FRotator::ZeroRotator;
        float Raise=0;
    };
    FWeaponPose SampleWeapon(int32 Family,float Reload01,float Kick01=0);
    float ReloadBeat(int32 Family,int32 Beat);
}
