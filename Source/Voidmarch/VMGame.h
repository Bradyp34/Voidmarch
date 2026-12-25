#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Character.h"
#include "GameFramework/HUD.h"
#include "GameFramework/SaveGame.h"
#include "VMExtras.h"
#include "VMGear.h"
#include "VMAbility.h"
#include "VMSuit.h"
#include "VMLevel.h"
#include "VMGun.h"
#include "VMMenuPointer.h"
#include "VMInputModes.h"
#include "VMHandling.h"
#include "VMLobby.h"
#include "VMCreature.h"
#include "VMHit.h"
#include "VMWeaponTrait.h"
#include "VMReport.h"
#include "VMCore.h"
#include "VMBlade.h"
#include "VMTravel.h"
#include "VMEvade.h"
#include "VMLink.h"
#include "VMRedline.h"
#include "VMGame.generated.h"

struct FVMTraitEffects;
class UCameraComponent;
class UProceduralMeshComponent;
class USoundWave;
class AVMPilot;
namespace VMCrown { struct FVisual; }
namespace VMRupture { struct FVisual; }
namespace VMAwaken { struct FVisual; }
namespace VMMastery { struct FView; }
namespace VMEvade { struct FView; }
namespace VMFieldAudio { struct FMixer; }
namespace VMImpact { struct FPool; }
namespace VMObjective { struct FVisual; }
namespace VMArena { struct FVisual; }
namespace VMScore { struct FPlayer; }

// A single unreliable event carries the visible lanes of a shot plus any
// pierced bodies. Only the host decides which objects were struck.
USTRUCT()
struct FVMContact
{
    GENERATED_BODY()
    UPROPERTY() FVector_NetQuantize10 End=FVector::ZeroVector;
    // No surface normal means the tracer left the room without hitting anything.
    UPROPERTY() FVector_NetQuantizeNormal Normal=FVector::ZeroVector;
    UPROPERTY() bool Foe=false;
    UPROPERTY() bool Pierced=false;
    UPROPERTY() uint16 Blast=0;
};

USTRUCT()
struct FVMKit
{
    GENERATED_BODY()
    UPROPERTY() int32 Op=0;
    UPROPERTY() int32 Alt=0;
    UPROPERTY() int32 Trait=0;
    UPROPERTY() FVMRoll GunRoll;
    UPROPERTY() FVMRoll BladeRoll;
    UPROPERTY() FVMRoll PowerRoll;
    // Operator specialization belongs to this expedition, including transfers.
    UPROPERTY() int32 Path=-1;
    UPROPERTY() int32 Rank=0;
    UPROPERTY() int32 Evolution=0;
    UPROPERTY() int32 Vitality=0;
    UPROPERTY() int32 Purchases=0;
    UPROPERTY() int32 DamageBuys=0;
    UPROPERTY() int32 CycleBuys=0;
    UPROPERTY() int32 Earned=0;
    UPROPERTY() int32 FieldSpent=0;
    UPROPERTY() int32 ShopSpent=0;
    UPROPERTY() int32 Redline=0;
    UPROPERTY() bool RedlineActive=false;
    UPROPERTY() int32 RedlineStop=0;
    UPROPERTY() int32 RedlinePrior=0;
    UPROPERTY() int32 RedlineRevision=0;
    bool Overclocked() const {return RedlineActive && Redline>0 && Redline<=VMRedline::Count;}
    float ShieldLimit() const {return Overclocked()?float(VMRedline::Capacity):BarrierCap;}
    UPROPERTY() int32 StockStop=0;
    UPROPERTY() int32 StockSold=0;
    UPROPERTY() int32 StockFallback=0;
    UPROPERTY() int32 TacticalTrim=0;
    static constexpr int32 MaxTrim=60;
    float TacticalCooldown() const {return 19.f-TacticalTrim*.1f;}
    UPROPERTY() int32 Downs=0;
    // Challenge counters belong to this pilot on this planet, including resumes.
    UPROPERTY() int32 BladeKills=0;
    UPROPERTY() int32 AirCritKills=0;
    UPROPERTY() int32 PrecisionKills=0;
    UPROPERTY() int32 HeatKills=0;
    UPROPERTY() int32 SkillFeats=0;
    UPROPERTY() int32 TraitFeats=0;
    void Credit(int32 Amount){Money+=Amount; Earned+=Amount;}
    UPROPERTY() int32 Perk=-1;
    UPROPERTY() int32 Coat=0;
    UPROPERTY() int32 Relics=0;
    // One owned relic can grant its extra power. Zero is an empty slot.
    UPROPERTY() int32 Awakened=0;
    UPROPERTY() int32 Surges=0;
    UPROPERTY() int32 SurgeBank=0;
    UPROPERTY() int32 Insights=0;
    UPROPERTY() int32 Echoes=0;
    UPROPERTY() int32 EchoBank=0;
    UPROPERTY() int32 Conversion=0;
    UPROPERTY() int32 EchoTrial=INDEX_NONE;
    UPROPERTY() int32 EchoProgress=0;
    UPROPERTY() float EchoUntil=0;
    UPROPERTY() int32 EchoSeconds=0;
    UPROPERTY() TArray<int32> Growth;
    UPROPERTY() int32 Pace=0;
    UPROPERTY() int32 EdgePower=0;
    UPROPERTY() int32 Precision=0;
    UPROPERTY() int32 DashRate=0;
    UPROPERTY() int32 OrdnanceRate=0;
    UPROPERTY() int32 ShieldBreach=0;
    UPROPERTY() int32 Armor=0;
    // Only set by an actual upgrade application. A base augment or a
    // weapon modifier can affect the same stat without awarding the card.
    UPROPERTY() int32 FoundUpgrades=0;
    UPROPERTY() int32 Shots=0;
    UPROPERTY() int32 WeakHits=0;
    UPROPERTY() int32 DamageDone=0;
    UPROPERTY() int32 DamageTaken=0;
    UPROPERTY() FVMOutput Output;
    UPROPERTY() int32 Rescues=0;
    bool Has(int32 I) const {return (Relics&(1<<I))!=0;}
    UPROPERTY() int32 Gun=0;
    UPROPERTY() int32 Blade=0;
    UPROPERTY() int32 Power=0;
    UPROPERTY() int32 Mod=0;
    UPROPERTY() int32 Tier=0;
    UPROPERTY() int32 Money=0;
    UPROPERTY() int32 Frags=0;
    UPROPERTY() int32 Ammo=32;
    UPROPERTY() float HP=140;
    // Combat-only protection. Replicate it through the kit, never serialize it
    // into an expedition checkpoint. Only the server advances the clock.
    UPROPERTY(Transient) float Barrier=0;
    UPROPERTY(Transient) int32 BarrierSeconds=0;
    float BarrierTime=0;
    static constexpr float BarrierCap=75.f;
    static constexpr int32 BarrierDuration=8;
    void ClearBarrier(){Barrier=BarrierTime=0; BarrierSeconds=0;}
    void Shield(float Amount)
    {
        if(HP<=0 || Amount<=0) return;
        Barrier=FMath::Min(ShieldLimit(),Barrier+Amount);
        BarrierTime=BarrierSeconds=BarrierDuration;
    }
    void AdvanceBarrier(float Dt)
    {
        if(Barrier<=0) return;
        BarrierTime-=Dt;
        if(BarrierTime<=0 || HP<=0) ClearBarrier();
        else BarrierSeconds=FMath::CeilToInt(BarrierTime);
    }
    float Absorb(float Incoming)
    {
        const float Blocked=FMath::Min(Barrier,FMath::Max(0.f,Incoming));
        Barrier-=Blocked;
        if(Barrier<=0) ClearBarrier();
        return Incoming-Blocked;
    }
    UPROPERTY() float Damage=1;
    UPROPERTY() float Mag=1;
    UPROPERTY() float Handling=1;
    UPROPERTY() float Loading=1;
    UPROPERTY() float Cycle=1;
    UPROPERTY() float Payload=1;
    UPROPERTY() bool Claimed=false;
    const VM::FArm& Arm() const {return VM::Guns[Gun];}
    float MaxHP() const {return VM::Ops[Op].HP+Vitality;}
    int32 Price(int32 I) const;
    float BaseStrength() const {return Damage*(1+.09f*Tier)*(Mod==4?1.18f:1.f)*GunRoll.Bonus(VMGear::Power);}
    float Strength() const;
    int32 MaxAmmo() const {return FMath::RoundToInt(Arm().Clip*Mag*(Mod==3?1.4f:1.f)*GunRoll.Bonus(VMGear::Capacity));}
    float ReloadTime() const {return Arm().Load/(Loading*(Mod==5?1.38f:1.f)*GunRoll.Bonus(VMGear::Loading));}
    float Period() const {return Arm().Period/(Cycle*(Mod==1?1.22f:1.f)*GunRoll.Bonus(VMGear::Speed));}
    float Stability() const {return Handling*(Mod==2?1.9f:1.f)*GunRoll.Bonus(VMGear::Stability);}
    void Heal(float Amount){HP=FMath::Min(MaxHP(),HP+Amount);}
};

