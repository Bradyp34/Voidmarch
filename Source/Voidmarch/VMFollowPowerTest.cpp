#include "VMFollow.h"
#if !UE_BUILD_SHIPPING
#include "VMGame.h"
#include "Engine/World.h"

bool VMFollow::TestPower(AVMPilot& P)
{
    if(!P.State || !P.State->Test || !P.IsLocallyControlled() || P.GetNetMode()!=NM_Standalone ||
        P.State->Team().Num()!=1) return false;
    auto& S=*P.State;
    TGuardValue<FVMKit> Kit(P.Kit,FVMKit());
    TGuardValue<FVMRun> Run(S.Run,FVMRun());
    TGuardValue<FVMLevel> Level(S.Level,FVMLevel());
    TGuardValue<TArray<FVMFoe>> Foes(S.Foes,{});
    TGuardValue<TArray<FVMEffect>> Effects(S.Effects,{});
    TGuardValue<float> Clock(S.RunClock,10),Volume(P.Volume,0),Mark(P.HitMark,0),Shown(P.ShownDamage,0);
    TGuardValue<float> Buff(P.Buff,0),Guard(P.Guard,0),Rush(P.Rush,0),Energy(P.Energy,0);
    TGuardValue<float> Skill(P.Skill,0),Grenade(P.Grenade,0),DashWait(P.DashCooldown,0),Next(P.NextReaction,0);
    TGuardValue<int32> Bursts(P.ReactionBursts,0);
    TGuardValue<bool> Crit(P.Crit,false),Secondary(P.Proc,true);
    S.Run.Stage=VM::Fight;
    S.Run.World=0;
    S.Run.Leg=5;
    S.Run.WaveBand=3;
    const FVector Here=P.Origin();
    auto& K=P.Kit;
    auto& Mob=S.Foes;
    constexpr float Life=5000;
    int32 Id=INDEX_NONE,Checks=0,Errors=0;
    auto Check=[&](bool Good,const TCHAR* Label)
    {
        ++Checks;
        if(Good) return;
        ++Errors;
        UE_LOG(LogTemp,Error,TEXT("VM FOLLOW POWER FAIL id=%d %s"),Id,Label);
    };
    auto Reset=[&](int32 Path)
    {
        Id=Path;
        K=FVMKit();
        K.Op=Id/2;
        K.Path=Id%2;
        K.Rank=1;
        K.Ammo=1;
        K.HP=25;
        P.Buff=P.Guard=P.Rush=P.Energy=0;
        P.Skill=14;
        P.Grenade=7;
        P.DashCooldown=2;
        S.Level.Solids.Reset();
        Mob.Reset();
        // The fourth target is also close enough to hit, but behind a wall.
        S.Level.Solids.Add(FBox(Here+FVector(420,-800,-500),Here+FVector(430,800,500)));
        for(float X:{200.f,300.f,400.f,450.f})
        {
            auto& F=Mob.AddDefaulted_GetRef();
            F.Pos=Here+FVector(X,0,-42);
            F.HP=F.MaxHP=Life;
            F.Attack=.6f;
            F.Primer=VM::Cold;
            F.PrimeUntil=12;
        }
    };
    auto Strike=[&]()
    {
        const auto Move=Info(Id).Action;
        const bool Hit=Move==Shot || Move==Eye || Move==Melee;
        Apply(P,Id,Hit?Here+FVector(200,0,0):Here,Hit?0:INDEX_NONE);
    };
    static_assert(Count==2*UE_ARRAY_COUNT(VM::Ops));
    for(int32 I=0;I<Count;++I)
    {
        Reset(I);
        auto& A=Mob[0];
        auto& B=Mob[1];
        auto& C=Mob[2];
        const auto& Hidden=Mob[3];
        if(I==0 || I==1 || I==8 || I==10 || I==15 || I==20 || I==25) C.Boss=true;
        if(I==7){B.Burn=1; B.ElementMarks=1;}
        if(I==14){B.Slow=1; C.Freeze=1;}
        if(I==21) B.HP=Life*.4f;
        Strike();
        Check(Hidden.HP==Life && !Hidden.Freeze && !Hidden.RootTime && !Hidden.Slow &&
            !Hidden.Burn && Hidden.Attack==.6f && Hidden.RecoilTravel.IsZero(),TEXT("solid cover"));
        Check(P.Proc && !P.ReactionBursts && A.Primer==VM::Cold && A.PrimeUntil==12 &&
            !K.WeakHits && !K.Frags,TEXT("no reaction, weak hit or recursive kill"));
        switch(I)
        {
        case 0: Check(A.HP==Life-210 && B.RecoilTravel.X>0 && C.RecoilTravel.IsZero(),TEXT("cone knocks back regular foes")); break;
        case 1: Check(P.Guard==2 && A.Attack==0 && A.Wait>=.9f && C.Attack==.6f,TEXT("interrupt preserves boss attack")); break;
        case 2: Check(K.HP==25 && K.Barrier==28 && P.Guard==1.6f,TEXT("solo triage")); break;
        case 3: Check(P.Buff==4 && K.Ammo==11,TEXT("adrenaline and 30 percent refill")); break;
        case 4: Check(!P.DashCooldown && P.Rush==4 && P.Energy==1,TEXT("restore dash and sprint")); break;
        case 5: Check(P.Grenade==1 && P.Guard==2,TEXT("ordnance recharge")); break;
        case 6: Check(A.Burn>0 && C.Burn>0 && C.HP<Life,TEXT("fire blast")); break;
        case 7: Check(A.Burn>0 && FMath::IsNearlyEqual(Life-B.HP,2*(Life-A.HP),.01f),TEXT("double damage against burning")); break;
        case 8: Check(B.RecoilTravel.X<0 && B.RootTime==2 && C.RootTime==.5f && C.RecoilTravel.IsZero(),TEXT("pull and root")); break;
        case 9: Check(A.Slow>0 && C.HP==Life-130 && K.HP==25 && K.Barrier==18,TEXT("shield per void hit")); break;
        case 10: Check(A.HP==Life-95 && A.Freeze==1.25f && A.RecoilTravel.X>0 &&
            C.RecoilTravel.IsZero() && C.Freeze==.3125f,TEXT("shock push and stun")); break;
        case 11: Check(P.Guard==2.5f && K.HP==25 && K.Barrier==12,TEXT("personal guard and shield")); break;
        case 12: Check(A.HP==Life-140 && B.HP==A.HP && C.HP==A.HP,TEXT("distinct lightning contacts")); break;
        case 13: Check(A.HP==Life-110 && C.HP==A.HP && P.Skill==11,TEXT("one second per shock hit")); break;
        case 14: Check(A.HP==Life-135 && B.HP==Life-270 && C.HP==B.HP,TEXT("double damage on slow or freeze")); break;
        case 15: Check(A.Freeze==2.4f && C.Freeze==.6f && C.ControlLock>6,TEXT("freeze and boss resistance")); break;
        case 16: Check(A.HP==Life-210 && C.HP==A.HP && C.Slow>0 && K.Ammo==9,TEXT("void line and quarter magazine")); break;
        case 17: Check(P.Guard==2 && P.Buff==4,TEXT("stealth guard and attack buff")); break;
        case 18: Check(A.HP==Life-180 && C.HP==A.HP,TEXT("shock sweep")); break;
        case 19: Check(K.Ammo==K.MaxAmmo() && P.Guard==1,TEXT("full reload and guard")); break;
        case 20: Check(A.RootTime==2 && C.RootTime==.5f && K.HP==25 && K.Barrier==15,TEXT("root and shield")); break;
        case 21: Check(A.HP==Life-100 && B.HP==Life*.4f-200 && B.Burn>0,TEXT("poison against wounded foes")); break;
        case 22: Check(A.HP==Life-400 && B.HP==Life && P.Skill==14,TEXT("single target survives, no refund")); break;
        case 23: Check(A.HP==Life-170 && C.HP==A.HP,TEXT("three distant shots")); break;
        case 24: Check(P.Grenade==3 && P.Energy==1,TEXT("restore charges and stamina")); break;
        case 25: Check(A.Freeze==2 && C.Freeze==.5f && C.HP==Life-100,TEXT("freeze line")); break;
        case 26: Check(K.HP==25 && K.Barrier==50 && P.Guard==1,TEXT("double shield below half")); break;
        case 27: Check(A.Burn>0 && C.Burn>0 && P.Rush==3,TEXT("flame cone and sprint")); break;
        default: Check(false,TEXT("untested class path"));
        }
    }

    // Distinguish aimed attacks from radial ones and enforce actual target budgets.
    for(int32 I:{0,16,18,25,27})
    {
        Reset(I);
        Mob[1].Pos=Here+FVector(-250,0,-42);
        Mob[2].Pos=Here+FVector(0,250,-42);
        Strike();
        Check((Mob[1].HP<Life)==(I==18) && (Mob[2].HP<Life)==(I==18),TEXT("behind and beside pilot"));
    }
    for(int32 I:{12,13,23})
    {
        Reset(I);
        S.Level.Solids.Reset();
        Mob.AddDefaulted(2);
        for(int32 J=0;J<Mob.Num();++J)
        {
            Mob[J].Pos=Here+FVector(150+J*90,0,-42);
            Mob[J].HP=Mob[J].MaxHP=Life;
        }
        if(I==12) Mob[5].Shield=Mob[5].MaxShield=2000;
        Strike();
        if(I==12) Check(Mob[5].Shield<2000 && Mob[0].HP<Life,TEXT("chain prioritizes shield"));
        if(I==13) Check(P.Skill==10 && Mob[3].HP<Life && Mob[4].HP==Life,TEXT("four closest"));
        if(I==23) Check(Mob[2].HP==Life && Mob[3].HP<Life && Mob[5].HP<Life,TEXT("three farthest"));
        int32 Contacts=0;
        for(const auto& F:Mob) if(F.HP<Life || F.Shield<F.MaxShield) ++Contacts;
        Check(Contacts==(I==23?3:4),TEXT("target cap"));
    }
    for(int32 I:{8,10,15,20,25})
    {
        Reset(I);
        Mob[1].ControlLock=1;
        Strike();
        Check(!Mob[1].Freeze && !Mob[1].RootTime,TEXT("control immunity"));
    }
    Reset(11);
    P.Guard=6;
    Strike();
    Check(P.Guard==8.5f && K.HP==25 && K.Barrier==12,TEXT("extend a fresh Shield field"));
    P.Guard=8;
    Strike();
    Check(P.Guard==8.5f,TEXT("bound repeated guard extensions"));
    P.Guard=10;
    Strike();
    Check(P.Guard==10,TEXT("preserve longer protection"));
    Reset(22);
    // The shot has already been confirmed by the host. Here the target's
    // body is behind a low wall but an eye above the wall is exposed.
    S.Level.Solids.Add(FBox(Here+FVector(145,-90,-100),Here+FVector(155,90,3)));
    Check(!S.Clear(Here,Here+FVector(200,0,0)) && S.Clear(Here,Here+FVector(200,0,25)),
        TEXT("eye visible over low cover"));
    Strike();
    Check(Mob[0].HP==Life-400 && Mob[1].HP==Life,TEXT("confirmed eye hit over cover"));
    Apply(P,23,Here,INDEX_NONE);
    Check(Mob[0].HP==Life-400 && Mob[1].HP==Life,TEXT("indirect shots still respect cover"));
    Reset(22);
    Mob[0].HP=0;
    Strike();
    Check(P.Skill==9 && !K.Frags && Mob[1].HP==Life,TEXT("refund when the opener already killed the target"));
    Reset(22);
    Mob[0].HP=100;
    Mob[0].Reinforcement=1; // no loot, no economy mutation
    S.Run.Remaining=4;
    Strike();
    Check(P.Skill==9 && K.Frags==1 && K.DamageDone==100 && S.Run.Remaining==3,TEXT("credit one follow-up kill"));
    Reset(26);
    K.HP=K.MaxHP()*.5f;
    Strike();
    Check(K.HP==K.MaxHP()*.5f && K.Barrier==25,TEXT("regular shield at half HP"));
    Reset(5);
    P.Grenade=1;
    P.Guard=4;
    Strike();
    Check(!P.Grenade && P.Guard==4,TEXT("cooldown floor and stronger guard preserved"));
    Reset(0);
    K.HP=0;
    Strike();
    K.HP=25;
    S.Run.Stage=VM::Gate;
    Strike();
    S.Run.Stage=VM::Fight;
    Check(!K.DamageDone && Mob[0].RecoilTravel.IsZero(),TEXT("downed and out of combat"));

    // Team() includes only possessed pawns on the authority. Spawn a transient
    // second pilot for these synchronous cases and remove it before the next tick.
    FActorSpawnParameters Params;
    Params.ObjectFlags|=RF_Transient;
    Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    const FVector Nearby=P.GetActorLocation()+FVector(0,200,0);
    auto* Ally=S.GetWorld()->SpawnActor<AVMPilot>(Nearby,FRotator::ZeroRotator,Params);
    if(Ally) Ally->SpawnDefaultController();
    const bool Joined=Ally && S.Team().Contains(Ally);
    Check(Joined,TEXT("support fixture joined"));
    if(Joined)
    {
        for(int32 I:{2,3,11,20,24})
        {
            Reset(I);
            Ally->Kit=FVMKit();
            Ally->Kit.Ammo=1;
            Ally->Kit.HP=5;
            Ally->Guard=Ally->Energy=Ally->Buff=0;
            Ally->Grenade=7;
            Strike();
            if(I==2) Check(K.HP==25 && !P.Guard && Ally->Kit.HP==5 && Ally->Kit.Barrier==28 && Ally->Guard==1.6f,TEXT("triage selects weaker ally"));
            if(I==3) Check(Ally->Buff==4 && Ally->Kit.Ammo==11,TEXT("ally refill"));
            if(I==11) Check(Ally->Kit.HP==5 && Ally->Kit.Barrier==12 && Ally->Guard==2.5f,TEXT("ally shield"));
            if(I==20) Check(Ally->Kit.HP==5 && Ally->Kit.Barrier==15,TEXT("ally protection"));
            if(I==24) Check(Ally->Grenade==3 && Ally->Energy==1,TEXT("ally stamina and recharge"));
            Ally->Kit.HP=0; Ally->Kit.ClearBarrier();
            Ally->Guard=Ally->Energy=Ally->Buff=0;
            Ally->Grenade=7;
            Ally->Kit.Ammo=1;
            Strike();
            Check(!Ally->Kit.HP && !Ally->Kit.Barrier && !Ally->Guard && !Ally->Energy && !Ally->Buff &&
                Ally->Grenade==7 && Ally->Kit.Ammo==1,TEXT("downed members excluded"));
        }
        Reset(2);
        S.Level.Solids.Add(FBox(Here+FVector(-90,85,-100),Here+FVector(90,95,100)));
        Ally->Kit.HP=1;
        Strike();
        Check(Ally->Kit.HP==1 && K.HP==25 && K.Barrier==28,TEXT("triage respects cover"));
        Reset(24);
        S.Level.Solids.Add(FBox(Here+FVector(-90,85,-100),Here+FVector(90,95,100)));
        Strike();
        Check(!Ally->Energy && Ally->Grenade==7 && P.Energy==1 && P.Grenade==3,TEXT("mesh link respects cover"));
        Reset(24);
        Ally->SetActorLocation(Nearby+FVector(0,900,0),false,nullptr,ETeleportType::TeleportPhysics);
        Strike();
        Check(!Ally->Energy && Ally->Grenade==7,TEXT("mesh link excludes pilots beyond ten metres"));
        Reset(2);
        Ally->SetActorLocation(Nearby+FVector(0,2000,0),false,nullptr,ETeleportType::TeleportPhysics);
        Ally->Kit.HP=1;
        Strike();
        Check(Ally->Kit.HP==1 && K.HP==25 && K.Barrier==28,TEXT("triage excludes distant teammate"));
    }
    if(Ally) Ally->Destroy();
    for(auto& FX:S.Effects) if(auto* Actor=FX.Actor.Get()) Actor->Destroy();
    UE_LOG(LogTemp,Display,TEXT("VM FOLLOW POWER paths=%d checks=%d errors=%d"),Count,Checks,Errors);
    return Errors==0;
}
#endif
