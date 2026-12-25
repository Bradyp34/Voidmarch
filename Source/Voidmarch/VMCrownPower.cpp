#include "VMCrown.h"
#include "VMGame.h"
#include "Components/CapsuleComponent.h"

namespace VMCrown
{
namespace
{
FVector PowerCenter(const FVMFoe& F)
{
    return F.Pos+FVector(0,0,(F.Type==0?42:100)*F.Size());
}

using FCrownTargets=TArray<int32,TInlineAllocator<10>>;

// A lethal eye shot or swing can still anchor the effect. Distances and
// cover are measured from that point, including all three Storm arcs.
FCrownTargets Gather(const AVMState& S,int32 Id,int32 Contact,const FVector& At)
{
    FCrownTargets Found;
    const double Range=Id==Storm?900.:Id==Rime?700.:500.;
    for(int32 I=0;I<S.Foes.Num();++I)
    {
        const auto& F=S.Foes[I];
        if(F.HP<=0 || (Id==Storm && I==Contact) || (Id==Rime && F.ControlLock>0)) continue;
        const FVector To=PowerCenter(F);
        const double D=FVector::DistSquared(At,To);
        if(D>Range*Range || !S.Clear(At,To)) continue;
        if(Id!=Storm)
        {
            Found.Add(I);
            continue;
        }
        // Prefer the closest three visible foes. Resolve ties by spawn order.
        int32 Slot=0;
        while(Slot<Found.Num() && FVector::DistSquared(At,PowerCenter(S.Foes[Found[Slot]]))<=D) ++Slot;
        if(Slot>=3) continue;
        if(Found.Num()==3) Found.Pop(EAllowShrinking::No);
        Found.Insert(I,Slot);
    }
    return Found;
}
}

void Use(AVMPilot& P,EAction Action,int32 Contact)
{
    if(!P.State || !P.HasAuthority() || P.Proc || P.Kit.HP<=0) return;
    auto& S=*P.State;
    if(S.Run.Stage!=VM::Fight || S.Run.WaveBand<=0 || S.Run.Countdown>0) return;
    const int32 Id=Active(S);
    if(Id<0 || Id>=Count || Info(Id).Action!=Action) return;
    const float Time=Now(S);
    if(Time<P.CrownUntil) return;

    FVector At=P.Origin();
    if(Action==Kill || Action==Eye || Action==Melee)
    {
        if(!S.Foes.IsValidIndex(Contact)) return;
        const auto& Hit=S.Foes[Contact];
        if(Hit.MaxHP<=0 || (Action==Kill && Hit.HP>0)) return;
        At=PowerCenter(Hit);
    }

    FCrownTargets Targets;
    if(Id==Ember || Id==Storm || Id==Rime || Id==Briar)
    {
        Targets=Gather(S,Id,Contact,At);
        // An empty blast spends nothing. A fatal Briar swing still shields.
        if(Targets.IsEmpty() && Id!=Briar) return;
    }

    // Reserve the cooldown before applying the first hit. Kills give credit
    // to this pilot but cannot start another reaction or trigger another crown.
    P.CrownUntil=Time+Info(Id).Cooldown;
    TGuardValue<bool> Secondary(P.Proc,true);
    switch(Id)
    {
    case Ember:
        for(int32 I:Targets) S.DamageFoe(I,140,VM::Heat,&P);
        break;
    case Storm:
        for(int32 I:Targets)
        {
            S.FX(At,PowerCenter(S.Foes[I]),Info(Id).Tint,0,-1);
            S.DamageFoe(I,110,VM::Shock,&P);
        }
        break;
    case Rime:
        for(int32 I:Targets)
        {
            auto& F=S.Foes[I];
            F.Freeze=FMath::Max(F.Freeze,F.Boss?.5f:2.f);
            F.ControlLock=F.Freeze+(F.Boss?6.f:2.5f);
        }
        break;
    case Briar:
        P.Kit.Shield(14);
        for(int32 I:Targets) S.DamageFoe(I,90,VM::Toxic,&P);
        break;
    case Eclipse:
        P.Skill=FMath::Max(0.f,P.Skill-4);
        P.Rush=FMath::Max(P.Rush,3.f);
        break;
    case Bastion:
        P.Guard=FMath::Max(P.Guard,1.6f);
        P.Buff=FMath::Max(P.Buff,3.f);
        break;
    }
    // A self-centered burst drawn at the eye would cover the entire sight.
    // Keep it by the pilot's boots, including while crouching or on a ledge.
    if(Id==Rime || Id==Eclipse || Id==Bastion)
        At=P.GetActorLocation()-FVector(0,0,P.GetCapsuleComponent()->GetScaledCapsuleHalfHeight()-12);
    S.CrownFX(Id,Proc,At,&P,S.Run.Serial);
    P.ForceNetUpdate();
}

#if !UE_BUILD_SHIPPING
bool TestPower(AVMPilot& P)
{
    if(!P.State || !P.State->Test || !P.IsLocallyControlled() || P.GetNetMode()!=NM_Standalone) return false;
    auto& S=*P.State;
    TGuardValue<FVMKit> Kit(P.Kit,FVMKit());
    TGuardValue<FVMRun> Run(S.Run,FVMRun());
    TGuardValue<FVMLevel> Level(S.Level,FVMLevel());
    TGuardValue<TArray<FVMFoe>> Foes(S.Foes,{});
    TGuardValue<TArray<FVMEffect>> Effects(S.Effects,{});
    TGuardValue<TSharedPtr<VMImpact::FPool>> Pool(S.ImpactPool,{});
    TGuardValue<float> Clock(S.RunClock,22),Volume(P.Volume,0),Mark(P.HitMark,0),Shown(P.ShownDamage,0);
    TGuardValue<float> Skill(P.Skill,0),Buff(P.Buff,0),Guard(P.Guard,0),Rush(P.Rush,0);
    TGuardValue<float> Cooldown(P.CrownUntil,0),Flash(P.CrownFlash,0);
    TGuardValue<int32> Receipt(P.CrownReceipt,INDEX_NONE),Room(P.CrownSerial,INDEX_NONE),Bursts(P.CrownBursts,0);
    TGuardValue<bool> Secondary(P.Proc,false),Critical(P.Crit,false);
    auto& R=S.Run;
    R.VisitVersion=FVMRun::CurrentVisit;
    R.World=0;
    R.Leg=6;
    R.Route=1;
    R.ChoiceBits=2<<8;
    R.Stage=VM::Fight;
    R.WaveBand=3;
    R.Serial=77;
    const FVector Here=P.Origin();
    auto& K=P.Kit;
    auto& F=S.Foes;
    constexpr float Life=5000;
    constexpr EAction Actions[]={Kill,Eye,Dash,Melee,Cast,Reload};
    constexpr float Times[]={3,2,4,3,5,6};
    static_assert(UE_ARRAY_COUNT(Actions)==Count && UE_ARRAY_COUNT(Times)==Count);

    int32 Id=INDEX_NONE,Checks=0,Errors=0;
    auto Check=[&](bool Good,const TCHAR* Label)
    {
        ++Checks;
        if(Good) return;
        ++Errors;
        UE_LOG(LogTemp,Error,TEXT("VM CROWN POWER FAIL id=%d %s"),Id,Label);
    };
    auto Reset=[&](int32 Kind)
    {
        Id=Kind;
        K=FVMKit();
        K.HP=25;
        P.Skill=11;
        P.Rush=P.Buff=P.Guard=P.CrownUntil=0;
        P.CrownBursts=0;
        P.CrownReceipt=P.CrownSerial=INDEX_NONE;
        R.Remaining=7;
        R.Kills=0;
        S.Level.Solids.Reset();
        S.Level.Solids.Add(FBox(Here+FVector(525,-800,-500),Here+FVector(535,800,500)));
        F.Reset();
        // The farthest clear enemy is deliberately ahead of the closest in spawn order.
        for(float X:{200.f,500.f,430.f,290.f,340.f,560.f,-1800.f})
        {
            auto& Target=F.AddDefaulted_GetRef();
            Target.Pos=Here+FVector(X,0,-42);
            Target.HP=Target.MaxHP=Life;
            Target.Primer=VM::Cold;
            Target.PrimeUntil=25;
        }
        if(Id==Ember) F[0].HP=0;
        for(R.Seed=100000;R.Seed<100256 && Active(S)!=Id;++R.Seed){}
        Check(Active(S)==Id,TEXT("seeded hunt carried into next fight"));
    };
    auto Trigger=[&](){Use(P,Actions[Id],Id==Ember || Id==Storm || Id==Briar?0:INDEX_NONE);};
    for(int32 I=0;I<Count;++I)
    {
        Reset(I);
        Use(P,Actions[(I+1)%Count],0);
        { TGuardValue<bool> Chain(P.Proc,true); Trigger(); }
        { TGuardValue<float> Down(K.HP,0); Trigger(); }
        { TGuardValue<int32> Waiting(R.WaveBand,0); Trigger(); }
        { TGuardValue<float> Counting(R.Countdown,1); Trigger(); }
        { TGuardValue<int32> Gate(R.Stage,VM::Gate); Trigger(); }
        { TGuardValue<int32> Legacy(R.VisitVersion,4); Trigger(); }
        if(I==Ember || I==Storm || I==Briar)
        {
            Use(P,Actions[I],INDEX_NONE);
            Use(P,Actions[I],F.Num());
            TGuardValue<float> Empty(F[0].MaxHP,0);
            Trigger();
        }
        Check(!P.CrownUntil && !P.CrownBursts && !K.DamageDone && !P.Buff && !P.Rush &&
            K.HP==25 && !F[1].Freeze,TEXT("invalid action or inactive pilot, room or target"));
        if(I==Rime)
        {
            F[1].Boss=true;
            F[2].ControlLock=1;
            F[3].Freeze=3;
        }
        Trigger();
        Check(P.CrownReceipt==I && P.CrownSerial==R.Serial && P.CrownBursts==1 &&
            P.CrownUntil==Now(S)+Times[I],TEXT("one receipt and correct personal cooldown"));
        Check(!P.Proc && !K.WeakHits && !K.Frags && F[4].Primer==VM::Cold &&
            F[4].PrimeUntil==25,TEXT("secondary hits preserve priming and attack attribution"));
        Check(F[5].HP==Life && !F[5].Burn && !F[5].Freeze && F[6].HP==Life &&
            !F[6].Freeze && !F[6].Burn,TEXT("cover and range"));
        switch(I)
        {
        case Ember:
            Check(F[0].HP==0 && !F[0].Burn && F[4].Burn>0 && F[4].Instigator.Get()==&P &&
                FMath::IsNearlyEqual(F[4].HP,Life-140*1.41f,.01f),TEXT("fire eruption from defeated target"));
            break;
        case Storm:
            Check(F[0].HP==Life && F[1].HP==Life && F[2].HP==Life-110 && F[3].HP==Life-110 &&
                F[4].HP==Life-110 && K.DamageDone==330,TEXT("closest three other targets"));
            break;
        case Rime:
            Check(F[0].Freeze==2 && F[1].Freeze==.5f && F[1].ControlLock==6.5f &&
                !F[2].Freeze && F[3].Freeze==3 && F[4].Freeze==2,TEXT("freeze, resistance and immunity"));
            break;
        case Briar:
            Check(K.HP==25 && K.Barrier==14 && F[0].HP==Life-90 && F[4].HP==Life-90 && (F[4].ElementMarks&2) &&
                F[4].Instigator.Get()==&P,TEXT("one shield per swing and poison attribution"));
            break;
        case Eclipse: Check(P.Skill==7 && P.Rush==3,TEXT("active refund and speed")); break;
        case Bastion: Check(P.Guard==1.6f && P.Buff==3,TEXT("reload guard and overdrive")); break;
        }
        const int32 Before=K.DamageDone;
        Trigger();
        Check(P.CrownBursts==1 && K.DamageDone==Before,TEXT("duplicate blocked"));
        P.CrownUntil=Now(S);
        if(I==Rime) F[0].ControlLock=0;
        Trigger();
        Check(P.CrownBursts==2,TEXT("available exactly at deadline"));
    }

    for(int32 I:{Ember,Storm,Rime})
    {
        Reset(I);
        for(auto& Target:F) Target.HP=0;
        if(I==Storm) F[0].HP=Life;
        Trigger();
        Check(!P.CrownUntil && !P.CrownBursts,TEXT("no charge spent on empty area"));
    }
    // Check the boundary from the actual origin, not just an enemy well out
    // of reach. Storm arcs all start on the eye-shot victim and cannot hop
    // past 9 m by using an intermediate foe as a second origin.
    for(int32 I:{Ember,Storm,Rime,Briar})
    {
        Reset(I);
        S.Level.Solids.Reset();
        F.SetNum(3);
        const double Radius=I==Storm?900.:I==Rime?700.:500.;
        const FVector From=I==Rime?Here:PowerCenter(F[0]);
        F[1].Pos=From+FVector(0,Radius-1,-42);
        F[2].Pos=From+FVector(0,Radius+1,-42);
        Trigger();
        Check((I==Rime?F[1].Freeze>0:F[1].HP<Life) && F[2].HP==Life && !F[2].Freeze,TEXT("power radius"));
    }
    Reset(Ember);
    F[0].HP=Life;
    Trigger();
    Check(!P.CrownUntil && !K.DamageDone,TEXT("live target cannot count as a kill"));
    F[0].HP=0;
    F[1].HP=1;
    F[1].Reinforcement=1;
    Trigger();
    Check(K.Frags==1 && R.Remaining==6 && R.Kills==1 && P.CrownBursts==1,TEXT("one secondary kill without recursion"));
    Reset(Storm);
    F[0].HP=0;
    F[3].Shield=300;
    Trigger();
    Check(F[0].HP==0 && F[3].Shield<75 && F[3].HP==Life,TEXT("fatal eye hit still arcs into shields"));
    Reset(Briar);
    F[0].HP=0;
    K.HP=K.MaxHP()-5; K.Shield(FVMKit::BarrierCap-1);
    Trigger();
    Check(K.HP==K.MaxHP()-5 && K.Barrier==FVMKit::BarrierCap && F[4].HP==Life-90,TEXT("fatal melee hit shields to cap"));
    Reset(Eclipse);
    P.Skill=1;
    P.Rush=8;
    Trigger();
    Check(!P.Skill && P.Rush==8,TEXT("cooldown floor and existing haste"));
    Reset(Bastion);
    P.Guard=6;
    P.Buff=5;
    Trigger();
    Check(P.Guard==6 && P.Buff==5,TEXT("preserve stronger guard and overdrive"));
    for(auto& FX:S.Effects) if(auto* Actor=FX.Actor.Get()) Actor->Destroy();
    UE_LOG(LogTemp,Display,TEXT("VM CROWN POWER powers=%d checks=%d errors=%d"),Count,Checks,Errors);
    return Errors==0;
}
#endif
}
