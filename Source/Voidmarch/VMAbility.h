#pragma once
#include "CoreMinimal.h"

class AVMState;
class AVMPilot;

namespace VMAbility
{
    // IDs 0..7 are ordnance. IDs 8..21 follow the operator roster.
    constexpr int32 TacticalBase=8;
    constexpr int32 Count=22;
    struct FMarker
    {
        TWeakObjectPtr<AActor> Actor;
        FVector At=FVector::ZeroVector;
        float Age=0,Life=0,Spin=0;
        int32 Id=0;
        bool Local=false,Sloped=false;
    };
    const TCHAR* Name(int32 Id);
    uint32 Color(int32 Id);
    void FlightCue(AVMState* State,const FVector& At,int32 Id,bool Bounce);
    void Advance(AVMState* State,float Dt);
    void NetReview(AVMState* State,float Dt);
}