USTRUCT()
struct FVMRun
{
    GENERATED_BODY()
    UPROPERTY() int32 Stage=VM::Base;
    UPROPERTY() float Countdown=0;
    UPROPERTY(Transient) float FightStart=-1;
    // 0 = waiting on a living player, 1/2 = approach and midfield, 3 = full access.
    UPROPERTY() int32 WaveBand=3;
    UPROPERTY() int32 XP=0;
    // Progression uses depth. Exploration and first visits use destination IDs.
    UPROPERTY() int32 Furthest=2;
    UPROPERTY() int32 ClearMask=0;
    UPROPERTY() bool ClearedHere=false;
    // Only the ship bonus is exposed. Points already earned can be spent at the base.
    UPROPERTY() int32 Pushes=0;
    UPROPERTY() int32 Stake=0;
    UPROPERTY() int32 Settled=0;
    UPROPERTY() int32 Forfeit=0;
    UPROPERTY() int32 PriorKills=0;
    UPROPERTY() int32 PriorSeconds=0;
    static constexpr int32 FirstClearPoints=2;
    static constexpr int32 PushHealthPercent=8;
    static constexpr int32 PushPacePercent=5;
    int32 Payout() const { return Stake+3+2*Pushes; }
    int32 NextBonus() const { return 5+2*Pushes; }
    int32 AtRisk() const { return (Payout()+1)/2; }
    void Settle(bool Extract)
    {
        Forfeit=Extract?0:(Stake+1)/2;
        Settled=Extract?Payout():Stake-Forfeit;
        Points+=Settled;
        Stake=0;
    }
    UPROPERTY() int32 GunMask=9;
    UPROPERTY() int32 BladeMask=3;
    UPROPERTY() int32 PowerMask=129;
    UPROPERTY() int32 Secrets=0;
    UPROPERTY() int32 SeenPowers=0;
    UPROPERTY() int32 SeenSurges=0;
    UPROPERTY() int32 SeenRelics=0;
    UPROPERTY() int32 SeenUpgrades=0;
    UPROPERTY() int32 SeenAugments=0;
    UPROPERTY() int32 SeenEchoes=0;
    UPROPERTY() int32 SeenConversions=0;
    UPROPERTY() bool ChallengeRoster=false;
    UPROPERTY() int32 Mastery=0;
    UPROPERTY() int32 TraitMastery=0;
    UPROPERTY() int32 LegacySecrets=0;
    UPROPERTY() bool PersonalChallenges=false;
    UPROPERTY() int32 Tactics=0;
    UPROPERTY() int32 Passives=0;
    int32 Level() const {return XP/150+1;}
    UPROPERTY() int32 PerkMask=0;
    UPROPERTY() int32 CoatMask=1;
    bool OwnsFinish(int32 I) const
    {
        return I==0 || (I>0 && I<int32(UE_ARRAY_COUNT(VM::Coats)) && (CoatMask&(1<<I))!=0);
    }
    UPROPERTY() int32 LifetimeDamage=0;
    UPROPERTY() int32 LifetimeRevives=0;
    UPROPERTY() int32 SavedWorld=-1;
    UPROPERTY() int32 SavedLeg=0;
    UPROPERTY() int32 SavedCount=0;
    bool HasUnlock(int32 P,int32 I) const
    {
        if(P==0) return (Unlocked&(1<<(2+I)))!=0;
        if(P==1) return (GunMask&(1<<VM::GunId(I)))!=0;
        if(P==2) return I<3?(BladeMask&(1<<(I+2)))!=0:(PowerMask&(1<<VM::PowerIndex(I)))!=0;
        if(P==3) return (PerkMask&(1<<I))!=0;
        return (CoatMask&(1<<(I+1)))!=0;
    }
    bool GunAllowed(int I) const {return (GunMask&(1<<I))!=0;}
    void Earn(int Reward){ Points+=(XP+Reward)/150-XP/150; XP+=Reward; }
    UPROPERTY() int32 Seed=1;
    // Absent on older checkpoints. Keep their original layout and encounters.
    UPROPERTY() int32 VisitVersion=0;
    static constexpr int32 CurrentVisit=7;
    UPROPERTY() int32 Itinerary=0;
    UPROPERTY() int32 Visited=0;
    UPROPERTY() int32 Conquered=0;
    bool Branched() const {return VisitVersion>=7 && Itinerary!=0;}
    int32 DestinationAt(int32 At) const {return VMTravel::At(Branched()?Itinerary:0,At);}
    int32 Destination() const {return DestinationAt(World);}
    const TCHAR* PlaceName() const {return VMTravel::Name(Destination());}
    const TCHAR* StopName(int32 At) const {return VMTravel::Name(DestinationAt(At));}
    UPROPERTY() int32 Junction=0;
    UPROPERTY() float GridTime=-1;
    UPROPERTY() FVector GridPoint=FVector::ZeroVector;
    UPROPERTY() int32 GridStrike=0;
    UPROPERTY() int32 World=-1;
    UPROPERTY() int32 Leg=0;
    UPROPERTY() int32 Route=1;
    // Two bits per departure leg. Zero means no decision was recorded.
    UPROPERTY() int32 ChoiceBits=0;
    FString Difficulty() const;
    UPROPERTY() int32 Serial=0;
    UPROPERTY() int32 Remaining=0;
    UPROPERTY() int32 Kills=0;
    UPROPERTY() int32 Elapsed=0;
    UPROPERTY() int32 Points=0;
    UPROPERTY() int32 Unlocked=3;
    UPROPERTY() int32 Best=0;
    UPROPERTY() int32 Victories=0;
    UPROPERTY() int32 TotalKills=0;
    UPROPERTY() int32 Banked=-1;
    UPROPERTY() int32 NextWorld=0;
    UPROPERTY() bool CanResume=false;
    UPROPERTY() float Charge=0;
    UPROPERTY() int32 ObjectiveStep=0;
    UPROPERTY() int32 ObjectiveMask=0;
    UPROPERTY() float ObjectiveTime=0;
    // Independent of the capture/contest clock. A lost bonus never resets the mission.
    static constexpr int32 Waiting=0, Racing=1, EarnedBonus=2, MissedBonus=3;
    UPROPERTY() int32 ObjectiveBonus=0;
    UPROPERTY() float BonusTime=0;
    bool BonusCache() const
    {
        return Stage==VM::Reward && Branched() && Hold() && Charge>=1 && ObjectiveBonus==EarnedBonus;
    }
    UPROPERTY() float ArenaTime=0;
    UPROPERTY() int32 ArenaCycle=0;
    UPROPERTY() int32 ArenaPhase=0;
    UPROPERTY() FVector ArenaPoint=FVector::ZeroVector;
    void ResetEncounter()
    {
        GridTime=-1;
        GridPoint=FVector::ZeroVector;
        GridStrike=0;
        if(Destination()!=0 || (Leg!=2 && Leg!=3)) Junction=0;
        ObjectiveBonus=Waiting;
        BonusTime=0;
        Charge=ObjectiveTime=ArenaTime=0;
        ObjectiveStep=ObjectiveMask=ArenaCycle=ArenaPhase=0;
        ArenaPoint=FVector::ZeroVector;
    }
    // Schedule is part of the checkpoint. Never reinterpret an old room 6
    // (an objective) as a final boss, even after the current build changes.
    bool ShortVisit() const {return VisitVersion>=6;}
    int32 RoomCount() const {return ShortVisit()?6:12;}
    bool Departure() const {return Leg==RoomCount();}
    bool FinalBoss() const {return Leg==(ShortVisit()?6:11);}
    bool Cache() const {return ShortVisit()?Leg==4:Leg>0 && Leg%4==0;}
    bool Boss() const {return ShortVisit()?(Leg==3 || FinalBoss()):Leg%4==3;}
    bool Hold() const {return ShortVisit()?Leg==2:Leg%4==2;}
    int32 Depth() const {return Leg-Leg/4;}
    int32 Danger() const
    {
        if(Route<=2) return Route;
        if(!VisitVersion || Leg<3 || Leg>RoomCount()) return 1;
        const int32 Gate=ShortVisit()?(Leg==6?4:1):1+4*((Leg-1)/4);
        const int32 Code=(ChoiceBits>>(2*Gate))&3;
        return Code?Code-1:1;
    }
    bool TrialRoom() const {return Hold() || (ShortVisit() && FinalBoss());}
    int32 InsightPay() const {return (Boss()?2:1)+(ShortVisit()?(Danger()==2?2:1):0);}
    int32 ClearXP() const
    {
        if(ShortVisit()) return (Boss()?130:Cache()?35:45)+(Danger()==2?45:Danger()==1?18:0)+World*4;
        return (Boss()?100:Cache()?22:35+12*Route)+World*4;
    }
    int32 Threat() const {return FMath::Min(8,Elapsed/240);}
    int32 Layout() const {return int32(uint32(Seed)^uint32(Destination()+1)*0x27d4eb2du^uint32(Leg)*0x45d9f3bu^uint32(Route)*0x9e3779b9u);}
    int32 Path(int32 I) const {return Departure()?5:Boss()?4:Hold() || (ShortVisit() && Leg==5)?3:I;}
};

