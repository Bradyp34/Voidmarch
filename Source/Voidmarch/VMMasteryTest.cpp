#include "VMMastery.h"
#if !UE_BUILD_SHIPPING
#include "VMBuild.h"
#include "VMGame.h"
#include "VMMasteryArt.h"
#include "Engine/World.h"

bool VMMastery::Test(AVMPilot& P)
{
    if(!P.State || !P.State->Test || P.GetNetMode()!=NM_Standalone || P.State->Team().Num()!=1) return false;
    auto& S=*P.State;
    TGuardValue<FVMKit> Kit(P.Kit,FVMKit());
    TGuardValue<FVMRun> Run(S.Run,FVMRun());
    TGuardValue<FVMLevel> Level(S.Level,FVMLevel());
    TGuardValue<TArray<FVMFoe>> Foes(S.Foes,{});
    TGuardValue<TArray<FVMEffect>> Effects(S.Effects,{});
    TGuardValue<TSharedPtr<VMImpact::FPool>> Pool(S.ImpactPool,{});
    TGuardValue<TSharedPtr<FView>> View(S.MasteryView,{});
    TGuardValue<decltype(P.LastMastery)> Masteries(P.LastMastery,{});
    TGuardValue<decltype(P.LastGrowth)> Growth(P.LastGrowth,{});
    TGuardValue<VMHit::FQueue> Hits(P.HitQueue,{});
    TGuardValue<TArray<VMHit::FNumber>> Numbers(P.HitNumbers,{});
    TGuardValue<float> Age(S.FightAge,0),Volume(P.Volume,0),Mark(P.HitMark,0),Shown(P.ShownDamage,0);
    TGuardValue<float> Buff(P.Buff,0),Guard(P.Guard,0),Reload(P.Reload,0),DashWait(P.DashCooldown,0);
    TGuardValue<float> Grenade(P.Grenade,0),Awake(P.AwakeTime,0),Flash(P.AwakeFlash,0);
    TGuardValue<int32> Last(P.AwakeLast,INDEX_NONE);
    TGuardValue<decltype(P.MasteryLast)> Receipt(P.MasteryLast,0);
    TGuardValue<decltype(P.MasteryFlash)> Blink(P.MasteryFlash,0);
    TGuardValue<bool> Crit(P.Crit,false),Chain(P.Proc,false),Melee(P.IsMelee,false);
    TGuardValue<EVMSource> Source(P.DamageSource,EVMSource::Gun);
    auto& K=P.Kit;
    auto& Mob=S.Foes;
    const FVector Here=P.GetActorLocation();
    S.Run.Stage=VM::Fight;
    S.Run.World=2;
    S.Run.Leg=5;
    S.Run.WaveBand=3;
    int Checks=0,Errors=0;
    auto Check=[&](bool OK,const TCHAR* Label)
    {
        ++Checks;
        if(OK) return;
        ++Errors;
        UE_LOG(LogTemp,Error,TEXT("VM MASTERY GAME FAIL %s check=%d damage=%d"),Label,Checks,K.DamageDone);
    };
    constexpr int Tree=VMSurge::Spool;
    auto Prepare=[&](int Path,int Rank)
    {
        K=FVMKit();
        K.Op=1; K.HP=50; K.Damage=1.25f;
        K.Surges=(1<<Tree)|(1<<VMSurge::Sun);
        K.Growth.Init(0,VMBuild::Class+1);
        K.Growth[Tree]=(1<<0)|(1<<1)|(1<<3)|(1<<7)|(1<<8)|(1<<11)|(1<<14)|(1<<15)|(1<<18)|
            (Path<<21)|(Rank==2?1<<23:0);
        S.FightAge=P.DashCooldown=P.Reload=0;
        P.LastMastery.Reset();
        Mob.Reset();
        S.Level.Solids.Reset();
        S.Level.Solids.Add(FBox(Here+FVector(680,-500,-500),Here+FVector(690,500,500)));
        // Inactive, hidden and out-of-range targets have more HP than the
        // candidates. Equal-strength enemies are ordered farthest first.
        constexpr int Range[]={400,250,150,500,85,820,-1500,90};
        constexpr int Life[]={6000,6000,4000,3400,9000,10000,11000,0};
        for(int I=0;I<8;++I)
        {
            auto& F=Mob.AddDefaulted_GetRef();
            F.Pos=Here+FVector(Range[I],0,-42);
            F.Arrival=I==4?.1f:1.f;
            F.HP=F.MaxHP=Life[I];
        }
    };
    for(int Rank=1;Rank<=2;++Rank)
    {
        Prepare(1,Rank);
        K.Relics=1<<7;
        K.Awakened=8;
        Trigger(P,Tree,Here);
        const int Bolt=Rank==1?300:525;
        Check(K.DamageDone==Bolt && Mob[1].HP==6000-Bolt,TEXT("strongest visible target and near tie break"));
        Check(!P.Proc && P.DamageSource==EVMSource::Gun && K.Output.Effects==Bolt && !P.AwakeTime,
              TEXT("secondary damage and source restored"));
        S.FightAge=3.99f;
        Trigger(P,Tree,Here);
        Check(K.DamageDone==Bolt,TEXT("bolt cooldown"));
        S.FightAge=4;
        Mob[2].Shield=3000;
        Trigger(P,Tree,Here);
        Check(Mob[2].Shield<3000 && Mob[0].HP==6000,TEXT("shield counts toward strength"));

        Prepare(2,Rank);
        K.Mag=1.03f;
        const int Cap=K.MaxAmmo();
        K.Ammo=Cap;
        Trigger(P,Tree,Here);
        P.Reload=.8f;
        P.DashCooldown=2;
        K.Ammo=0;
        Trigger(P,Tree,Here);
        const int Rounds=Rank==1?(Cap+3)/4:(Cap+1)/2;
        Check(!P.DashCooldown && K.Ammo==Rounds && P.Reload==.8f,TEXT("full magazine did not spend charge, reload retained"));
        P.DashCooldown=2;
        S.FightAge=(Rank==1?6.f:4.f)-.01f;
        Trigger(P,Tree,Here);
        Check(P.DashCooldown==2 && K.Ammo==Rounds,TEXT("mobility cooldown"));
        K.Ammo=Cap-1;
        S.FightAge=Rank==1?6.f:4.f;
        Trigger(P,Tree,Here);
        Check(!P.DashCooldown && K.Ammo==Cap,TEXT("mobility capacity"));
        K.Growth[VMSurge::Sun]=K.Growth[Tree];
        P.DashCooldown=2;
        VMMastery::Trigger(P,VMSurge::Sun,Here);
        Check(!P.DashCooldown && K.Ammo==Cap,TEXT("independent trees and dash only"));

        Prepare(3,Rank);
        Trigger(P,Tree,Here);
        const int Drain=Rank==1?75:125,Ward=Rank==1?15:27;
        Check(K.HP==50 && K.Barrier==Ward && K.Output.Effects==3*Drain && Mob[3].HP==3400 &&
            Mob[0].HP==6000-Drain && Mob[1].HP==6000-Drain && Mob[2].HP==4000-Drain &&
            Mob[2].Slow>0,TEXT("three unique drains, void slow and solo shield"));
        S.FightAge=3.99f;
        Trigger(P,Tree,Here);
        Check(K.HP==50 && K.Barrier==Ward && K.DamageDone==Drain*3,TEXT("drain cooldown"));
        S.FightAge=4;
        K.HP=K.MaxHP()-1; K.Shield(FVMKit::BarrierCap);
        Trigger(P,Tree,Here);
        Check(K.HP==K.MaxHP()-1 && K.Barrier==FVMKit::BarrierCap && K.DamageDone==Drain*6,TEXT("drain shield cap"));
    }

    Prepare(1,1);
    S.Run.WaveBand=0;
    Trigger(P,Tree,Here);
    S.Run.WaveBand=3;
    S.Run.Countdown=1;
    Trigger(P,Tree,Here);
    S.Run.Countdown=0;
    S.Run.Stage=VM::Gate;
    Trigger(P,Tree,Here);
    S.Run.Stage=VM::Fight;
    K.HP=0;
    Trigger(P,Tree,Here);
    K.HP=50;
    K.Surges=0;
    Trigger(P,Tree,Here);
    K.Surges=1<<Tree;
    Trigger(P,INDEX_NONE,Here);
    Trigger(P,VMBuild::Class+1,Here);
    VMMastery::Trigger(P,VMSurge::Sun,Here);
    for(int I=0;I<4;++I) Mob[I].Arrival=0;
    Trigger(P,Tree,Here);
    Check(!K.DamageDone,TEXT("reject inactive, unowned, hidden and unready targets"));
    Mob[0].Arrival=1;
    Trigger(P,Tree,Here);
    Check(K.DamageDone==300,TEXT("failed attempts leave the bolt ready"));

    Prepare(3,1);
    for(int I=0;I<4;++I) Mob[I].Arrival=0;
    Trigger(P,Tree,Here);
    Check(K.HP==50 && !K.Barrier && !K.DamageDone,TEXT("no shield from empty drain"));
    Mob[0].Arrival=1;
    Trigger(P,Tree,Here);
    Check(K.HP==50 && K.Barrier==5 && K.DamageDone==75,TEXT("one drain shields once"));

    FActorSpawnParameters Params;
    Params.ObjectFlags|=RF_Transient;
    Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    const FVector Nearby=Here+FVector(0,200,0);
    auto* Ally=S.GetWorld()->SpawnActor<AVMPilot>(Nearby,FRotator::ZeroRotator,Params);
    if(Ally) Ally->SpawnDefaultController();
    const bool Joined=Ally && S.Team().Contains(Ally);
    Check(Joined,TEXT("support fixture joined"));
    if(Joined)
    {
        Prepare(3,2);
        Ally->Kit=FVMKit();
        Ally->Kit.HP=56; // 40% of 140, lower than the Mender's 50/115.
        Trigger(P,Tree,Here);
        Check(K.HP==50 && Ally->Kit.HP==56 && Ally->Kit.Barrier==27 && !Ally->Kit.DamageDone,TEXT("lowest fraction and caster credit"));
        Prepare(3,2);
        Ally->Kit.HP=0; Ally->Kit.ClearBarrier();
        Trigger(P,Tree,Here);
        Check(!Ally->Kit.HP && !Ally->Kit.Barrier && K.HP==50 && K.Barrier==27,TEXT("no revival"));
        Prepare(3,2);
        Ally->Kit.HP=10;
        S.Level.Solids.Add(FBox(Here+FVector(-100,85,-100),Here+FVector(100,95,100)));
        Trigger(P,Tree,Here);
        Check(Ally->Kit.HP==10 && !Ally->Kit.Barrier && K.HP==50 && K.Barrier==27,TEXT("support respects cover"));
        Prepare(3,2);
        Ally->SetActorLocation(Here+FVector(0,1210,0),false,nullptr,ETeleportType::TeleportPhysics);
        Trigger(P,Tree,Here);
        Check(Ally->Kit.HP==10 && !Ally->Kit.Barrier && K.HP==50 && K.Barrier==27,TEXT("support radius"));
    }
    if(Ally) Ally->Destroy();

    // The real class hook fires inside the existing proc guard. Only the
    // bolt can reach this enemy beyond the normal class and fire bursts.
    Prepare(1,2);
    K.Path=1; K.Rank=2; K.Evolution=1;
    K.Growth[VMBuild::Class]=K.Growth[Tree];
    Mob.SetNum(1);
    Mob[0].Pos=Here+FVector(-1100,0,-42);
    VMBuild::Activate(P,VMBuild::Class,Here);
    Check(Mob[0].HP==6000-525 && K.Output.Effects==525 && !P.Proc,TEXT("class activation dispatch"));

    Reset(S);
    for(auto& FX:S.Effects) if(auto* Actor=FX.Actor.Get()) Actor->Destroy();
    UE_LOG(LogTemp,Display,TEXT("VM MASTERY GAME paths=3 ranks=2 checks=%d errors=%d"),Checks,Errors);
    return !Errors;
}
#endif
