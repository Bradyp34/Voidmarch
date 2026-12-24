#include "VMWeaponTrait.h"
#include "VMGame.h"
#include "VMRange.h"
#include "VMWeaponTraitFX.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace VMWeaponTrait
{
namespace
{
constexpr FInfo Make(const TCHAR* Name,const TCHAR* Rule,int32 Need,EEffect Effect,ETrigger Trigger,
    int32 Element,float Damage,float Radius,int32 Limit,float Control=0)
{
    return {Name,Rule,Need,VM::Tints[Element],Effect,Trigger,Element,Damage,Radius,Limit,Control};
}

// Same index as the gun catalogue. Every value in the player-facing rule is
// the base value, before the target's shield, armor and elemental modifiers.
constexpr FInfo Library[]={
    Make(TEXT("Shockwave"),TEXT("5 hits blast nearby enemies for 65 damage."),
        5,EEffect::Burst,ETrigger::Any,VM::Kinetic,65,300,4),
    Make(TEXT("Backdraft"),TEXT("Land 2 hits within 9 m to blast foes for 90 fire damage."),
        2,EEffect::Burst,ETrigger::Close,VM::Heat,90,355,4),
    Make(TEXT("Lightning rod"),TEXT("Eye shots deal 90 damage to 2 other enemies."),
        1,EEffect::Chain,ETrigger::Eye,VM::Shock,90,825,2),
    Make(TEXT("Briar"),TEXT("4 hits on one foe pin it for 1.5 s and deal 50 damage."),
        4,EEffect::Pin,ETrigger::Focus,VM::Toxic,50,0,1,1.5f),
    Make(TEXT("Singularity"),TEXT("8 hits on one enemy pull its neighbors in for 45 damage."),
        8,EEffect::Pull,ETrigger::Focus,VM::Void,45,560,5,320),
    Make(TEXT("Blast door"),TEXT("2 direct hits push enemies away and deal 100 fire damage."),
        2,EEffect::Shove,ETrigger::Any,VM::Heat,100,470,5,310),
    Make(TEXT("Live wire"),TEXT("Land 2 hip-fire hits to shock 3 other foes for 85 damage."),
        2,EEffect::Chain,ETrigger::Hip,VM::Shock,85,675,3),
    Make(TEXT("Deep freeze"),TEXT("2 aimed hits freeze the target for 1.6 s."),
        2,EEffect::Freeze,ETrigger::Aimed,VM::Cold,0,0,1,1.6f),
    Make(TEXT("Cold front"),TEXT("Land 5 hits while moving to freeze nearby foes for 1 s."),
        5,EEffect::Freeze,ETrigger::Moving,VM::Cold,0,335,4,1),
    Make(TEXT("Gravity hook"),TEXT("Hits at 10 m or more pull enemies in for 55 damage."),
        1,EEffect::Pull,ETrigger::Far,VM::Void,55,520,4,370),
    Make(TEXT("Ice breaker"),TEXT("2 hits within 9 m freeze the group for 1.5 s."),
        2,EEffect::Freeze,ETrigger::Close,VM::Cold,0,300,4,1.5f),
    Make(TEXT("Bog trap"),TEXT("2 hits pin nearby foes for 1 s and deal 55 toxin damage."),
        2,EEffect::Pin,ETrigger::Any,VM::Toxic,55,325,4,1),
    Make(TEXT("Crossfire"),TEXT("Switch targets with each of 3 hits for 100 extra damage."),
        3,EEffect::Strike,ETrigger::Switch,VM::Void,100,0,1),
    Make(TEXT("Second wind"),TEXT("2 eye shots restore 4 rounds and reset your dash."),
        2,EEffect::Supply,ETrigger::Eye,VM::Shock,0,0,0),
    Make(TEXT("Relay arc"),TEXT("Land 6 hits to shock 3 other foes for 60 damage."),
        6,EEffect::Chain,ETrigger::Any,VM::Shock,60,730,3),
    Make(TEXT("Undertow"),TEXT("Land 4 hip-fire hits to pull foes in for 50 damage."),
        4,EEffect::Pull,ETrigger::Hip,VM::Void,50,415,4,215),
    Make(TEXT("Skyfall"),TEXT("Land a hit midair to blast foes for 110 shock damage."),
        1,EEffect::Burst,ETrigger::Air,VM::Shock,110,385,4),
    Make(TEXT("Permafrost"),TEXT("4 aimed hits pin nearby enemies in place for 1.4 s."),
        4,EEffect::Pin,ETrigger::Aimed,VM::Cold,0,415,5,1.4f),
    Make(TEXT("Pile driver"),TEXT("10 hits on one enemy push it back and deal 160 damage."),
        10,EEffect::Shove,ETrigger::Focus,VM::Kinetic,160,0,1,275),
    Make(TEXT("Adrenaline"),TEXT("6 hits within 9 m give 6 rounds and cut dash cooldown 1 s."),
        6,EEffect::Supply,ETrigger::Close,VM::Toxic,0,0,0),
    Make(TEXT("Nightshade"),TEXT("2 eye shots deal 75 toxin damage to 3 other enemies."),
        2,EEffect::Chain,ETrigger::Eye,VM::Toxic,75,740,3),
    Make(TEXT("Hot streak"),TEXT("4 moving hits add 3 rounds and cut ability cooldown 2 s."),
        4,EEffect::Supply,ETrigger::Moving,VM::Heat,0,0,0),
    Make(TEXT("Fault breaker"),TEXT("Hits within 9 m push enemies back and deal 65 damage."),
        1,EEffect::Shove,ETrigger::Close,VM::Kinetic,65,370,4,355),
    Make(TEXT("Thunderbolt"),TEXT("2 hits at 10 m or more deal 250 extra shock damage."),
        2,EEffect::Strike,ETrigger::Far,VM::Shock,250,0,1)
};
static_assert(UE_ARRAY_COUNT(Library)==UE_ARRAY_COUNT(VM::Guns));
bool Valid(int32 Id){return uint32(Id)<UE_ARRAY_COUNT(Library);}

FVector Center(const FVMFoe& F)
{
    return F.Pos+FVector(0,0,(F.Type==0?42:100)*F.Size());
}

bool Counts(const FInfo& Def,AVMPilot& P,const FVMFoe& F,int32 Target,bool Eye)
{
    const double Distance=FVector::DistSquared2D(P.GetActorLocation(),F.Pos);
    const bool Same=P.TraitTarget==Target && P.TraitGeneration==F.Reinforcement;
    switch(Def.Trigger)
    {
    case ETrigger::Eye: return Eye;
    case ETrigger::Close: return Distance<=900.*900.;
    case ETrigger::Far: return Distance>=1000.*1000.;
    case ETrigger::Aimed: return P.Scoped;
    case ETrigger::Hip: return !P.Scoped;
    case ETrigger::Air: return P.GetCharacterMovement()->IsFalling();
    case ETrigger::Moving: return P.GetVelocity().SizeSquared2D()>25.*25.;
    // A new streak always starts with this hit. Firing into empty space
    // doesn't change the last target, and recycled spawn slots start fresh.
    case ETrigger::Focus: if(!Same) P.TraitProgress.Hits=0; break;
    case ETrigger::Switch: if(Same) P.TraitProgress.Hits=0; break;
    default: break;
    }
    return true;
}

void Supply(AVMPilot& P)
{
    const int32 Gun=P.Kit.Gun;
    const int32 Rounds=Gun==13?4:Gun==19?6:3;
    P.Kit.Ammo=FMath::Min(P.Kit.MaxAmmo(),P.Kit.Ammo+Rounds);
    if(Gun==13) P.DashCooldown=0;
    else if(Gun==19) P.DashCooldown=FMath::Max(0.f,P.DashCooldown-1.f);
    else P.Skill=FMath::Max(0.f,P.Skill-2.f);
}

void Control(FVMFoe& F,const FInfo& Def,FVector At,FVector Origin)
{
    if(Def.Effect==EEffect::Pull || Def.Effect==EEffect::Shove)
    {
        if(F.Boss) return;
        // Push away from the shooter. Pull stops at the point of impact
        // instead of throwing the cluster through its center.
        FVector Delta=F.Pos-Origin;
        if(Def.Effect==EEffect::Pull)
        {
            Delta=At-F.Pos;
            if(Delta.SizeSquared2D()<1) return;
        }
        const double Travel=Def.Effect==EEffect::Shove?double(Def.Control):
            FMath::Min(double(Def.Control),Delta.Size2D());
        F.RecoilTravel=Delta.GetSafeNormal2D()*Travel;
    }
    if((Def.Effect!=EEffect::Freeze && Def.Effect!=EEffect::Pin) || F.ControlLock>0) return;
    const float Duration=Def.Control*(F.Boss?.25f:1.f);
    float& Timer=Def.Effect==EEffect::Freeze?F.Freeze:F.RootTime;
    Timer=FMath::Max(Timer,Duration);
    F.ControlLock=Duration+(F.Boss?6.f:2.5f);
    if(Def.Effect==EEffect::Freeze) F.Interrupt();
}

void Activate(AVMPilot& P,int32 Target,const FInfo& Def)
{
    AVMState& S=*P.State;
    const FVector At=Center(S.Foes[Target]);
    FVector End=At;
    if(Def.Effect==EEffect::Supply) Supply(P);
    else
    {
        // Pick the closest visible bodies. A lethal primary hit can still
        // start a wave, but a chain never jumps back to the original foe.
        TArray<int32,TInlineAllocator<5>> Chosen;
        for(int32 I=0;I<S.Foes.Num();++I)
        {
            const auto& F=S.Foes[I];
            if(F.HP<=0 || (I==Target && Def.Effect==EEffect::Chain)) continue;
            if(I!=Target && (Def.Radius<=0 || FVector::DistSquared(Center(F),At)>FMath::Square(Def.Radius) ||
                !S.Clear(At,Center(F)))) continue;
            const double Dist=FVector::DistSquared(Center(F),At);
            int32 Slot=0;
            while(Slot<Chosen.Num() && FVector::DistSquared(Center(S.Foes[Chosen[Slot]]),At)<=Dist) ++Slot;
            if(Slot>=Def.Limit) continue;
            if(Chosen.Num()==Def.Limit) Chosen.Pop(EAllowShrinking::No);
            Chosen.Insert(I,Slot);
        }
        if(Chosen.Num() && Def.Effect==EEffect::Chain) End=Center(S.Foes[Chosen[0]]);
        TGuardValue<EVMSource> SourceScope(P.DamageSource,EVMSource::Trait);
        TGuardValue<bool> Secondary(P.Proc,true),Blade(P.IsMelee,false);
        for(int32 I:Chosen)
        {
            auto& F=S.Foes[I];
            if(F.HP<=0) continue;
            Control(F,Def,At,P.Origin());
            if(Def.Damage>0) S.DamageFoe(I,Def.Damage,Def.Element,&P);
        }
    }
    S.WeaponPulse(&P,S.Run.Serial,uint8(P.Kit.Gun),At,End);
}
}

const FInfo& Info(int32 Gun) {return Library[Valid(Gun)?Gun:0];}
bool Practice(const AVMPilot& P){return P.State && VMRange::Active(*P.State) && P.RangeTraits && !VMCore::Practice(*P.State) && !VMBlade::Practice(*P.State);}
bool Enabled(const AVMPilot& P)
{
#if !UE_BUILD_SHIPPING
    static const bool Plain=FParse::Param(FCommandLine::Get(),TEXT("VMTraitPilot")) &&
        FParse::Param(FCommandLine::Get(),TEXT("VMPlainPilot"));
    if(Plain && P.State && P.State->Test && P.GetNetMode()==NM_Standalone) return false;
#endif
    return P.State && Valid(P.Kit.Gun) && (VMRange::Active(*P.State)?Practice(P):P.Kit.GunRoll.Level>0);
}

int32 Hits(const AVMPilot& P)
{
    return Enabled(P) && P.TraitProgress.Room==P.State->Run.Serial && P.TraitProgress.Gun==P.Kit.Gun?
        P.TraitProgress.Hits:0;
}
float Flash(const AVMPilot& P)
{
    return Enabled(P) && P.TraitFlashGun==P.Kit.Gun?FMath::Clamp(P.TraitFlash/.68f,0.f,1.f):0.f;
}
void Reset(AVMPilot& P)
{
    P.TraitProgress={};
    P.TraitTarget=P.TraitFlashGun=INDEX_NONE;
    P.TraitGeneration=0;
    P.TraitFlash=0;
}
void Tick(AVMPilot& P,float Dt)
{
    P.TraitFlash=FMath::Max(0.f,P.TraitFlash-Dt);
    if(!P.HasAuthority() || (P.TraitProgress.Room==INDEX_NONE && P.TraitFlash<=0)) return;
    if(!Enabled(P) || P.State->Run.Stage!=VM::Fight || P.Kit.HP<=0 ||
       P.TraitProgress.Room!=P.State->Run.Serial || P.TraitProgress.Gun!=P.Kit.Gun) Reset(P);
}

void Record(AVMPilot& P,int32 Target,bool Eye)
{
    if(!P.HasAuthority() || P.Proc || P.IsMelee || P.Kit.HP<=0 || !Enabled(P)) return;
    const auto& S=*P.State;
    if(S.Run.Stage!=VM::Fight || !S.Foes.IsValidIndex(Target)) return;
    auto& Q=P.TraitProgress;
    if(Q.Room!=S.Run.Serial || Q.Gun!=P.Kit.Gun)
    {
        Reset(P);
        Q.Room=S.Run.Serial;
        Q.Gun=P.Kit.Gun;
    }
    const auto& F=S.Foes[Target];
    const auto& Def=Info(Q.Gun);
    if(!Counts(Def,P,F,Target,Eye)) return;
    P.TraitTarget=Target;
    P.TraitGeneration=F.Reinforcement;
    if(++Q.Hits<Def.Need) return;
    Q.Hits=0;
    P.TraitTarget=INDEX_NONE;
    if(!VMRange::Active(S)) ++P.Kit.Output.Activations;
    Activate(P,Target,Def);
    P.ForceNetUpdate();
}
}

void AVMState::WeaponPulse_Implementation(AVMPilot* Shooter,int32 Room,uint8 Gun,FVector_NetQuantize10 At,FVector_NetQuantize10 End)
{
    if(Room!=Run.Serial || !IsValid(Shooter) || Gun>=UE_ARRAY_COUNT(VM::Guns)) return;
    ++Shooter->TraitPulses;
    Shooter->TraitFlash=.68f;
    Shooter->TraitFlashGun=Gun;
    VMWeaponTraitFX::Spawn(*this,Gun,At,End);
}
