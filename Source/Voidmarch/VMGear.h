#pragma once
#include "CoreMinimal.h"
#include "VMGear.generated.h"

struct FVMFoe;
class AVMState;
class AVMPilot;

namespace VMGear
{
    enum ESlot { Firearm, Melee, Ordnance };
    enum EStat { None, Power, Radius, Root, Stun, Cooldown, Speed, Stability, Loading, Capacity };
}

// An empty roll is the plain base kit. Serialized, replicated values travel
// with the item, never with the slot or the last player to equip it.
USTRUCT()
struct FVMRoll
{
    GENERATED_BODY()
    UPROPERTY() int32 Level=0;
    UPROPERTY() int32 First=0;
    UPROPERTY() int32 Second=0;

    bool operator==(const FVMRoll&) const = default;
    int32 Value(int32 Stat) const
    {
        return First/100==Stat?First%100:Second/100==Stat?Second%100:0;
    }
    float Bonus(int32 Stat) const {return 1.f+Value(Stat)*.01f;}
    float Strength() const {return (1+.09f*Level)*Bonus(VMGear::Power);}
    float Radius() const {return Bonus(VMGear::Radius);}
    float Recharge() const {return 1.f-Value(VMGear::Cooldown)*.01f;}
    void PromoteAffixes();
    FString Stats() const;
    FString Summary() const;
    bool Valid(VMGear::ESlot Slot,int32 Id) const;
    void Affect(FVMFoe& Foe) const;
    static FVMRoll Make(FRandomStream& Stream,VMGear::ESlot Slot,int32 Id,int32 Level);
};

namespace VMGear
{
    bool Test(AVMState* S,AVMPilot* P);
}