USTRUCT()
struct FVMDrop
{
    GENERATED_BODY()
    UPROPERTY() FVector Pos=FVector::ZeroVector;
    UPROPERTY() int32 ID=0;
    UPROPERTY() int32 Gun=-1;
    UPROPERTY() FVMRoll Roll;
    UPROPERTY() int32 Mod=0;
    UPROPERTY() int32 Tier=0;
    UPROPERTY() int32 Ammo=0;
    UPROPERTY() int32 Cost=0;
    UPROPERTY() int32 Upgrade=-1;
    UPROPERTY() int32 Power=-1;
    UPROPERTY() int32 Blade=-1;
    UPROPERTY() int32 Seed=0;
    FString Label() const;
};

// Freeze display names at debrief so historical gear survives catalog changes.
USTRUCT()
struct FVMOutfit
{
    GENERATED_BODY()
    UPROPERTY() FString Suit;
    UPROPERTY() FString Gear;
    UPROPERTY() FString Highlight;
    static FVMOutfit Capture(const FVMKit& K);
};

USTRUCT()
struct FVMDebrief
{
    GENERATED_BODY()
    UPROPERTY() FString Summary;
    UPROPERTY() FString Difficulty;
    UPROPERTY() int32 ExpeditionSeconds=-1;
    UPROPERTY() int32 Seed=0;
    UPROPERTY() bool FirstClear=false;
    UPROPERTY() int32 CrewTaken=0;
    UPROPERTY() TArray<FVMOutfit> Loadouts;
};

