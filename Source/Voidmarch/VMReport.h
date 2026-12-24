#pragma once
#include "CoreMinimal.h"
#include "VMReport.generated.h"

struct FVMRun;
struct FVMFoe;
class AVMPilot;
class AVMState;

// Freeze the names at impact. A foe's slot can be reused before the wipe.
struct FVMThreat
{
    FString Source,Move,Advice;
    static FVMThreat Enemy(const FVMRun& R,const FVMFoe& F);
    static FVMThreat Arena(const FVMRun& R);
    static FVMThreat Crown(const FVMRun& R,const FVMFoe& F);
    static FVMThreat Junction();
};

USTRUCT()
struct FVMWoundEntry
{
    GENERATED_BODY()
    UPROPERTY() FString Source;
    UPROPERTY() FString Move;
    UPROPERTY() FString Advice;
    UPROPERTY() int32 Damage=0;
    UPROPERTY() int32 AtMs=0;
    UPROPERTY() bool Saved=false;
    UPROPERTY() bool Down=false;
};

enum class EVMSource : uint8 { Gun,Melee,Ordnance,Active,Trait,Effects,BankShot,OrdnanceCore,BladeArt };

// Planet totals travel with the kit. Older checkpoints can have damage
// from before tracking began. Keep it separate from attributed damage.
USTRUCT()
struct FVMOutput
{
    GENERATED_BODY()
    UPROPERTY() int32 Gun=0;
    UPROPERTY() int32 Melee=0;
    UPROPERTY() int32 Ordnance=0;
    UPROPERTY() int32 Active=0;
    UPROPERTY() int32 Trait=0;
    UPROPERTY() int32 Effects=0;
    UPROPERTY() int32 Activations=0;
    UPROPERTY() int32 Parries=0;
    UPROPERTY() int32 Arts=0;
    UPROPERTY() int32 BladeDamage=0; // Reflected shots and arts, included in Melee.
    UPROPERTY() int32 Cores=0;
    UPROPERTY() int32 CoreDamage=0; // Included in Ordnance.
    void Add(EVMSource Source,int32 Loss);
    bool Valid(int32 Damage) const;
    FString Highlight(int32 Total) const;
};

namespace VMReport
{
    void Record(AVMPilot& P,const FVMThreat& Threat,int32 Loss,bool Saved,bool Down);
    void Clear(AVMPilot& P);
#if !UE_BUILD_SHIPPING
    bool Test(AVMState& S,AVMPilot& P);
#endif
}
