#pragma once

#include "CoreMinimal.h"

class AVMState;

namespace VMArmory
{
    // Beats follow the animation in order: latch, cell free, seat, finish.
    void PlayReloadCue(AVMState* State,int32 Family,int32 Beat,float Gain);
}