UCLASS()
class UVMProfile : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY() FVMRun Checkpoint;
    UPROPERTY() FVMKit Inventory;
    UPROPERTY() TArray<FString> Crew;
    UPROPERTY() TArray<FVMKit> Kits;
    UPROPERTY() TArray<FVMDrop> Field;
    UPROPERTY() TArray<FVector> Timers;
    UPROPERTY() FVMRun Account;
    // Keep the old tag and type readable. Migrated rows retain the original summary.
    UPROPERTY() TArray<FString> History;
    UPROPERTY() TArray<FVMDebrief> Debriefs;
    UPROPERTY() TMap<FString,int32> Finishes;
    void Migrate();
    int32 FinishFor(const FString& Id) const;
};

// Ground disks and swept lines use the same geometry on the server and HUD.
struct FVMStrike
{
    FVector A, B;
    float Radius, At;
    FVector Closest(FVector Point) const
    {
        const FVector AB=B-A;
        const FVector Flat(AB.X,AB.Y,0);
        return A+AB*FMath::Clamp(((Point-A)|Flat)/FMath::Max(1.,Flat.SizeSquared()),0.,1.);
    }
};
using FVMStrikes = TArray<FVMStrike,TInlineAllocator<5>>;

USTRUCT()
struct FVMFoe
{
    GENERATED_BODY()
    UPROPERTY() FVector_NetQuantize10 Pos=FVector::ZeroVector;
    UPROPERTY() float Yaw=180;
    UPROPERTY() int32 Type=0;
    UPROPERTY() int32 Variant=0;
    UPROPERTY() uint8 Breed=0;
    UPROPERTY() uint8 Family=0;
    UPROPERTY() int32 Crown=INDEX_NONE;
    UPROPERTY() float CrownCast=0;
    // A boss locks one pattern to the ground. Clients reconstruct the same
    // geometry from these two points, independent of later pilot movement.
    UPROPERTY() FVector_NetQuantize10 RuptureSource=FVector::ZeroVector;
    UPROPERTY() FVector_NetQuantize10 RuptureTarget=FVector::ZeroVector;
    UPROPERTY() float RuptureTime=0;
    UPROPERTY() float RuptureWindow=0;
    UPROPERTY() float BrokenTime=0;
    UPROPERTY() uint8 RupturePhase=0;
    UPROPERTY() uint8 Resolve=0;
    UPROPERTY() uint8 MaxResolve=0;
    int32 LastRupture=0;
    float RuptureTail=0;
    TArray<TWeakObjectPtr<AVMPilot>> RuptureHits;
    UPROPERTY() FVector_NetQuantize10 CrownPoint=FVector::ZeroVector;
    float CrownRest=1.1f,CrownHaste=0;
    UPROPERTY() bool CrownRepeat=false;
    UPROPERTY() int32 AidTarget=INDEX_NONE;
    UPROPERTY() int32 AidGeneration=0;
    UPROPERTY() bool Boss=false;
    UPROPERTY() float HP=0;
    UPROPERTY() float MaxHP=0;
    UPROPERTY() float Shield=0;
    UPROPERTY() float MaxShield=0;
    UPROPERTY() float Attack=0;
    // Authoritative animation rate for the late-dodge cue, including haste and slow.
    UPROPERTY() float AttackRate=0;
    UPROPERTY() float Flinch=0;
    UPROPERTY() float Speed=0;
    UPROPERTY() FVector_NetQuantize10 Target=FVector::ZeroVector;
    UPROPERTY() FVector_NetQuantize10 Source=FVector::ZeroVector;
    UPROPERTY() float Arrival=0;
    UPROPERTY() int32 Pattern=0;
    UPROPERTY() int32 Spent=0;
    // Cover tops are separate from the continuous terrain. The host moves
    // the hit volume through the same arc the puppets show.
    UPROPERTY() int32 Perch=INDEX_NONE;
    UPROPERTY() float VaultRise=0;
    int32 Landing=INDEX_NONE;
    float JumpRetry=0;
    bool Vaulting() const {return VaultRise>0;}
    void Interrupt()
    {
        if(CrownCast>0){CrownCast=0;CrownRepeat=false;CrownRest=5.f;}
        if(Vaulting() && Attack>.27f){Spent|=1;return;} // Complete the flight without hitting.
        VaultRise=0;
        Attack=0;
    }
    UPROPERTY() int32 Reinforcement=0;
    // The host owns status timers. Peers only need their visible elements.
    UPROPERTY() uint8 ElementMarks=0;
    // The target carries the setup, so a different pilot can finish it.
    // Only changes of element and new windows need replication.
    UPROPERTY() int32 Primer=INDEX_NONE;
    UPROPERTY() float PrimeUntil=0;
    float ReactAfter=0;
    TWeakObjectPtr<AVMPilot> PrimedBy;
    TWeakObjectPtr<AVMPilot> Instigator;
    float Wait=0, Slow=0, Burn=0, PathTime=0, Freeze=0;
    // Host-only countdown. Refreshing a status never delays its next pulse.
    float BurnTick=0,BurnDamage=3;
    float RootTime=0, ControlLock=0;
    // Host integrates a short push along walkable ground. Peers receive Pos.
    FVector RecoilTravel=FVector::ZeroVector;
    float Duration=1;
    int32 Sequence=0, LastPhase=0;
    int32 Phase() const {return !Boss || HP>MaxHP*.67f ? 0 : HP>MaxHP*.34f ? 1 : 2;}
    FVMStrikes Strikes(const FVMLevel* Level=nullptr) const;
    const TCHAR* SkillName() const;
    FString Name(int32 World) const;
    FVector Goal=FVector::ZeroVector;
    float Size() const {return Boss?1.55f:1.f;}
    float Range() const {return (Type==0?145:Type==1?255:2300)*Size();}
};
struct FVMPuppet
{
    int32 Reinforcement=0;
    TWeakObjectPtr<AActor> Actor;
    FVMCreature Model;
    TSharedPtr<VMCrown::FVisual> CrownArt;
    TWeakObjectPtr<UProceduralMeshComponent> Gate;
    TWeakObjectPtr<UProceduralMeshComponent> Orbs[5];
};
struct FVMEffect
{
    TWeakObjectPtr<AActor> Actor;
    float Life=0,Time=0;
    bool Radial=false;
    FVector TrailEnd=FVector::ZeroVector;
};
struct FVMThrown
{
    TWeakObjectPtr<AVMPilot> Pilot;
    TWeakObjectPtr<AActor> Visual;
    TWeakObjectPtr<UProceduralMeshComponent> Wake;
    FVector At=FVector::ZeroVector, Velocity=FVector::ZeroVector;
    float Age=-.265f, Gravity=0, Duration=0, Fuse=0, Factor=1;
    FVMRoll Roll;
    int32 Type=0, Room=0, Bounces=0;
    bool Resting=false;
    FVector Normal=FVector::UpVector;
};
struct FVMOffer {int32 Gun,Mod,Tier;};
UCLASS()
class AVMMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AVMMode();
    virtual FString PreLoginCheck(const FString& Options) const;
    virtual void PreLogin(const FString& Options,const FString& Address,const FUniqueNetIdRepl& UniqueId,FString& ErrorMessage) override;
    virtual APlayerController* Login(UPlayer* NewPlayer,ENetRole InRemoteRole,const FString& Portal,const FString& Options,const FUniqueNetIdRepl& UniqueId,FString& ErrorMessage) override;
    virtual void RestartPlayer(AController* Player) override;
    virtual void Logout(AController* Exiting) override;
