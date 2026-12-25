#pragma once
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING
class AVMState;
class AVMPilot;

namespace VMMastery
{
    void NetCheck(AVMState& S,AVMPilot& Captain,AVMPilot& Guest);
}
#endif
