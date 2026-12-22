#pragma once
#include "CoreMinimal.h"
#include "Containers/StaticArray.h"

struct FVMRun;
struct FVMKit;

namespace VMReward
{
    enum class EKind : uint8 { Gun, Grenade, Spell, Upgrade, Artifact, Path };

    struct FCard
    {
        EKind Kind=EKind::Upgrade;
        int32 Id=0,Mod=0,Tier=1;
        bool operator==(const FCard&) const = default;
    };
    using FHand=TStaticArray<FCard,3>;

    // Same seed, current equipment and operator on the HUD and on the host.
    FHand Deal(const FVMRun& R,const FVMKit& K);
    FString Name(const FCard& C,const FVMKit& K);
    FString Detail(const FCard& C,const FVMKit& K);
    bool Apply(const FCard& C,FVMKit& K);
    bool Test();
}