private:
    TSet<TWeakObjectPtr<AController>> Guests;
};

UCLASS()
class AVMState : public AGameStateBase
{
    GENERATED_BODY()
public:
    AVMState();
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    FVMLobby Lobby;
    virtual void Tick(float Dt) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;

    UPROPERTY(Replicated) FVMRun Run;
    UPROPERTY(Replicated) double GateCloses=0;
    UPROPERTY(Replicated) TArray<FVMDrop> Drops;
    TMap<int32,TWeakObjectPtr<AActor>> FieldModels;
    int32 DropId=0;
    void FieldTick();
    void AddDrop(FVMDrop D,FVector At);
    void DiscardGun(AVMPilot* P);
    void TryDrop(AVMPilot* P,int32 Id);
    void RollDrop(FVMFoe& F);
    bool MatchCrew(TArray<int32>& Indices) const;
    void Snapshot();
    void Resume(const TArray<int32>* ApprovedSlots=nullptr);
    void SecureWorld();
    TSharedPtr<VMImpact::FPool> ImpactPool;
    TSharedPtr<FVMTraitEffects> TraitEffects;
    TSharedPtr<struct FVMLinkEffects> LinkEffects;
    TSharedPtr<struct FVMRedlineEffects> RedlineEffects;
    UFUNCTION(NetMulticast,Unreliable) void RedlineBurst(AVMPilot* Shooter,int32 Room,uint8 Id,
        FVector_NetQuantize10 From,FVector_NetQuantize10 At,const TArray<FVector>& Targets);
    UPROPERTY() TArray<TObjectPtr<USoundWave>> LinkSounds;
    UFUNCTION(NetMulticast,Unreliable) void LinkImpact(AVMPilot* Shooter,int32 Room,uint8 Element,FVector_NetQuantize10 At,FVector_NetQuantize10 End);
    TSharedPtr<VMBlade::FPool> BladeFX;
    UFUNCTION(NetMulticast,Reliable) void BladeBurst(int32 Room,AVMPilot* Pilot,int32 Blade,bool Parry,bool Art,
        FVector_NetQuantize10 From,FVector_NetQuantize10 At,const TArray<FVector>& Targets);
    UFUNCTION(NetMulticast,Reliable) void CoreBurst(int32 Room,int32 Id,FVector_NetQuantize10 Crystal,
        FVector_NetQuantize10 At,float Radius,const TArray<FVector>& Targets);
    UFUNCTION(NetMulticast,Unreliable) void WeaponPulse(AVMPilot* Shooter,int32 Room,uint8 Gun,FVector_NetQuantize10 At,FVector_NetQuantize10 End);
    TSharedPtr<VMScore::FPlayer> Score;
    TSharedPtr<VMObjective::FVisual> ObjectiveView;
    TSharedPtr<VMArena::FVisual> ArenaView;
    TSharedPtr<VMRupture::FVisual> RuptureView;
    TSharedPtr<VMEvade::FView> EvadeView;
    UPROPERTY() TArray<TObjectPtr<USoundWave>> EvadeSounds;
    UFUNCTION(NetMulticast,Reliable) void CounterFX(int32 Room,AVMPilot* Pilot,int32 Op,
        FVector_NetQuantize10 Start,FVector_NetQuantize10 End,FVector_NetQuantize10 Attack);
    TSharedPtr<VMMastery::FView> MasteryView;
    UPROPERTY() TArray<TObjectPtr<USoundWave>> MasterySounds;
    UFUNCTION(NetMulticast,Reliable) void MasteryBurst(int32 Room,AVMPilot* Pilot,int32 Path,int32 Rank,
        FVector_NetQuantize10 From,FVector_NetQuantize10 At,const TArray<FVector>& Targets);
    TSharedPtr<VMAwaken::FVisual> AwakeView;
    UPROPERTY() TArray<TObjectPtr<USoundWave>> AwakeSounds;
    UFUNCTION(NetMulticast,Unreliable) void AwakeBurst(int32 Room,AVMPilot* Pilot,int32 Id,
        FVector_NetQuantize10 From,FVector_NetQuantize10 At,const TArray<FVector>& Targets);
    UFUNCTION(NetMulticast,Unreliable) void Trail(AVMPilot* Shooter,uint8 Element,int32 Room,const TArray<FVMContact>& Contacts);
    UPROPERTY(Replicated) TArray<FVMFoe> Foes;
    UPROPERTY(Replicated) TArray<FVMDebrief> History;
    void RecordDebrief(bool Win,bool Pushing);
    UPROPERTY() TObjectPtr<UVMProfile> Profile;
    UPROPERTY() TArray<TObjectPtr<USoundWave>> Audio;
    UPROPERTY() TArray<TObjectPtr<USoundWave>> ComboSounds;
    UPROPERTY() TArray<TObjectPtr<USoundWave>> ReactionSounds;
    UPROPERTY() TArray<TObjectPtr<USoundWave>> FollowSounds;
    UPROPERTY() TArray<TObjectPtr<USoundWave>> CrownSounds;
    UPROPERTY() TArray<TObjectPtr<USoundWave>> RuptureSounds;
    UPROPERTY() TArray<TObjectPtr<USoundWave>> FieldSounds;
    TSharedPtr<VMFieldAudio::FMixer> FieldMixer;
    FVMLevel Level;
    TSharedPtr<struct FVMRoomMesh> RoomMesh;
    TWeakObjectPtr<AActor> Arena,Props,Lighting;
    TArray<FVMPuppet> Puppets;
    TArray<FVMEffect> Effects;
    TArray<VMAbility::FMarker> Markers;
    int32 AbilityEvents=0,AbilityMask=0;
    UFUNCTION(NetMulticast,Reliable) void AbilityCast(AVMPilot* Pilot,int32 Id,FVector_NetQuantize10 Target,int32 Room);
    UFUNCTION(NetMulticast,Reliable) void AbilityImpact(AVMPilot* Pilot,int32 Id,FVector_NetQuantize10 Point,float Radius,int32 Room,FVector_NetQuantizeNormal Normal);
    TArray<FVMThrown> Thrown;
    UFUNCTION(NetMulticast,Reliable) void Toss(AVMPilot* Pilot,FVector_NetQuantize10 A,FVector_NetQuantize10 B,int32 Type,int32 Room);
    void Flight(float Dt);
    int32 Seen=-1,Displayed=-1;
    TSharedPtr<struct FVMVaultView> VaultView;
    TSharedPtr<struct FVMJunctionView> JunctionView;
    TSharedPtr<struct FVMConversionView> ConversionView;
    UFUNCTION(NetMulticast,Unreliable) void ConversionFX(AVMPilot* Pilot,int32 Mode,FVector_NetQuantize10 From,FVector_NetQuantize10 To,int32 Room,bool Hit,int32 Index,bool Weak);
    UFUNCTION(NetMulticast,Unreliable) void EchoFX(AVMPilot* OwnerPilot,int32 Id,FVector_NetQuantize10 At,int32 Serial);
    float RunClock=0,WaveClock=0,AmbientClock=0;
    float FightAge=0,LastPose=0;
    int32 Pending=0,SpawnIndex=0;
    int32 OpeningBudget=0;
    FRandomStream Dice;
    bool Test=false;
    TArray<AVMPilot*> Team() const;
    void SetRoom(int32 Leg,int32 Route,bool NewCheckpoint=true);
    void Place(AVMPilot* P,int32 Index);
    void EnterBase();
    void Launch(int32 World,bool bResume,bool Replace=false);
    FString SaveNotice;
    bool Save(bool bSnapshot);
    void Finish(bool Win,bool Pushing=false);
    void Rebuild();
    void RefreshProps();
    void Light();
    void Simulate(float Dt);
    void Visuals(float Dt);
    void SpawnFoe(bool Boss);
    void Grant();
    void DamageFoe(int32 Index,float Amount,int32 SourceElement,AVMPilot* P,bool Critical=false,bool Periodic=false);
    void Burst(FVector Point,float Radius,float Damage,int32 Element,AVMPilot* P,bool Pull=false,bool Quiet=false,const FVMRoll& Roll=FVMRoll());
    FVMOffer Offer(int32 Slot) const;
    FVector Waypoint(FVector From,FVector End,float Clearance=53.f) const;
    bool Clear(FVector A,FVector B,float Margin=0) const;
    float Trace(FVector A,FVector D,float Range,FVector* OutNormal=nullptr) const;
    void Sound(int32 Id,float Volume=1,float Pitch=1);
    UFUNCTION(NetMulticast,Unreliable) void FX(FVector_NetQuantize10 A,FVector_NetQuantize10 B,int32 Tint,float Radius,int32 Cue);
    UFUNCTION(NetMulticast,Unreliable) void SurgeFX(AVMPilot* Pilot,int32 Id,FVector_NetQuantize10 From,FVector_NetQuantize10 To,int32 Room,bool Evolved);
    UFUNCTION(NetMulticast,Reliable) void ComboFX(AVMPilot* Pilot,int32 Pair,FVector_NetQuantize10 At,int32 Room);
    UFUNCTION(NetMulticast,Unreliable) void ReactionFX(AVMPilot* Pilot,AVMPilot* Partner,int32 Kind,FVector_NetQuantize10 At,int32 Room);
    float ReactionSoundAt=0;
    UFUNCTION(NetMulticast,Reliable) void RuptureCue(int32 Room,uint8 Event);
    UFUNCTION(NetMulticast,Reliable) void CrownFX(int32 Id,int32 Event,FVector_NetQuantize10 At,AVMPilot* Pilot,int32 Room);
    UFUNCTION(NetMulticast,Reliable) void FollowFX(AVMPilot* Pilot,int32 Id,FVector_NetQuantize10 At,int32 Room,int32 Choice,int32 Rank);
    void Verify(float Dt);
};

