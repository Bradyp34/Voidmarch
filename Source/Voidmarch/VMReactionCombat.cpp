#include "VMReaction.h"
#include "VMGame.h"

namespace VMReaction
{
int32 Match(int32 First,int32 Second)
{
    if(First<=VM::Kinetic || First>VM::Void || Second<VM::Kinetic || Second>VM::Void ||
        First==Second) return INDEX_NONE;
    if(Second==VM::Kinetic) return First==VM::Cold?Shatter:INDEX_NONE;
    if(First==VM::Void || Second==VM::Void) return Collapse;
    if(First==VM::Shock || Second==VM::Shock) return Conduction;
    if(First==VM::Heat || Second==VM::Heat)
        return First==VM::Toxic || Second==VM::Toxic?Wildfire:Steam;
    return Stasis;
}

namespace
{
struct FPayoff
{
    int32 Element;
    float Damage,Range;
    int32 Targets;
};
// Range is in cm. Target counts include the direct contact, even if the
// triggering shot killed it. Secondary hits still originate at that point.
constexpr FPayoff Payoffs[]={
    {VM::Kinetic,125,300,3},
    {VM::Heat,75,400,5},
    {VM::Shock,65,600,4},
    {VM::Void,60,500,5},
    {VM::Kinetic,55,400,4},
    {VM::Toxic,45,300,4}
};
static_assert(UE_ARRAY_COUNT(Payoffs)==Count);

FVector Center(const FVMFoe& F)
{
    return F.Pos+FVector(0,0,(F.Type==0?42:100)*F.Size());
}

void Control(FVMFoe& F,int32 Kind,FVector At,const AVMPilot& P)
{
    if(Kind==Collapse && !F.Boss)
    {
        // Leave room at the center. AI steps this impulse over walkable ground.
        const FVector In=At-F.Pos;
        if(In.Size2D()>110.) F.RecoilTravel=In.GetSafeNormal2D()*(In.Size2D()-110.)*.8;
    }
    if((Kind!=Steam && Kind!=Stasis) || F.ControlLock>0) return;
    const float Duration=(Kind==Steam?.8f:1.6f)*(F.Boss?.25f:1.f);
    F.Freeze=FMath::Max(F.Freeze,Duration);
    F.ControlLock=F.Freeze+(F.Boss?6.f:2.5f);
    if(Kind==Steam && !F.Boss)
    {
        // The primary is at the center of the blast. Push it away from the shooter.
        FVector Out=(F.Pos-At).GetSafeNormal2D();
        if(Out.IsNearlyZero()) Out=(F.Pos-P.GetActorLocation()).GetSafeNormal2D();
        F.RecoilTravel=Out*240.;
    }
}

void Apply(AVMState& S,AVMPilot& P,int32 Index,int32 Kind,FVector At,bool Feedback)
{
    if(!S.HasAuthority() || P.State!=&S || S.Run.Stage!=VM::Fight || P.Kit.HP<=0 ||
        !S.Foes.IsValidIndex(Index) || Kind<0 || Kind>=Count) return;

    TGuardValue<bool> Secondary(P.Proc,true);
    const auto& Spec=Payoffs[Kind];
    TArray<int32,TInlineAllocator<5>> Hit;
    Hit.Add(Index);
    if(S.Foes[Index].HP>0)
    {
        Control(S.Foes[Index],Kind,At,P);
        S.DamageFoe(Index,Spec.Damage,Spec.Element,&P);
    }

    // Conduction hops from the last target. All other blasts use the same
    // center for every hit, including the cover check.
    FVector From=At;
    while(Hit.Num()<Spec.Targets)
    {
        int32 Best=INDEX_NONE;
        double RangeSq=Spec.Range*Spec.Range;
        for(int32 I=0;I<S.Foes.Num();++I)
        {
            const auto& F=S.Foes[I];
            if(F.HP<=0 || Hit.Contains(I)) continue;
            const FVector To=Center(F);
            const double DistSq=FVector::DistSquared(From,To);
            if(DistSq>RangeSq || !S.Clear(From,To)) continue;
            RangeSq=DistSq;
            Best=I;
        }
        if(Best==INDEX_NONE) break;
        Hit.Add(Best);
        const FVector To=Center(S.Foes[Best]);
        const bool Shard=Kind==Shatter;
        const int32 DamageType=Shard?VM::Cold:Spec.Element;
        if(Feedback && (Shard || Kind==Conduction)) S.FX(From,To,VM::Tints[DamageType],0,-1);
        Control(S.Foes[Best],Kind,At,P);
        S.DamageFoe(Best,Shard?45.f:Spec.Damage,DamageType,&P);
        if(Kind==Conduction) From=To;
    }
}
}

void Resolve(AVMState& S,AVMPilot& P,int32 Index,int32 Kind,FVector At)
{
    Apply(S,P,Index,Kind,At,true);
}

#if !UE_BUILD_SHIPPING
bool Test(AVMPilot& P)
{
    if(!P.State || !P.State->Test || P.GetNetMode()!=NM_Standalone) return false;
    auto& S=*P.State;
    TGuardValue<FVMKit> Kit(P.Kit,FVMKit());
    TGuardValue<FVMRun> Run(S.Run,FVMRun());
    TGuardValue<FVMLevel> Level(S.Level,FVMLevel());
    TGuardValue<TArray<FVMFoe>> Foes(S.Foes,{});
    TGuardValue<float> Volume(P.Volume,0),Mark(P.HitMark,0),Shown(P.ShownDamage,0),Buff(P.Buff,0);
    TGuardValue<bool> Critical(P.Crit,false),Secondary(P.Proc,false);
    S.Run.Stage=VM::Fight;
    S.Run.WaveBand=3;

    int Checks=0,Errors=0;
    auto Check=[&](bool Good,const TCHAR* What)
    {
        ++Checks;
        if(!Good){++Errors;UE_LOG(LogTemp,Error,TEXT("VM REACTION FAIL %s"),What);}
    };
    // Ordered rows and columns follow VM::EElement, starting with kinetic.
    constexpr int N=INDEX_NONE;
    constexpr int Matrix[][6]={
        {N,N,N,N,N,N},
        {N,N,Conduction,Conduction,Conduction,Collapse},
        {N,Conduction,N,Steam,Wildfire,Collapse},
        {Shatter,Conduction,Steam,N,Stasis,Collapse},
        {N,Conduction,Wildfire,Stasis,N,Collapse},
        {N,Collapse,Collapse,Collapse,Collapse,N}
    };
    static_assert(UE_ARRAY_COUNT(Matrix)==UE_ARRAY_COUNT(VM::Elements));
    for(int A=0;A<6;++A) for(int B=0;B<6;++B)
        Check(Match(A,B)==Matrix[A][B],TEXT("ordered pair"));
    Check(Match(-1,VM::Void)==N && Match(VM::Void,6)==N,TEXT("invalid pair"));

    // Use non-lethal contacts to exercise DamageFoe and its attribution
    // without drops, achievements, mission progression or feedback actors.
    const FVector At=P.Origin();
    constexpr float Life=5000;
    auto Reset=[&](int Spacing=60)
    {
        S.Level.Solids.Reset();
        S.Foes.Reset();
        P.Kit.DamageDone=0;
        for(int I=0;I<7;++I)
        {
            auto& F=S.Foes.AddDefaulted_GetRef();
            F.Pos=At+FVector(I*Spacing,0,-42);
            F.HP=F.MaxHP=Life;
        }
    };
    auto Strike=[&](int Kind){Apply(S,P,0,Kind,At,false);};
    Reset();
    Strike(Shatter);
    Check(S.Foes[0].HP==Life-125 && S.Foes[1].HP==Life-45 && S.Foes[2].Slow>0 &&
        S.Foes[3].HP==Life && P.Kit.DamageDone==215 && !P.Proc,TEXT("direct hit, shards and attribution"));
    Reset();
    S.Foes[0].HP=0;
    Strike(Wildfire);
    Check(S.Foes[0].HP==0 && !S.Foes[0].Burn && S.Foes[1].Instigator.Get()==&P &&
        S.Foes[4].Burn>0 && S.Foes[5].HP==Life,TEXT("lethal opener and limited spread"));
    Reset(550);
    S.Foes[1].Shield=300;
    Strike(Conduction);
    Check(S.Foes[0].HP==Life-65 && S.Foes[1].Shield<170 && S.Foes[1].HP==Life &&
        S.Foes[3].HP==Life-65 && S.Foes[4].HP==Life,TEXT("distinct jumps and shield damage"));
    Reset(180);
    S.Foes[2].Boss=true;
    Strike(Collapse);
    Check(S.Foes[1].RecoilTravel.X<0 && S.Foes[2].RecoilTravel.IsZero() && S.Foes[2].Slow>0 &&
        S.Foes[3].HP==Life,TEXT("pull range and boss stability"));
    Reset();
    S.Foes[2].Boss=true;
    Strike(Steam);
    Check(S.Foes[1].RecoilTravel.X>0 && S.Foes[1].Freeze==.8f && S.Foes[2].RecoilTravel.IsZero() &&
        S.Foes[2].Freeze==.2f && S.Foes[4].HP==Life,TEXT("steam push and stun"));
    Reset();
    S.Foes[1].Boss=true;
    S.Foes[2].ControlLock=1;
    Strike(Stasis);
    Check(S.Foes[0].Freeze==1.6f && S.Foes[1].Freeze==.4f && S.Foes[2].Freeze==0 &&
        S.Foes[2].Burn>0 && S.Foes[3].ControlLock>4 && S.Foes[4].HP==Life,TEXT("stasis lockout and toxin"));
    for(int Kind=0;Kind<Count;++Kind)
    {
        Reset();
        S.Level.Solids.Add(FBox(At+FVector(75,-120,-120),At+FVector(95,120,120)));
        Strike(Kind);
        Check(S.Foes[1].HP<Life && S.Foes[2].HP==Life && S.Foes[6].HP==Life,TEXT("solid cover"));
    }
    Reset();
    Strike(INDEX_NONE);
    Strike(Count);
    Apply(S,P,INDEX_NONE,Steam,At,false);
    Check(!P.Kit.DamageDone && !P.Proc,TEXT("invalid requests"));
    UE_LOG(LogTemp,Display,TEXT("VM REACTION payoffs=%d checks=%d errors=%d"),Count,Checks,Errors);
    return !Errors;
}
#endif
}
