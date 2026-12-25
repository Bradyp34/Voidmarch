#pragma once
#include "VMData.h"
#include "VMGear.h"

// Gameplay and comparison panels read the same base cast, before conditional
// effects, falloff, enemy defenses or the result of shooting a core.
namespace VMOrdnance
{
struct FProfile
{
    float RadiusCm,Base;
    float Radius(float Payload,const FVMRoll& Roll) const
    {
        return RadiusCm*FMath::Sqrt(Payload)*Roll.Radius();
    }
    float Amount(float Payload,const FVMRoll& Roll) const
    {
        return Base*Payload*Roll.Strength();
    }
};

inline constexpr int32 Mender=7;
inline constexpr FProfile Profiles[]={
    {428,204},{495,165},{531,172},{520,136},{572,144},{645,104},
    {736,85},{0,36},{460,132},{670,120},{260,292},{630,124}
};
static_assert(UE_ARRAY_COUNT(Profiles)==UE_ARRAY_COUNT(VM::Powers));
static_assert(VM::PowerElements[Mender]==INDEX_NONE);

inline float Cooldown(int32 Id,const FVMRoll& Roll,int32 Rate)
{
    return (Id==Mender?18.f:9.f)*Roll.Recharge()/(1.f+.01f*Rate);
}
}
