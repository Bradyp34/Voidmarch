#pragma once
#include "CoreMinimal.h"

class AVMState;

namespace VMAbility
{
    // Mono signed PCM at 24 kHz. Use PowerId for ordnance and TacticalBase + Op for operators.
    // Beats are cast, grenade flight/contact, impact and cooldown ready.
    TArray<int16> RenderCue(int32 Id,int32 Beat);
    void Sound(AVMState* State,const FVector& At,int32 Id,int32 Beat,float Gain);
}
