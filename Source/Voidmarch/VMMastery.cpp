#include "VMMastery.h"
#include "VMBuild.h"
#include "VMGame.h"
#include "VMRange.h"

namespace VMMastery
{
namespace
{
constexpr int Impact=1,Mobility=2,Recovery=3;
constexpr double Reach=1400.,Support=1200.;

FVector Center(const FVMFoe& F)
{
    return F.Pos+FVector(0,0,(F.Type==0?42:100)*F.Size());
}

// Use current health plus shielding for the bolt. For equal strength,
// and for each drain, prefer the closest enemy to the trigger.
int SelectFoe(const AVMState& S,FVector At,int Path,const TArray<int32,TInlineAllocator<3>>& Taken)
{
    double BestDistance=Reach*Reach;
    float BestStrength=-1;
    int Best=INDEX_NONE;
    for(int I=0;I<S.Foes.Num();++I)
    {
        const auto& F=S.Foes[I];
        if(F.HP<=0 || F.Arrival<.26f || Taken.Contains(I)) continue;
        const FVector End=Center(F);
        const double Distance=FVector::DistSquared(At,End);
        const float Strength=Path==Impact?F.HP+F.Shield:0.f;
        if(Distance>Reach*Reach || Strength<BestStrength ||
            (Strength==BestStrength && Distance>=BestDistance) || !S.Clear(At,End)) continue;
        Best=I;
        BestDistance=Distance;
        BestStrength=Strength;
    }
    return Best;
}

AVMPilot* Patient(AVMPilot& P)
{
    const FVector Here=P.GetActorLocation();
    auto* Best=&P;
    for(auto* Ally:P.State->Team())
    {
        if(Ally==&P || Ally->Kit.HP<=0 ||
            Ally->Kit.HP*Best->Kit.MaxHP()>=Best->Kit.HP*Ally->Kit.MaxHP()) continue;
        const FVector There=Ally->GetActorLocation();
        if(FVector::DistSquared(Here,There)<=Support*Support && P.State->Clear(Here,There)) Best=Ally;
    }
    return Best;
}
}

void Trigger(AVMPilot& P,int32 Id,FVector At)
{
    if(!P.HasAuthority() || !P.State || P.Kit.HP<=0 || Id<0 || Id>VMBuild::Class || At.ContainsNaN()) return;
    auto& K=P.Kit;
    const int Path=VMBuild::Mastery(K,Id);
    if(Path<Impact || Path>Recovery || (Id==VMBuild::Class?K.Path<0:!VMSurge::Owned(K,Id))) return;
    const int Rank=VMBuild::Rank(K,Id);
    auto& S=*P.State;
    if((Rank!=1 && Rank!=2) || S.Run.Stage!=VM::Fight || !S.Run.WaveBand ||
        S.Run.Countdown>0 || VMRange::Active(S)) return;

    // FightAge pauses with solo combat. A miss or a redundant refill should
    // leave this tree ready. A different mastered tree has its own timer.
    const float Cooldown=Path==Mobility && Rank==1?6.f:4.f;
    if(P.LastMastery.Num()<=VMBuild::Class) P.LastMastery.Init(-1000.f,VMBuild::Class+1);
    if(S.FightAge-P.LastMastery[Id]<Cooldown) return;
    FVector From=P.GetActorLocation();
    TArray<FVector> Targets;
    if(Path==Mobility)
    {
        const int Capacity=K.MaxAmmo();
        if(P.DashCooldown<=0 && K.Ammo>=Capacity) return;
        P.LastMastery[Id]=S.FightAge;
        P.DashCooldown=0;
        const int Rounds=FMath::CeilToInt(Capacity*(Rank==2?.5f:.25f));
        K.Ammo=FMath::Min(Capacity,K.Ammo+Rounds);
    }
    else
    {
        if(K.Damage<=0) return;
        TArray<int32,TInlineAllocator<3>> Picks;
        while(Picks.Num()<(Path==Impact?1:3))
        {
            const int Index=SelectFoe(S,At,Path,Picks);
            if(Index==INDEX_NONE) break;
            Picks.Add(Index);
            Targets.Add(Center(S.Foes[Index]));
        }
        if(Picks.IsEmpty()) return;
        P.LastMastery[Id]=S.FightAge;
        if(Path==Recovery)
        {
            auto* Ally=Patient(P);
            Ally->Kit.Shield(Picks.Num()*(Rank==2?9.f:5.f));
            From=Ally->GetActorLocation();
            if(Ally!=&P) Ally->ForceNetUpdate();
        }
        // Masteries count as secondary damage even when tested independently.
        TGuardValue<bool> Chain(P.Proc,true);
        TGuardValue<EVMSource> Source(P.DamageSource,EVMSource::Effects);
        const float Amount=(Path==Impact?(Rank==2?420.f:240.f):(Rank==2?100.f:60.f))*K.Damage;
        for(int I:Picks) S.DamageFoe(I,Amount,Path==Impact?VM::Kinetic:VM::Void,&P);
    }
    P.ForceNetUpdate();
    S.MasteryBurst(S.Run.Serial,&P,Path,Rank,From,At,Targets);
}
}
