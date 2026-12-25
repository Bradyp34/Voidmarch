#pragma once
#include "CoreMinimal.h"

class AVMState;
class AVMPilot;

namespace VMEvade
{
struct FView;
void Show(AVMState& S,AVMPilot& P,int Op,FVector Start,FVector End,FVector Attack);
void Draw(AVMState& S,float Dt);
void Reset(AVMState& S);
#if !UE_BUILD_SHIPPING
bool ArtTest(AVMState& S);
#endif
}