// Only the owner needs the countdown. Keep absolute server times so it replicates
// once on each action and never enters the profile or expedition checkpoint.
USTRUCT()
struct FVMCombo
{
    GENERATED_BODY()
    UPROPERTY() int32 Room=INDEX_NONE;
    UPROPERTY() int32 Need=INDEX_NONE;
    UPROPERTY() float Until=0;
    UPROPERTY() int32 Last=INDEX_NONE;
    UPROPERTY() float ReadyAt=0;
};

USTRUCT()
struct FVMFollow
{
    GENERATED_BODY()
    UPROPERTY() int32 Id=INDEX_NONE;
    UPROPERTY() int32 Room=INDEX_NONE;
    UPROPERTY() float Until=0;
};

UCLASS()
class AVMPilot : public ACharacter
{
    GENERATED_BODY()
public:
    AVMPilot(const FObjectInitializer& Initializer);
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void BeginPlay() override;
    virtual void Tick(float Dt) override;
    virtual void Landed(const FHitResult& Hit) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> Eye;
    UPROPERTY(Replicated) FVMKit Kit;
    UPROPERTY(Replicated) FVMCombo Combo;
    UPROPERTY(Replicated) FVMFollow Follow;
    UPROPERTY(Replicated) float CrownUntil=0;
    int32 CrownReceipt=INDEX_NONE,CrownSerial=INDEX_NONE;
    float CrownFlash=0;
    int32 FollowReceipt=INDEX_NONE,FollowRoom=INDEX_NONE;
    int32 FollowChoice=0,FollowRank=0;
    float FollowFlash=0;
    // Cosmetic feedback is local and never part of a save or loadout.
    int32 LastReaction=INDEX_NONE,ReactionRoom=INDEX_NONE;
    float ReactionNoticeUntil=0;
    bool SharedReaction=false;
    float NextReaction=0;
#if !UE_BUILD_SHIPPING
    int32 ComboBursts=0;
    int32 ReactionBursts=0;
    int32 FollowBursts=0;
    int32 CrownBursts=0;
#endif
    // Combat-only state. A pending pair belongs to one pilot, room and spawn.
    UPROPERTY(Replicated) int32 PrimeFoe=INDEX_NONE;
    UPROPERTY(Replicated) float PrimeTime=0;
    UPROPERTY(Replicated) bool PrimeWeak=false;
    int32 PrimeSpawn=0,PrimeGun=INDEX_NONE;
    struct FAftershock
    {
        int32 Foe,Spawn;
        float Delay,Power;
        bool Weak;
    };
    TArray<FAftershock,TInlineAllocator<8>> Aftershocks;
    UPROPERTY(Replicated) int32 Cargo=INDEX_NONE;
    // Pending votes belong to this pilot in this room only. The final
    // majority choice is saved on the run, never an individual vote.
    UPROPERTY(Replicated) int32 JunctionBallot=0;
    UPROPERTY(Replicated) int32 GateBallot=0;
    UPROPERTY(Replicated) int32 GateEcho=INDEX_NONE;
    int32 GatePick=0;
    UFUNCTION(Server,Reliable) void GateVote(int32 Serial,int32 Route,int32 Trial);
    UPROPERTY(Replicated) float Reload=0;
    UPROPERTY(Replicated) float Grenade=0;
    // The support hand is busy only for the throw. The ability cooldown can
    // be reduced by perks or outlive the equipped payload after a pickup.
    UPROPERTY(Replicated) float ThrowTime=0;
    float ThrowPhase() const {return ThrowTime>0?1.f-ThrowTime/.55f:0.f;}
    UPROPERTY(Replicated) float AwakeTime=0;
    float AwakeFlash=0;
    int32 AwakeLast=INDEX_NONE;
    UPROPERTY(Replicated) float Skill=0;
    UPROPERTY(Replicated) float TacticalTime=0;
    UPROPERTY(Replicated) int32 CastPower=0;
    float TacticalPhase() const {return TacticalTime>0?1.f-TacticalTime/.65f:0.f;}
    int32 ActivePower() const {return ThrowTime>0?CastPower:Kit.Power;}
    bool Casting() const {return ThrowTime>0 || TacticalTime>0;}
    int32 PendingSpell=INDEX_NONE,PendingRoom=0;
    FVector SpellPoint=FVector::ZeroVector;
    float SpellFactor=1;
    FVMRoll SpellRoll;
    void ReleaseSpell();
    void UpdateCues();
    int32 LastCueRoom=-1,LastCuePower=-1,LastCueOp=-1;
    float PreviousCooldown=0,PreviousSkill=0;
    int32 CueId=INDEX_NONE;
    float CueTime=0;
    FVector CuePoint=FVector::ZeroVector;
    UPROPERTY(Replicated) float Buff=0;
    UPROPERTY(Replicated) float Guard=0;
    UPROPERTY(Replicated) float Energy=1;
    UPROPERTY(Replicated) float DashCooldown=0;
    bool TryDash(float Forward,float Right);
    bool CanDash() const;
    void CancelDash();
    void ResetDash() { CancelDash(); DashCooldown=0; }
    UFUNCTION(Server,Reliable) void RequestDash(uint16 Yaw,int32 Room);
    UFUNCTION(Client,Reliable) void RejectDash(float Remaining,int32 Room);
    UPROPERTY(Replicated) float Revive=0;
    UPROPERTY(Replicated) float Swing=0;
    UPROPERTY(Replicated) bool Sprinting=false;
    UPROPERTY(Replicated) bool Scoped=false;
    UPROPERTY() TObjectPtr<AVMState> State;
    FVector DeploymentPoint=FVector::ZeroVector;
    FVMGun Weapon;
    FVMBody Body;
    TWeakObjectPtr<USceneComponent> Stand;
    int32 StandId=-1;
    float StandSize=1, InspectTime=0, InspectYaw=0;
    bool WasHidden=false;
    void Showcase(float Dt);
    bool SawTitle=false;
    bool IsMelee=false;
    bool StruckSeal=false;
    bool Proc=false;
    TArray<double> LastGrowth;
    VMEvade::FWindow Evade;
    float EvadeFlash=0;
    int32 EvadeId=INDEX_NONE;
    TArray<float> LastMastery;
    float MasteryFlash=0;
    int32 MasteryLast=INDEX_NONE;
    TArray<double> EchoTimers;
    TArray<double> EchoFeedback;
    int32 EchoRoom=INDEX_NONE;
    bool FirstShot=false;
    UPROPERTY(Replicated) float Rush=0;
    FString Participant;
    // Guests bring their local Archive. The expedition itself stays on the host.
    FVMRun Personal;
    UPROPERTY() TObjectPtr<UVMProfile> LocalArchive;
    int32 PersonalCoat=0;
    float FeatTime=0;
    FVMRun& Progress();
    const FVMRun& Progress() const;
    FVMRun ViewRun() const;
    int32 SelectedCoat() const;
    void JoinWithArchive();
    void SyncArchive();
    UFUNCTION(Client,Reliable) void ReceiveArchive(const FVMRun& Access,int32 Coat);
    // Host only. The saved slots shown when opening the confirmation page.
    TArray<int32> ReviewedSlots;
    UFUNCTION(Server,Reliable) void Identify(const FString& Id,const FVMRun& Access,int32 Coat);
    bool EquipFinish(int32 Id);
    TArray<FKey> Binds=VM::Defaults();
    TArray<FKey> PadBinds=VM::PadDefaults();
    FVMInputModes Modes;
    bool PadActive=false,HighContrast=false,WaitNeutral=false;
    float HudScale=1.f,StickRate=180.f,StickRepeat=0.f;
    int32 StickDirection=0,PadChange=0;
    int32 Rebinding=-1,SwapWith=-1,FromPage=VM::None;
    int32 BindAction(int32 Row) const {return Panel==1?Row+VM::JumpKey:Row;}
    void LoadControls();
    void SaveKeys();
    void ClearBinding(int32 Action);
    bool ReadBind(APlayerController* PC);
    FString KeyLabel(int32 I,bool Pad) const;
    FString Button(int I) const;
    bool ActionHeld(APlayerController* PC,int32 I) const;
    int32 NearestDrop() const;
    void Buy(int32 P,int32 Slot);
    int32 PageTabs() const;

