#include "VMPeriodicTest.h"
#if !UE_BUILD_SHIPPING
#include "VMGame.h"

bool VMPeriodic::Test(AVMPilot& P)
{
    if(!P.State || !P.State->Test || P.GetNetMode()!=NM_Standalone || !P.HasAuthority()) return false;
    auto& S=*P.State;
    TGuardValue<FVMRun> Run(S.Run,FVMRun());
    TGuardValue<FVMKit> Kit(P.Kit,FVMKit());
    TGuardValue<TArray<FVMFoe>> Foes(S.Foes,{});
    TGuardValue<int32> Pending(S.Pending,0);
    TGuardValue<VMHit::FQueue> Queue(P.HitQueue,{});
    TGuardValue<TArray<VMHit::FNumber>> Numbers(P.HitNumbers,{});
    TGuardValue<bool> Proc(P.Proc,false),Fresh(P.FirstShot,false),Blade(P.IsMelee,false),Crit(P.Crit,false);
    TGuardValue<float> Volume(P.Volume,0),Buff(P.Buff,0),Mark(P.HitMark,0),Shown(P.ShownDamage,0);
    TGuardValue<EVMSource> Source(P.DamageSource,EVMSource::Gun);
    S.Run.Stage=VM::Fight; S.Run.World=0; S.Run.Leg=1;
    auto& F=S.Foes.AddDefaulted_GetRef();
    auto Prepare=[&](){
        P.Kit=FVMKit();
        P.FirstShot=false;
        VMHit::Reset(P);
        F=FVMFoe();
        F.HP=F.MaxHP=5000;
        F.Pos=S.Level.Start;
        F.Arrival=1;
        F.Wait=F.Freeze=20;
        F.Reinforcement=1;
        S.Run.Remaining=1;
    };
    int Checks=0,Errors=0;
    auto Check=[&](bool Pass,const TCHAR* What){
        ++Checks;
        if(!Pass)
        {
            ++Errors;
            UE_LOG(LogTemp,Error,TEXT("VM PERIODIC FAIL %s effects=%d burn=%.4f tick=%.4f"),
                What,P.Kit.Output.Effects,F.Burn,F.BurnTick);
        }
    };

    // Both single-hit durations must pay in full across a hitch and a freeze.
    for(int Element:{VM::Heat,VM::Toxic})
    for(int Rate:{1,30,60,144})
    {
        Prepare();
        S.DamageFoe(0,10,Element,&P);
        for(int Frame=0;Frame<Rate*3;++Frame) S.Simulate(1.f/Rate);
        const int Ticks=Element==VM::Heat?11:6;
        Check(P.Kit.Output.Effects==Ticks*3 && F.Freeze>0 && !F.Burn && !F.BurnTick && !(F.ElementMarks&3),
            TEXT("full duration while frozen"));
    }
    // Fifteen hits in a second, all faster than either first tick.
    for(int Element:{VM::Heat,VM::Toxic})
    {
        Prepare();
        F.Freeze=0; F.RootTime=5;
        for(int Frame=0;Frame<60;++Frame)
        {
            if(Frame%4==0) S.DamageFoe(0,10,Element,&P);
            S.Simulate(1.f/60);
        }
        Check(F.Burn>1 && P.Kit.Output.Effects==12,TEXT("sustained fire never postpones a tick"));
    }

    Prepare();
    S.DamageFoe(0,10,VM::Toxic,nullptr);
    S.Simulate(.2f);
    P.Kit.Damage=2;
    S.DamageFoe(0,10,VM::Heat,&P);
    P.Kit.Damage=1;
    P.Kit.Relics=1<<3;
    P.FirstShot=true;
    S.Simulate(.05f);
    Check(P.Kit.Output.Effects==6 && F.Instigator.Get()==&P && (F.ElementMarks&3)==1 &&
        P.HitQueue.Pending.ContainsByPredicate([](const FVMHitReceipt& H){
            return (H.Flags&VMHit::Periodic) && H.Element==VM::Heat && H.Damage==6;
        }),TEXT("latest owner, element and applied power preserve the pulse interval"));
    Check(P.FirstShot && !P.Proc && F.Freeze>10 && !P.Kit.WeakHits,TEXT("no weapon or first-round triggers"));
    S.DamageFoe(0,10,VM::Toxic,nullptr);
    const float Before=F.HP;
    S.Simulate(2);
    Check(F.HP==Before-18 && P.Kit.Output.Effects==6 && !F.Burn && !F.Instigator.IsValid(),
        TEXT("unowned damage ends cleanly without crediting a previous pilot"));

    Prepare();
    S.DamageFoe(0,10,VM::Toxic,&P);
    F.HP=4;
    S.Simulate(1);
    Check(P.Kit.Output.Effects==4 && P.Kit.Frags==1 && S.Run.Remaining==0 && !F.HP && !F.Burn,
        TEXT("a lethal tick stops catch-up damage"));
    Prepare();
    TGuardValue<float> Skill(P.Skill,9.f);
    P.Kit.Op=12; P.Kit.Trait=1; P.Kit.Frags=3;
    P.Kit.HP=80;
    S.DamageFoe(0,10,VM::Toxic,&P);
    F.HP=1;
    S.Simulate(.25f);
    Check(P.Kit.Frags==4 && P.Skill==7 && !P.Proc,TEXT("lethal toxin activates Conduit once"));
    UE_LOG(LogTemp,Display,TEXT("VM PERIODIC checks=%d errors=%d"),Checks,Errors);
    return !Errors;
}
#endif
