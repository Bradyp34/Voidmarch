#pragma once
#include "CoreMinimal.h"

class AVMState;

namespace VMAbility
{
    // Mono signed PCM at 24 kHz. Powers use 0-7, operator abilities use 8 + Op.
    // Beats are cast, grenade flight/contact, impact and cooldown ready.
    TArray<int16> RenderCue(int32 Id,int32 Beat);
    void Sound(AVMState* State,const FVector& At,int32 Id,int32 Beat,float Gain);
}
