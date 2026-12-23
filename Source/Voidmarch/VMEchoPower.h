#pragma once
#include "CoreMinimal.h"

class AVMPilot;

namespace VMEchoPower
{
    constexpr int Count=18;
    struct FInfo
    {
        const TCHAR *Name,*Trigger,*Effect;
        uint32 Color;
    };
    const FInfo& Info(int Id);
    double Cooldown(int Id);
    enum EAction { Dash, Weak, Melee, Empty, Ordnance, Tactical };
    void Fire(AVMPilot& P,EAction Action,FVector At,int Contact=INDEX_NONE,FVector Axis=FVector::ZeroVector);
#if !UE_BUILD_SHIPPING
    bool Test(AVMPilot& P);
#endif
}
