#pragma once

#include "CoreMinimal.h"

class AVMPilot;
class AVMState;
struct FVMRun;

namespace VMScore
{
    enum class ETrack : uint8 { Hangar, Earth, Luna, Mars, Europa, Belt, Ruins, Guardian, Finale, Deimos, Io, Titan, Neptune, Count };
    void Tick(AVMPilot& P,const FVMRun& Run,float Dt);
    void Stop(AVMState& S);

#if !UE_BUILD_SHIPPING
    ETrack Current(const AVMPilot& P);
    int32 Voices(const AVMPilot& P);
    void Check(AVMPilot& P,float Dt);
    bool Verify();
#endif
}
