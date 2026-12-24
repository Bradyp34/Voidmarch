#pragma once
#include "CoreMinimal.h"

class AVMState;
class AVMPilot;

namespace VMFieldAudio
{
    struct FMixer;

    // Shared with the existing FX multicast. The first 16 IDs are the
    // original sound bank. 100 and up are reserved for world effects.
    enum EEffect:int32 { Blast=11,Roar=15,Pounce=100,Crush,LockOn };

    // True means this is a world cue, even when the mix drops it.
    bool Effect(AVMState& S,const FVector& At,int32 Cue);
    void Crown(AVMState& S,const FVector& At);
    void Muzzle(AVMState& S,const AVMPilot& Shooter,const FVector& At);
    void Reset(AVMState& S);
#if !UE_BUILD_SHIPPING
    bool Test(AVMPilot& P);
#endif
}
