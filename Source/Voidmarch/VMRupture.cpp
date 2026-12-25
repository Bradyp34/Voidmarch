#include "VMRupture.h"
#include "VMGame.h"
#include "VMFamily.h"
#include "VMPressure.h"
#include "VMObjective.h"
#include "Components/CapsuleComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"

void AVMState::RuptureCue_Implementation(int32 Room,uint8 Event)
{
    if(Room!=Run.Serial || Run.Stage!=VM::Fight || GetNetMode()==NM_DedicatedServer ||
       !RuptureSounds.IsValidIndex(Event) || !RuptureSounds[Event]) return;
    const auto* Listener=Cast<AVMPilot>(UGameplayStatics::GetPlayerPawn(this,0));
    if(Listener && Listener->Volume>0)
        UGameplayStatics::PlaySound2D(this,RuptureSounds[Event],Listener->Volume*(Event==2?.64f:.82f));
}

namespace VMRupture
{
bool Practice(const AVMState& S)
{
#if UE_BUILD_SHIPPING
    return false;
#else
    static const bool Enabled=FParse::Param(FCommandLine::Get(),TEXT("VMBossTour"));
    return Enabled && VMObjective::Tour(&S);
#endif
}

bool Second(const AVMState& S,const FVMFoe& F)
{
    const auto* Clan=VMFamily::Find(VMFamily::At(S.Run.Destination()));
    return Clan && VMFamily::Second(*Clan,F.Type);
}

FZones Field(const AVMState& S,const FVMFoe& F)
{
    auto Out=Zones(S.Run.Destination(),Second(S,F),F.RupturePhase,F.RuptureSource,F.RuptureTarget);
    const auto& L=S.Level;
    for(int32 I=Out.Num()-1;I>=0;--I)
    {
        auto& Z=Out[I];
        Z.At.Z=L.Floor(Z.At);
        // A strike comes out of the walk surface. A column shelters the
        // area behind it. Never snap an obstructed blast onto the pilot.
        if((L.Bounds.IsValid && !L.Bounds.IsInsideOrOnXY(Z.At)) ||
           L.Solids.ContainsByPredicate([&](const FBox& B){return B.IsInside(Z.At+FVector(0,0,40));}))
            Out.RemoveAt(I,1,EAllowShrinking::No);
    }
    return Out;
}

bool Exposed(const AVMState& S,const FZone& Z,FVector Feet)
{
    return S.Clear(Z.At+FVector(0,0,40),Feet+FVector(0,0,55));
}

static FVector FeetOf(const AVMPilot& P)
{
    return P.GetActorLocation()-FVector(0,0,P.GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
}

static bool InReach(const AVMState& S,const FZone& Z,FVector Feet)
{
    return FVector::DistSquared2D(Feet,Z.At)<=FMath::Square(Z.Radius) &&
        Feet.Z-S.Level.Floor(Feet)<=72. && Exposed(S,Z,Feet);
}

bool Threatens(const AVMState& S,const FVMFoe& F,const AVMPilot& P,float* Until)
{
    if(!F.RupturePhase || P.Kit.HP<=0 || F.RuptureHits.ContainsByPredicate(
        [&](const TWeakObjectPtr<AVMPilot>& Hit){return Hit.Get()==&P;})) return false;
    const FVector Feet=FeetOf(P);
    float First=FLT_MAX;
    for(const auto& Z:Field(S,F))
    {
        const float Time=F.RuptureTime+Z.Delay;
        if(Time>0 && Time<First && InReach(S,Z,Feet)) First=Time;
    }
    if(Until) *Until=First;
    return First<FLT_MAX;
}

static bool Begin(AVMState& S,FVMFoe& F)
{
    const int32 Phase=F.Phase();
    if(!S.Run.Boss() || !F.Family || F.Arrival<1 || Phase<=F.LastRupture ||
        F.Attack>0 || F.Vaulting() || F.Freeze>0 || F.CrownCast>0) return false;
    const auto Crew=S.Team();
    AVMPilot* Mark=nullptr;
    int32 Alive=0;
    double Best=DBL_MAX;
    for(auto* P:Crew)
    {
        if(P->Kit.HP<=0) continue;
        ++Alive;
        // Prefer an opponent in sight. A pilot who retreats behind cover
        // can still dodge, but need not chase an unseen boss to break it.
        const auto D=FVector::Dist2D(P->GetActorLocation(),F.Pos)+
            (S.Clear(F.Pos+FVector(0,0,110),P->Origin())?0.:10000.);
        if(D<Best){Best=D; Mark=P;}
    }
    if(!Mark) return false;
    F.RupturePhase=F.LastRupture=Phase;
    F.RuptureSource=F.Pos.GridSnap(.1);
    F.RuptureTarget=FeetOf(*Mark).GridSnap(.1);
    F.RuptureTarget.Z=S.Level.Floor(F.RuptureTarget);
    F.RuptureHits.Reset();
    // A build that skipped a threshold only faces the later pattern.
    // The boss is always damageable. Don't queue casts after lethal hits.
    const auto Pattern=Field(S,F);
    if(Pattern.IsEmpty()){F.RupturePhase=0;return false;}
    F.RuptureTail=0;
    for(const auto& Z:Pattern) F.RuptureTail=FMath::Max(F.RuptureTail,Z.Delay);
    const int32 Danger=VMPressure::Difficulty(S.Run);
    F.RuptureWindow=F.RuptureTime=3.4f-Danger*.5f-(Phase==2?.2f:0.f);
    F.Resolve=F.MaxResolve=2+Danger+(Alive-1);
    F.Speed=0;
    F.RecoilTravel=FVector::ZeroVector;
    F.Yaw=(F.RuptureTarget-F.RuptureSource).Rotation().Yaw;
    S.ForceNetUpdate();
    S.RuptureCue(S.Run.Serial,0);
#if !UE_BUILD_SHIPPING
    if(S.Test) UE_LOG(LogTemp,Display,TEXT("VM RUPTURE CAST boss=%s attack=%s risk=%d phase=%d segments=%d"),
        *F.Name(S.Run.Destination()),Name(S.Run.Destination(),Second(S,F)),Danger,Phase,F.Resolve);
#endif
    return true;
}

float Strike(AVMState& S,FVMFoe& F,AVMPilot* P,bool Eye,bool Periodic,float Amount)
{
    if(!S.HasAuthority() || !F.Boss || F.HP<=0 || S.Run.Stage!=VM::Fight) return 1;
    if(F.BrokenTime>0) return Bonus;
    if(!F.RupturePhase || F.RuptureTime<=0 || !F.Resolve) return 1;
    const bool Blade=P && P->IsMelee;
    // Direct contacts build stagger. A shotgun volley has one opportunity
    // to break a seal. Follow-ups and damage over time cannot spend another.
    if(P && !Periodic && !P->Proc && Amount>0 && P->Kit.HP>0 &&
        (Blade || (Eye && P->DamageSource==EVMSource::Gun && !P->StruckSeal)))
    {
        if(!Blade) P->StruckSeal=true;
        const int Cost=Blade || P->Kit.Arm().Period>=.38f?2:1;
        F.Resolve=FMath::Max(0,int(F.Resolve)-Cost);
        if(!F.Resolve)
        {
            F.RupturePhase=0;
            F.RuptureTime=0;
            F.BrokenTime=Stagger;
            F.Speed=0;
            F.Wait=.18f;
            S.RuptureCue(S.Run.Serial,1);
#if !UE_BUILD_SHIPPING
            if(S.Test) UE_LOG(LogTemp,Display,TEXT("VM RUPTURE BREAK melee=%d"),int(Blade));
#endif
        }
        S.ForceNetUpdate();
        return F.BrokenTime>0?Bonus:1.f;
    }
    // Body fire alone can still finish the fight. Never gate a kill.
    return Eye || Blade?1.f:.55f;
}

bool Tick(AVMState& S,FVMFoe& F,float Dt)
{
    if(!S.HasAuthority() || !F.Boss || S.Run.Stage!=VM::Fight || F.HP<=0) return false;
    if(F.BrokenTime>0)
    {
        F.BrokenTime=FMath::Max(0.f,F.BrokenTime-Dt);
        F.Speed=0;
        if(!F.BrokenTime) F.Wait=.35f;
        return true;
    }
    if(!F.RupturePhase) return Begin(S,F);
    const float Before=F.RuptureTime;
    F.RuptureTime-=Dt;
    if(Before>0 && F.RuptureTime<=0)
    {
        F.Wait=.45f;
        S.RuptureCue(S.Run.Serial,2);
#if !UE_BUILD_SHIPPING
        if(S.Test) UE_LOG(LogTemp,Display,TEXT("VM RUPTURE STRIKE phase=%d"),F.RupturePhase);
#endif
    }
    if(F.RuptureTime<=0 && Before>=-F.RuptureTail)
    {
        const auto Pattern=Field(S,F);
        for(auto* P:S.Team())
        {
            if(P->Kit.HP<=0 || F.RuptureHits.Contains(P)) continue;
            const FVector Feet=FeetOf(*P);
            for(const auto& Z:Pattern)
            {
                if(Before+Z.Delay<=0 || F.RuptureTime+Z.Delay>0) continue;
                if(!InReach(S,Z,Feet))
                {
                    if(VMEvade::Armed(*P) && InReach(S,Z,P->Evade.Feet))
                        VMEvade::Escaped(*P,S.Foes.IndexOfByPredicate([&](const FVMFoe& X){return &X==&F;}),F.Pos);
                    continue;
                }
                // One hit per cast, even if a dodging player is protected
                // or multiple footprints detonate together in a long tick.
                F.RuptureHits.Add(P);
                const float Amount=18.f+6*VMPressure::Difficulty(S.Run)+4*F.RupturePhase+2*S.Run.World;
                P->Wound(Amount,FVMThreat::Enemy(S.Run,F));
                break;
            }
            if(F.HP<=0) break; // reflected damage
        }
    }
    if(F.RuptureTime<=-F.RuptureTail-.56f)
    {
        F.RuptureTime=0;
        F.RupturePhase=0;
        F.Resolve=0;
        F.RuptureHits.Reset();
        S.ForceNetUpdate();
        return false;
    }
    if(F.RuptureTime<=0) return false;
    F.Speed=0;
    return true;
}
}
