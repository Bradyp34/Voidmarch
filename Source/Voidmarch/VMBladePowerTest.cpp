#include "VMBlade.h"
#if !UE_BUILD_SHIPPING
#include "VMGame.h"
#include "VMRange.h"

bool VMBlade::TestPowers(AVMState& S,AVMPilot& P)
{
    if(!S.Test || S.GetNetMode()!=NM_Standalone || P.State!=&S || S.Team().Num()!=1) return false;
    TGuardValue<FVMKit> Kit(P.Kit,{});
    TGuardValue<FVMRun> Run(S.Run,{});
    TGuardValue<FVMLevel> Level(S.Level,{});
    TGuardValue<TArray<FVMFoe>> Foes(S.Foes,{});
    TGuardValue<TArray<FVMEffect>> Effects(S.Effects,{});
    TGuardValue<VMHit::FQueue> Queue(P.HitQueue,{});
    TGuardValue<TArray<VMHit::FNumber>> Numbers(P.HitNumbers,{});
    TGuardValue<float> Mark(P.HitMark,0),Shown(P.ShownDamage,0),Buff(P.Buff,0),Guard(P.Guard,0),Volume(P.Volume,0);
    TGuardValue<double> Range(P.RangeDamage,0);
    TGuardValue<bool> Crit(P.Crit,false),Secondary(P.Proc,true),Swing(P.IsMelee,false);
    TGuardValue<EVMSource> Source(P.DamageSource,EVMSource::BladeArt);
    S.Run.Stage=VM::Fight;
    S.Run.Leg=1;
    const FVector At=P.GetActorLocation()+FVector(150,0,0);
    auto& Mob=S.Foes;
    auto& K=P.Kit;
    constexpr float Life=5000;
    TArray<FVector> Targets;
    int32 Blade=INDEX_NONE,Checks=0,Errors=0;
    auto Check=[&](bool Pass,const TCHAR* What)
    {
        ++Checks;
        if(Pass) return;
        ++Errors;
        UE_LOG(LogTemp,Error,TEXT("VM BLADE POWER FAIL blade=%d %s"),Blade,What);
    };
    auto Reset=[&](int32 Id)
    {
        Blade=Id;
        K=FVMKit();
        K.HP=25;
        K.Damage=3; // Release already receives the complete rolled strength.
        K.Blade=Id;
        P.RangeDamage=0;
        P.HitQueue.Pending.Reset();
        S.Run.Remaining=10;
        S.Level.Solids.Reset();
        S.Level.Solids.Emplace(At+FVector(-1000,-140,-400),At+FVector(1000,-110,400));
        Mob.Reset();
        for(int32 I=0;I<13;++I)
        {
            auto& F=Mob.AddDefaulted_GetRef();
            F.Pos=At+FVector(45*I,0,-42);
            F.HP=F.MaxHP=Life;
            F.Attack=.15f;
            F.Arrival=1;
            F.Primer=VM::Heat;
            F.Reinforcement=1; // No loot or economy changes on an execution.
        }
        Mob[10].Pos=At+FVector(0,-170,-42);
        Mob[11].Pos=At+FVector(2600,0,-42);
        Mob[12].HP=0;
    };
    auto Strike=[&](){Release(P,Blade,0,At,1.f,Targets);};
    constexpr int32 Counts[]={8,8,5,8,1};
    static_assert(UE_ARRAY_COUNT(Counts)==UE_ARRAY_COUNT(VM::Blades));
    TSet<FString> Names,Rules;
    for(int32 Id=0;Id<int32(UE_ARRAY_COUNT(Counts));++Id)
    {
        Reset(Id);
        const auto& Card=Info(Id);
        Names.Add(Card.Name);
        Rules.Add(Card.Effect);
        Check(Card.Color && FCString::Strlen(Card.Name)<=16 && FCString::Strlen(Card.Effect)<60,TEXT("readable card"));
        auto& A=Mob[0];
        auto& B=Mob[1];
        auto& C=Mob[2];
        C.Boss=true;
        Mob[3].ControlLock=2;
        Strike();
        int32 Damaged=0;
        for(const auto& F:Mob) if(F.HP>0 && F.HP<Life) ++Damaged;
        Check(Targets.Num()==Counts[Id] && Damaged==Counts[Id] && Targets[0].Equals(At,.01),TEXT("bounded targets match FX"));
        Check(Mob[10].HP==Life && Mob[11].HP==Life && Mob[12].HP==0 && !Mob[10].Freeze &&
            !Mob[10].Slow && Mob[10].RecoilTravel.IsZero(),TEXT("solid cover, range and dead foes"));
        Check(A.Primer==VM::Heat && !K.WeakHits && !K.Frags && !K.BladeKills && P.Proc && !P.IsMelee,
            TEXT("no recursive hits or primary credit"));
        Check(VMRange::Active(S) || (K.Output.BladeDamage>0 && K.Output.BladeDamage==K.DamageDone &&
            K.Output.BladeDamage==K.Output.Melee && K.Output.Valid(K.DamageDone)),TEXT("melee owns each point once"));
        Check(!Mob[3].Freeze && Mob[3].Attack>0 && C.RecoilTravel.IsZero(),TEXT("control immunity and immovable boss"));
        switch(Id)
        {
        case 0: Check(K.HP==25 && K.Barrier==20 && A.HP==Life-100 && Mob[8].HP==Life,TEXT("siphon capped at 20 shield")); break;
        case 1: Check(A.HP==Life-155 && A.Freeze==1 && !A.Attack && C.Freeze==.25f &&
            A.RecoilTravel.Equals(FVector(350,0,0),.01) && B.RecoilTravel.X>0,TEXT("radial knockback and stun")); break;
        case 2: Check(A.HP==Life-160 && Mob[4].HP==A.HP && Mob[5].HP==Life,TEXT("five distinct arcs")); break;
        case 3: Check(A.HP==Life-115 && A.Freeze==2 && !A.Attack && A.Slow>0 && C.Freeze==.5f && C.ControlLock>6,
            TEXT("freeze and short boss interrupt")); break;
        case 4: Check(A.HP==Life-280 && A.Slow>0 && B.HP==Life,TEXT("single void strike")); break;
        }
    }
    Check(Names.Num()==5 && Rules.Num()==5,TEXT("distinct powers"));

    Reset(0);
    Mob.SetNum(2);
    Mob[0].HP=0;
    Release(P,Blade,0,At,1.5f,Targets);
    Check(Targets.Num()==1 && K.HP==25 && K.Barrier==5 && Mob[1].HP==Life-150,TEXT("fallen target, factor once, one drain"));
    K.HP=K.MaxHP()-1; K.Shield(FVMKit::BarrierCap);
    Strike();
    Check(K.HP==K.MaxHP()-1 && K.Barrier==FVMKit::BarrierCap,TEXT("shield cap"));
    K.HP=25; K.ClearBarrier();
    Mob[1].Pos=At+FVector(501,0,-42);
    Strike();
    Check(Targets.IsEmpty() && K.HP==25 && !K.Barrier,TEXT("no drain beyond five metres"));

    Reset(1);
    Mob[0].Perch=0;
    Mob[1].VaultRise=100;
    Mob[1].Attack=.5f;
    Strike();
    Check(Mob[0].RecoilTravel.IsZero() && Mob[1].RecoilTravel.IsZero() && Mob[1].Vaulting() && (Mob[1].Spent&1),
        TEXT("no displacement on perches or during vaults"));

    Reset(2);
    Mob.SetNum(5);
    Mob[0].HP=0;
    for(int32 I=1;I<5;++I) Mob[I].Pos=At+FVector(550*I,0,-42);
    S.Level.Solids.Emplace(At+FVector(1400,-90,-200),At+FVector(1410,90,200));
    Strike();
    Check(Targets.Num()==2 && Targets[0].Equals(At+FVector(550,0,0),.01) &&
        Targets[1].Equals(At+FVector(1100,0,0),.01) && Mob[3].HP==Life,TEXT("each jump checks sight from the last"));

    Reset(4);
    Mob[0].MaxHP=10000;
    Mob[0].HP=3000;
    Strike();
    Check(Mob[0].HP==2475,TEXT("missing health bonus without execution at exactly 30 percent"));
    Reset(4);
    Mob[0].Boss=true;
    Mob[0].MaxHP=10000;
    Mob[0].HP=2000;
    Strike();
    Check(Mob[0].HP==1160,TEXT("boss takes bonus damage instead of execution"));
    Reset(4);
    Mob[0].Type=1;
    Mob[0].Pos=At+FVector(0,0,-100);
    Mob[0].MaxHP=10000;
    Mob[0].HP=2999;
    Mob[0].Shield=Mob[0].MaxShield=700;
    Strike();
    Check(!Mob[0].HP && !Mob[0].Shield && K.DamageDone==3699 && !K.BladeKills &&
        (VMRange::Active(S) || (K.Frags==1 && S.Run.Remaining==9)),TEXT("execute armored target, no overkill credit"));

    Reset(0);
    K.HP=0;
    Strike();
    Check(Targets.IsEmpty() && !K.HP && !K.DamageDone,TEXT("no revival"));
    K.HP=25;
    Release(P,INDEX_NONE,0,At,1.f,Targets);
    Check(Targets.IsEmpty() && !K.DamageDone,TEXT("invalid blade"));
    Release(P,Blade,0,At,0.f,Targets);
    Check(Targets.IsEmpty() && !K.DamageDone,TEXT("zero strength"));
    S.Run.Stage=VM::Base;
    Strike();
    Check(Targets.IsEmpty() && !K.DamageDone,TEXT("outside combat"));
    for(auto& FX:S.Effects) if(auto* Actor=FX.Actor.Get()) Actor->Destroy();
    UE_LOG(LogTemp,Display,TEXT("VM BLADE POWER powers=%d checks=%d errors=%d"),Names.Num(),Checks,Errors);
    return Errors==0;
}
#endif
