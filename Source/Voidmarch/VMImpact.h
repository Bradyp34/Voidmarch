#pragma once
#include "CoreMinimal.h"

class AVMState;

namespace VMImpact
{
    // Contact normals point out of the surface. A zero radius is one round.
    // These effects are local and never choose targets or apply damage.
    void Spawn(AVMState* State,FVector Point,FVector Normal,int32 Element,float Radius,bool Foe);
    void Combo(AVMState* State,int32 Pair,FVector At);
    void Tick(AVMState* State,float Dt);
    void Clear(AVMState* State);

    int32 Active(AVMState* State);
    int32 Quads(AVMState* State);
}
