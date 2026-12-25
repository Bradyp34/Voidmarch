#include "VMCore.h"
#if !UE_BUILD_SHIPPING
#include "VMGame.h"
#include "VMRange.h"

bool VMCore::TestPowers(AVMState& S,AVMPilot& P)
{
    if(!S.Test || S.GetNetMode()!=NM_Standalone || P.State!=&S || S.Team().Num()!=1) return false;
    TGuardValue<FVMKit> Kit(P.Kit,{});
    TGuardValue<FVMRun> Run(S.Run,{});
    TGuardValue<FVMLevel> Level(S.Level,{});
    TGuardValue<TArray<FVMFoe>> Foes(S.Foes,{});
    TGuardValue<VMHit::FQueue> Queue(P.HitQueue,{});
    TGuardValue<TArray<VMHit::FNumber>> Numbers(P.HitNumbers,{});
    TGuardValue<float> Mark(P.HitMark,0),Shown(P.ShownDamage,0),Buff(P.Buff,0),Guard(P.Guard,0),Skill(P.Skill,0);
    TGuardValue<double> Range(P.RangeDamage,0);
    TGuardValue<bool> Crit(P.Crit,false),Secondary(P.Proc,true),Blade(P.IsMelee,false);
    TGuardValue<EVMSource> Source(P.DamageSource,EVMSource::OrdnanceCore);
    S.Run.Stage=VM::Fight;
    S.Run.World=0;
    S.Run.Leg=1;
    const FVector At=P.GetActorLocation();
    constexpr float Life=5000;
    FVMCore Core;
    Core.At=At;
    Core.Point=At+FVector(0,0,110);
    TArray<FVector> Targets;
    auto& Mob=S.Foes;
    int32 Checks=0,Errors=0;
    auto Check=[&](bool Pass,const TCHAR* What)
    {
        ++Checks;
        if(Pass) return;
        ++Errors;
        UE_LOG(LogTemp,Error,TEXT("VM CORE POWER FAIL id=%d %s"),Core.Id,What);
    };
    auto Set=[&](int32 Id)
    {
        P.Kit=FVMKit();
        P.Kit.HP=25;
        P.Guard=0;
        P.Skill=12;
        P.RangeDamage=0;
        Core.Id=Id;
        Core.At=At;
        Core.Factor=1;
        Mob.Reset();
        S.Level.Solids.Reset();
        S.Level.Solids.Emplace(At+FVector(-1000,-140,-400),At+FVector(1000,-110,400));
        for(int32 I=0;I<13;++I)
        {
            auto& F=Mob.AddDefaulted_GetRef();
            F.Pos=At+FVector(100+40*I,0,-42);
            F.HP=F.MaxHP=Life;
            F.Attack=.15f;
            F.Arrival=1;
            F.Primer=VM::Cold;
        }
        Mob[10].Pos=At+FVector(0,-170,-42); // Near, but behind cover.
        Mob[11].Pos=At+FVector(2600,0,-42);
        Mob[12].HP=0;
        Mob[12].Pos=At+FVector(10,0,-42);
    };
    auto Fire=[&](){Release(P,P,Core,Targets);};
    TSet<FString> Names,Rules;
    constexpr int32 Counts[]={5,5,8,8,8,8,5,1,8,8,1,8};
    static_assert(UE_ARRAY_COUNT(Counts)==UE_ARRAY_COUNT(VM::Powers));
    for(int32 Id=0;Id<int32(UE_ARRAY_COUNT(Counts));++Id)
    {
        Set(Id);
        const auto& Card=Info(Id);
        Names.Add(Card.Name);
        Rules.Add(Card.Effect);
        Check(Card.Radius>0 && FCString::Strlen(Card.Effect)<60 && FCString::Strlen(Card.Name)<=16,TEXT("readable card"));
        auto& A=Mob[0];
        auto& B=Mob[1];
        auto& C=Mob[2];
        C.Boss=true;
        Mob[3].ControlLock=2;
        if(Id==3){B.Slow=1; C.Freeze=1;}
        if(Id==10) Mob[6].Shield=Mob[6].MaxShield=600;
        if(Id==11){B.Burn=C.Burn=1; B.ElementMarks=1; C.ElementMarks=2;}
        Fire();
        int32 Damaged=0;
        for(const auto& F:Mob) if(F.HP>0 && F.HP<Life) ++Damaged;
        Check(Targets.Num()==Counts[Id] && Damaged==(Id==7?0:Counts[Id]),TEXT("bounded contacts and matching FX"));
        Check(Mob[10].HP==Life && Mob[11].HP==Life && Mob[12].HP==0 && !Mob[10].Freeze &&
            !Mob[10].RootTime && !Mob[10].Burn && Mob[10].RecoilTravel.IsZero(),TEXT("wall, distance and dead foe"));
        Check(A.Primer==VM::Cold && !P.Kit.WeakHits && !P.Kit.Frags && P.Proc,TEXT("no recursive or primary hit"));
        const auto& Output=P.Kit.Output;
        Check(VMRange::Active(S) || (Output.CoreDamage==P.Kit.DamageDone &&
            Output.CoreDamage==Output.Ordnance && (Id==7 || Output.CoreDamage>0) &&
            Output.Valid(P.Kit.DamageDone)),TEXT("ordnance owns damage exactly once"));
        Check(!Mob[3].Freeze && !Mob[3].RootTime && C.RecoilTravel.IsZero(),TEXT("immunity and boss stability"));
        switch(Id)
        {
        case 0: Check(A.HP==Life-180 && Mob[4].HP==A.HP && Mob[5].HP==Life,TEXT("five nearest shards")); break;
        case 1: Check(A.HP==Life-120 && Mob[4].HP==A.HP,TEXT("single shock per enemy")); break;
        case 2: Check(A.Burn>0 && A.Instigator.Get()==&P && FMath::IsNearlyEqual(A.RecoilTravel.X,250.,.001),TEXT("fire and shove")); break;
        case 3: Check(A.HP==Life-110 && B.HP==Life-220 && C.HP==B.HP,TEXT("double on slow and freeze")); break;
        case 4: Check(A.Burn>0 && (A.ElementMarks&3)==2 && A.RootTime==2 && C.RootTime==.5f &&
            !A.Freeze && A.Attack>0,TEXT("toxic pin permits attacks")); break;
        case 5: Check(FMath::IsNearlyEqual(A.RecoilTravel.X,-25.,.001) && B.RecoilTravel.X<0 && A.Slow>0,TEXT("pull stops near center")); break;
        case 6: Check(P.Skill==7 && A.Slow>0 && Mob[5].HP==Life,TEXT("one refund per body, even when shooting own core")); break;
        case 7: Check(P.Kit.HP==25 && P.Kit.Barrier==24 && P.Guard==2,TEXT("shield and guard")); break;
        case 8: Check(A.Freeze==2 && !A.Attack && C.Freeze==.5f && C.ControlLock>6,TEXT("interrupt and short boss freeze")); break;
        case 9: Check(A.Freeze==.8f && FMath::IsNearlyEqual(A.RecoilTravel.X,350.,.001) && C.Freeze==.2f,TEXT("repulsion and stun")); break;
        case 10: Check(!Mob[6].Shield && Mob[6].HP<Life && A.HP==Life,TEXT("prefer shield over closer foe")); break;
        case 11: Check(A.Burn>0 && A.HP==C.HP && FMath::IsNearlyEqual(Life-B.HP,2*(Life-A.HP),.01f),
            TEXT("burning, but not poison, fuels eruption")); break;
        }
    }
    Check(Names.Num()==12 && Rules.Num()==12,TEXT("unique names and effects"));

    Set(1);
    Mob.SetNum(4);
    for(int32 I=0;I<4;++I) Mob[I].Pos=At+FVector(550*(I+1),0,-42);
    S.Level.Solids.Emplace(At+FVector(1400,-90,-200),At+FVector(1410,90,200));
    Fire();
    Check(Targets.Num()==2 && Targets[0].Equals(At+FVector(550,0,0),.001) && Targets[1].Equals(At+FVector(1100,0,0),.001) &&
        Mob[0].HP==Life-120 && Mob[1].HP==Mob[0].HP && Mob[2].HP==Life,TEXT("each jump needs its own sight line"));
    Set(0);
    Core.Factor=1.5f;
    Fire();
    Check(Mob[0].HP==Life-270,TEXT("cast strength"));
    Set(6);
    P.Skill=.25f;
    Fire();
    Check(P.Skill==0,TEXT("cooldown cannot become negative"));
    Set(7);
    Core.At=At+FVector(0,-350,0);
    Fire();
    Check(!Targets.Num() && P.Kit.HP==25 && !P.Kit.Barrier && !P.Guard,TEXT("cover blocks shielding"));
    Core.At=At+FVector(1300,0,0);
    Fire();
    Check(!Targets.Num() && P.Kit.HP==25 && !P.Kit.Barrier && !P.Guard,TEXT("support range"));
    Core.At=At;
    P.Kit.HP=P.Kit.MaxHP()-1; P.Kit.Shield(FVMKit::BarrierCap-1);
    P.Guard=4;
    Fire();
    Check(P.Kit.HP==P.Kit.MaxHP()-1 && P.Kit.Barrier==FVMKit::BarrierCap && P.Guard==4,TEXT("shield cap and longer guard"));
    P.Kit.HP=0;
    Fire();
    Check(!P.Kit.HP && !Targets.Num(),TEXT("downed shooter cannot revive"));
    Set(INDEX_NONE);
    Fire();
    Check(!Targets.Num() && !P.Kit.DamageDone,TEXT("invalid core"));
    Set(0);
    S.Run.Stage=VM::Base;
    Fire();
    Check(!Targets.Num() && !P.Kit.DamageDone,TEXT("outside combat"));
    UE_LOG(LogTemp,Display,TEXT("VM CORE POWER powers=%d checks=%d errors=%d"),Names.Num(),Checks,Errors);
    return Errors==0;
}
#endif
