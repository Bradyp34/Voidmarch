#pragma once
#include "CoreMinimal.h"

class AVMState;

namespace VMMastery
{
struct FView;
void Draw(AVMState& S,float Dt);
void Reset(AVMState& S);
#if !UE_BUILD_SHIPPING
bool TestArt(AVMState& S);
#endif
}
