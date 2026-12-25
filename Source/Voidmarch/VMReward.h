#pragma once
#include "CoreMinimal.h"
#include "VMGear.h"
#include "Containers/StaticArray.h"

struct FVMRun;
struct FVMKit;

namespace VMReward
{
    enum class EKind : uint8 { Gun, Grenade, Spell, Upgrade, Artifact, Path, Melee, Surge };

    struct FCard
    {
        EKind Kind=EKind::Upgrade;
        int32 Id=0,Mod=0,Tier=1;
        FVMRoll Roll{};
        bool operator==(const FCard&) const = default;
    };
    using FHand=TStaticArray<FCard,3>;

    // Same seed, current equipment and operator on the HUD and on the host.
    FHand Deal(const FVMRun& R,const FVMKit& K);
    // Both pages share one pick. The normal page owns the room's Surge roll.
    FHand BonusHand(const FVMRun& R,const FVMKit& K);
    // The first rolled item in the revealed hand carries the route bonus.
    // An Overload stacks on it without displacing either class choice.
    int BonusSlot(const FVMRun& R,const FHand& Cards);
    int ChargedSlot(const FVMRun& R,const FHand& Cards);
    int ChargedSlot(const FVMRun& R,const FVMKit& K);
    FString Name(const FCard& C,const FVMKit& K);
    FString Detail(const FCard& C,const FVMKit& K);
    const TCHAR* PowerDescription(int32 Id);
    bool Apply(const FCard& C,FVMKit& K);
    bool Test();
}
