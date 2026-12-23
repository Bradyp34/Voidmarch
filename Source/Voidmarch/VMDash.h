#pragma once
#include "CoreMinimal.h"

class AVMPilot;

namespace VMDash
{
    constexpr float Cooldown=2.4f;
#if !UE_BUILD_SHIPPING
    bool Test(AVMPilot* Pilot);
#endif
}
