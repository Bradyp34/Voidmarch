#pragma once
#include "CoreMinimal.h"

class AVMPilot;

namespace VMDash
{
    constexpr float Cooldown=2.4f;
    inline float Period(float Rate){return Cooldown/(1.f+.01f*Rate);}
#if !UE_BUILD_SHIPPING
    bool Test(AVMPilot* Pilot);
#endif
}
