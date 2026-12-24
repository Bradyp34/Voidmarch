#pragma once
#include "CoreMinimal.h"

class AVMPilot;
class AVMState;

namespace VMPair
{
    constexpr float Rest=8.f;
    struct FInfo
    {
        const TCHAR *Name,*Effect;
        float Window;
    };

    bool Practice(const AVMState& S);
    int32 PracticePair(int32 World);
    const FInfo& Info(int32 Pair);
    const TCHAR* Follow(int32 Id);
    int32 Primed(const AVMPilot& P,float& Seconds);
    int32 Finished(const AVMPilot& P,float& Seconds);
    bool Charged(const AVMPilot& P);
    void Trigger(AVMPilot& P,int32 Id,FVector At);
    void LoadSounds(AVMState& S);
#if !UE_BUILD_SHIPPING
    void NetCheck(AVMState& S);
    bool Test(AVMPilot& P);
#endif
}
