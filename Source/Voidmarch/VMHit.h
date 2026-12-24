#pragma once
#include "CoreMinimal.h"
#include "Engine/NetSerialization.h"
#include "VMHit.generated.h"

class AVMPilot;

// One entry per target, element and kind of damage in a combat frame.
// This transient message is only sent back to the player who dealt the hit.
USTRUCT()
struct FVMHitReceipt
{
    GENERATED_BODY()
    UPROPERTY() FVector_NetQuantize10 At=FVector::ZeroVector;
    UPROPERTY() float Damage=0;
    UPROPERTY() int32 Target=INDEX_NONE;
    UPROPERTY() uint8 Element=0;
    UPROPERTY() uint8 Count=0;
    UPROPERTY() uint8 Flags=0;
};

namespace VMHit
{
    constexpr float Life=.78f;
    constexpr int Limit=16;
    enum EFlags : uint8 {Weak=1,Kill=2,Broken=4,Shield=8,Armor=16,Periodic=32,Secondary=64};
    struct FNumber
    {
        FVector At=FVector::ZeroVector;
        float Damage=0,Age=0;
        int32 Target=INDEX_NONE,Element=0,Count=0;
        bool Weak=false,Kill=false,Broken=false,Shield=false,Armor=false,Periodic=false,Secondary=false;
    };
    struct FQueue
    {
        TArray<FVMHitReceipt> Pending;
        int32 Room=INDEX_NONE,Gun=INDEX_NONE,Ammo=0;
        float Accent=0;
    };
    void Record(AVMPilot& P,int32 Target,const FVector& At,float Damage,int32 Element,uint8 Flags);
    void Tick(AVMPilot& P,float Dt);
    void Reset(AVMPilot& P);
#if !UE_BUILD_SHIPPING
    bool Test(AVMPilot& P);
#endif
}
