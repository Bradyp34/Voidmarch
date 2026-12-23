#pragma once
#include "CoreMinimal.h"

class AVMState;
class AVMPilot;

namespace VMAbility
{
    // Keep the original cues and multiplayer marker bits stable. Inventory
    // power IDs 8+ follow the tactical block in the presentation catalog.
    constexpr int32 TacticalBase=8;
    constexpr int32 AddedPowers=22;
    constexpr int32 Count=26;
    constexpr int32 PowerId(int32 Power){return Power<TacticalBase?Power:Power+(AddedPowers-TacticalBase);}
    constexpr bool IsPower(int32 Id){return Id>=0 && Id<Count && (Id<TacticalBase || Id>=AddedPowers);}
    constexpr int32 PowerIndex(int32 Id){return IsPower(Id)?(Id<TacticalBase?Id:Id-(AddedPowers-TacticalBase)):INDEX_NONE;}
    struct FAccent;
    struct FMarker
    {
        TWeakObjectPtr<AActor> Actor;
        FVector At=FVector::ZeroVector;
        float Age=0,Life=0,Spin=0;
        int32 Id=0;
        bool Local=false,Sloped=false;
        TSharedPtr<FAccent> Accent;
    };
    void StartAccent(FMarker& Marker,FVector Forward,FVector Peak,float Radius,float Motion,double SweepDegrees);
    void AdvanceAccent(FMarker& Marker,float Motion);
#if !UE_BUILD_SHIPPING
    bool ValidateAccents();
#endif
    const TCHAR* Name(int32 Id);
    uint32 Color(int32 Id);
    void FlightCue(AVMState* State,const FVector& At,int32 Id,bool Bounce);
    void Advance(AVMState* State,float Dt);
    void NetReview(AVMState* State,float Dt);
}
