#pragma once
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING
class AVMPilot;
namespace VMPeriodic { bool Test(AVMPilot& P); }
#endif
