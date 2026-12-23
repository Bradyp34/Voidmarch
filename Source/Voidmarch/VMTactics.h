#pragma once
#include "CoreMinimal.h"

class AVMState;
class AVMPilot;

namespace VMTactics
{
    // One replacement for each operator's V slot. The option belongs to the
    // kit, while the owning squad's Archive determines availability.
    const TCHAR* Name(int32 Op);
    const TCHAR* Description(int32 Op);
    int32 Visual(int32 Op);
    // Dot threshold for the two forward sweeps. Both damage and presentation
    // use the same half-angle, independent of the selected gesture.
    constexpr double ConeDot(int32 Op){return Op==4?.68:Op==5?.5:-1.;}
#if !UE_BUILD_SHIPPING
    bool Test(AVMState* State,AVMPilot* Pilot);
#endif
}
