#pragma once
#include "CoreMinimal.h"

class AVMState;
class AVMPilot;

namespace VMAwaken
{
struct FVisual;
void Play(AVMState& S,AVMPilot* Pilot,int32 Id,FVector From,FVector At,const TArray<FVector>& Targets);
void Draw(AVMState& S,float Dt);
void Reset(AVMState& S);
#if !UE_BUILD_SHIPPING
bool TestArt(AVMState& S);
#endif
}
