#pragma once

#include "CoreMinimal.h"

class AVMState;
class USceneComponent;

namespace VMEchoArt
{
    uint32 Shrine(AVMState& S,USceneComponent* Parent,FVector Point,FRotator Facing);
    void Tick(AVMState& S,float Dt);
}
