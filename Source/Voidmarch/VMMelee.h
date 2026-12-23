#pragma once
#include "VMData.h"

struct FVMKit;

namespace VMMelee
{
    // Reach places the center of the sweep. Radius also applies to the
    // sides. Distances are in cm and interval includes the return to grip.
    struct FBlade
    {
        float Damage,Interval,Reach,Radius;
        int32 Element;
    };
    inline constexpr FBlade Stats[]={
        {162,.66f,129,163,VM::Kinetic}, // Chainblade
        {238,.98f,129,244,VM::Kinetic}, // Grav hammer
        {171,.76f,215,169,VM::Shock},   // Volt spear
        {189,.81f,215,178,VM::Cold},    // Rime pike
        {252,.94f,129,154,VM::Void}     // Null cleaver
    };
    static_assert(UE_ARRAY_COUNT(Stats)==UE_ARRAY_COUNT(VM::Blades));

    float Damage(const FVMKit& K);
    float Radius(const FVMKit& K);

    // Only glancing hits lose power. Direct contact with a low creature
    // must still count when the player aims across its shoulders.
    inline float Contact(float Distance,float Sweep)
    {
        return 1.f-.2f*FMath::SmoothStep(.65f*Sweep,Sweep,Distance);
    }
}