    int32 Rendered=-1,Screen=VM::None,Selected=0,Panel=0,LastRoom=-1,LastStage=-1;
    float Aim=0,RunAlpha=0,Land=0,Kick=0,Stride=0;
    VMHandling::FRecoil Recoil;
    VMHandling::FSpread HipSpread;
    float ConeDegrees(bool Aimed) const;
    void RecoilShot();
    float FireTimer=0,LocalDelay=0,JumpBuffer=0,Grace=0;
    int32 ReloadGun=-1,NextCue=0;
    float CuePhase=0,ReloadRetry=0;
    void ReloadAudio();
    int32 First=0;
    TArray<FVMLevel> RoutePreviews;
    int32 MapSerial=INDEX_NONE;
    FVMMenuPointer MenuPointer;
    FString Invite;
    int32 LobbyOrigin=VM::Title;
    float Sens=.10f,ADSSens=1.f,Volume=.72f,Music=.55f,FOV=95,Shake=1;
    int32 VolumeDirection=0;
    float VolumeRepeat=0;
    float Harm=0,HitMark=0,MessageTime=0,ShownDamage=0;
    // Local readout. No progress or gameplay logic depends on cosmetic FX.
    int32 SurgeFlash=INDEX_NONE,SurgeRoom=INDEX_NONE;
    double SurgeUntil=0;
    bool SurgeLinked=false;
    bool Crit=false,Auto=false,WantsSprint=false,WantsScope=false,WasDown=false,BlockTrigger=false;
    float EyeHeightSmooth=68,Moving=0,Lean=0,LandingSpeed=0,LandingAge=1,SprintDelay=0;
    bool HeldTrigger=false;
    void UpdateEyeHeight(float Dt);
    FString Notice;
    TWeakObjectPtr<AVMPilot> Rescue;
    void ReadInput(float Dt,APlayerController* PC);
    void View(float Dt,float DX,float DY);
    void Motion(float Dt,bool Running,bool Aiming);
    void Drive(float Dt);
    void Menu(int32 Id);
    void Choose(int32 Slot);
    int32 Count() const;
    int32 Focus() const;
    void Interact();
    bool Near(int32 I) const;
    void Wound(float Damage,const FVMThreat& Threat=FVMThreat());
    EVMSource DamageSource=EVMSource::Effects;
    TArray<FVMWoundEntry> RecentHits;
    UPROPERTY(Replicated) TArray<FVMWoundEntry> LastStand;
    void Shoot(FVector D);
    void UseSkill(int32 Which,FVector D);
    void CastTactical(FVector AimDirection);
    bool FocusedShot() const {return Kit.Op==11 && Buff>0 && Scoped;}

