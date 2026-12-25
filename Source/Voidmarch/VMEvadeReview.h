#pragma once
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING
class AVMPilot;
class AVMState;
class APlayerController;

namespace VMEvade
{
void Review(AVMState& S,AVMPilot& P,APlayerController& PC,int Step,bool Snaps);
}
#endif
