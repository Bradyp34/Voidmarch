#pragma once
#include "CoreMinimal.h"

class AVMPilot;
class AVMState;

namespace VMGate
{
    inline constexpr int32 Duration=12;
    struct FView
    {
        int32 Ready=0,Total=0,Needed=0,Votes[3]={};
        int32 Choice=INDEX_NONE,Seconds=0,Leader=INDEX_NONE;
    };
    FView View(const AVMPilot& P);
    bool Invited(const AVMPilot& P);
    void Tick(AVMState& S);
#if !UE_BUILD_SHIPPING
    bool Test();
#endif
}