    FVector Origin() const;
    UFUNCTION(Server,Reliable) void Act(int32 Action,int32 Value,FVector_NetQuantizeNormal Dir);
    UFUNCTION(Server,Reliable) void Stance(bool Fast,bool Ads);
    UFUNCTION(Client,Reliable) void Tell(const FString& Text,int32 Cue);
    UPROPERTY(Replicated) FVMWeaponProgress TraitProgress;
    UPROPERTY(ReplicatedUsing=OnRep_LinkCharge) FVMLinkCharge LinkCharge;
    UFUNCTION() void OnRep_LinkCharge(const FVMLinkCharge& Previous);
    int32 LinkBursts=0;
    UPROPERTY(Replicated) FVMRedlineState RedlineState;
    int32 RedlineBursts=0,RedlineDamage=0,RedlineAbsorbed=0;
    UPROPERTY(Replicated) FVMCore OrdnanceCore;
    TSharedPtr<FVMCoreVisual> CoreVisual;
    float CoreLeft=0;
    uint32 CoreSequence=0;
    UPROPERTY(Replicated) int32 BladeHits=0;
    float ParryLeft=0,ParryFlash=0,ArtFlash=0;
    FVector ParryDir=FVector::ZeroVector;
    int32 LastBlade=INDEX_NONE;
    int32 RangeParries=0,RangeArts=0;
    float RangeCast=0;
    int32 RangeCores=0;
    int32 TraitTarget=INDEX_NONE,TraitGeneration=0,TraitPulses=0,TraitFlashGun=INDEX_NONE;
    float TraitFlash=0;
    bool RangeTraits=true;
    VMHit::FQueue HitQueue;
    TArray<VMHit::FNumber> HitNumbers;
    // The range sums unrounded damage, so a whole volley and its counter agree.
    double RangeDamage=0;
    void Confirm(float Amount,bool Critical,bool Kill);
    UFUNCTION(Client,Unreliable) void ConfirmHits(int32 Room,const TArray<FVMHitReceipt>& Batch);
    UFUNCTION(Client,Reliable) void FaceStart();
    UFUNCTION(Client,Reliable) void Show(int32 Page);
};

UCLASS()
class AVMHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
};
