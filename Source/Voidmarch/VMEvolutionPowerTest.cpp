#include "VMEvolution.h"
#if !UE_BUILD_SHIPPING
#include "VMGame.h"
#include "VMFollow.h"
#include "Engine/World.h"

bool VMEvolution::TestPower(AVMPilot& P)
{
    if(!P.State || !P.State->Test || !P.IsLocallyControlled() || P.GetNetMode()!=NM_Standalone ||
        P.State->Team().Num()!=1) return false;
    auto& S=*P.State;
    TGuardValue<FVMKit> Kit(P.Kit,FVMKit());
    TGuardValue<FVMRun> Run(S.Run,FVMRun());
    TGuardValue<FVMLevel> Level(S.Level,FVMLevel());
    TGuardValue<TArray<FVMFoe>> Foes(S.Foes,{});
    TGuardValue<TArray<FVMEffect>> Effects(S.Effects,{});
    TGuardValue<TSharedPtr<VMImpact::FPool>> Pool(S.ImpactPool,{});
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
    int Id=0,Contact=INDEX_NONE,Checks=0,Errors=0;
    FVector At=Here;
    auto Check=[&](bool Good,const TCHAR* Label)
    {
        ++Checks;
        if(Good) return;
        ++Errors;
        UE_LOG(LogTemp,Error,TEXT("VM EVOLUTION POWER FAIL move=%d choice=%d rank=%d %s"),Id,K.Evolution,K.Rank,Label);
    };
    auto Reset=[&](int Branch,int Rank=2)
    {
        Id=Branch/2;
        K=FVMKit();
        K.Op=Id/2;
        K.Path=Id%2;
        K.Evolution=1+Branch%2;
        K.Rank=Rank;
        K.HP=10;
        K.Ammo=1;
        P.Buff=P.Guard=P.Rush=P.Energy=0;
        P.Skill=14;
        P.Grenade=15;
        P.DashCooldown=2;
        S.Level.Solids.Reset();
        S.Level.Solids.Add(FBox(Here+FVector(625,-800,-500),Here+FVector(630,800,500)));
        Mob.Reset();
        for(int I=0;I<7;++I)
        {
            auto& F=Mob.AddDefaulted_GetRef();
            F.Pos=Here+FVector(150+80*I,0,-42);
            if(I==6) F.Pos=Here+FVector(675,0,-42);
            F.HP=F.MaxHP=I==1?7000:I==5?12000:10000;
            F.Primer=VM::Cold;
            F.PrimeUntil=12;
            F.Attack=.6f;
        }
        const auto Need=VMFollow::Info(Id).Action;
        Contact=Need==VMFollow::Melee || Need==VMFollow::Eye || Need==VMFollow::Shot?0:INDEX_NONE;
        At=Contact<0?Here:Here+FVector(150,0,0);
    };
    auto Strike=[&](){Apply(P,Id,At,Contact);};
    TSet<FString> Names;
    for(int B=0;B<VMFollow::Count*2;++B)
    {
        for(int Rank:{2,3})
        {
            Reset(B,Rank);
            const bool Max=Rank==3;
            const auto& Card=Info(Id,K.Evolution,Rank);
            Check(*Card.Name && *Card.Effect && FCString::Strlen(Card.Name)<=16 &&
                FCString::Strlen(Card.Effect)<=72 && Card.Color && Card.Style>=0 &&
                Card.Style<=VMFollow::Shield,TEXT("readable card"));
            Names.Add(FString(Card.Name));
            // Run the actual base move before its branch so status-dependent
            // bonuses must work with the opener that earns them.
            VMFollow::Apply(P,Id,At,Contact);
            float Before[6];
            for(int I=0;I<6;++I) Before[I]=Mob[I].HP;
            const int Ammo=K.Ammo;
            const float HP=K.HP;
            // Support openers already protect the pilot before their branch.
            const float OpeningShield=K.Barrier;
            Strike();
            auto Granted=[&](float Amount)
            {
                return K.HP==HP && K.Barrier==FMath::Min(FVMKit::BarrierCap,OpeningShield+Amount);
            };
            const auto& A=Mob[0];
            const auto& Z=Mob[5];
            const auto& Hidden=Mob[6];
            int Struck=0;
            for(int I=0;I<6;++I) Struck+=int(Mob[I].HP<Before[I]);
            Check(Hidden.HP==Hidden.MaxHP && Hidden.Attack==.6f && !Hidden.Burn && !Hidden.Slow &&
                !Hidden.RootTime && !Hidden.Freeze && Hidden.RecoilTravel.IsZero(),TEXT("solid cover"));
            Check(P.Proc && !P.ReactionBursts && !K.WeakHits && !K.Frags &&
                A.Primer==VM::Cold && A.PrimeUntil==12,TEXT("no secondary reactions"));
            auto Loss=[&](int I,float Damage){return FMath::IsNearlyEqual(Before[I]-Mob[I].HP,Damage,.01f);};
            bool Good=false;
            switch(B)
            {
            case 0: Good=Struck==5 && Loss(0,Max?260:180) && Loss(5,0); break;
            case 1: Good=Z.RootTime==Rank && A.RootTime==Rank; break;
            case 2: Good=Struck==4 && Loss(0,Max?165:115); break;
            case 3: Good=P.Guard==Rank && K.Ammo==Ammo+(Max?13:8); break;
            case 4: Good=Struck==5 && Loss(0,Max?145:95) && P.Grenade==10 && A.Burn>0; break;
            case 5: Good=Granted(Max?30:18) && P.Rush==(Max?5:3); break;
            case 6: Good=Struck==1 && Loss(1,1.35f*(Max?365:240)) && Granted(Max?20:12); break;
            case 7: Good=P.Energy==1 && P.Grenade==(Max?9:11); break;
            case 8: Good=Struck==(Max?5:3) && Loss(0,160); break;
            case 9: Good=A.Slow==Rank && Mob[4].RecoilTravel.X<0 && !Z.Slow; break;
            case 10: Good=Struck==1 && Loss(5,Max?425:275); break;
            case 11: Good=!P.DashCooldown && P.Rush==(Max?5:3) && P.Energy==1; break;
            case 12: Good=Struck==5 && Loss(0,1.35f*1.41f*(Max?270:170)); break;
            case 13: Good=A.RootTime==Rank && Granted(Max?30:20); break;
            case 14: Good=Struck==3 && Loss(5,1.35f*1.41f*(Max?235:155)) && Loss(0,0); break;
            case 15: Good=K.Ammo==Ammo+(Max?26:16) && P.Grenade==10; break;
            case 16: Good=Struck==6 && Loss(0,Max?290:190); break;
            case 17: Good=Granted(Max?36:24) && K.Ammo==Ammo+(Max?24:16); break;
            case 18: Good=Struck==5 && Loss(0,Max?185:120) && Mob[4].RecoilTravel.X<0; break;
            case 19: Good=Granted(Max?30:20); break;
            case 20: Good=Struck==6 && Loss(0,Max?310:190); break;
            case 21: Good=Granted(Max?35:20) && !P.DashCooldown; break;
            case 22: Good=Struck==1 && Loss(5,Max?475:300) && K.Ammo==Ammo+8; break;
            case 23: Good=P.Grenade==(Max?10:12) && K.Ammo==Ammo+(Max?18:12); break;
            case 24: Good=Struck==(Max?5:3) && Loss(0,155); break;
            case 25: Good=A.Freeze==(Max?2.5f:1.5f) && Mob[3].Freeze==A.Freeze && !Mob[4].Freeze; break;
            case 26: Good=Struck==4 && Loss(0,Max?205:130) && Mob[3].RecoilTravel.X<0; break;
            case 27: Good=K.Ammo==Ammo+(Max?13:8) && P.Grenade==11; break;
            case 28: Good=Struck==5 && Loss(0,Max?310:200); break;
            case 29: Good=A.Freeze==(Max?2.5f:1.5f) && P.Energy==1; break;
            case 30: Good=Struck==6 && Loss(0,Max?235:155) && Granted(18); break;
            case 31: Good=P.Guard==Rank && P.Grenade==10; break;
            case 32: Good=Struck==5 && Loss(0,Max?235:155); break;
            case 33: Good=P.Guard==Rank && !P.DashCooldown && P.Rush==(Max?6:4); break;
            case 34: Good=Struck==1 && Loss(1,1.35f*(Max?465:300)) && K.Ammo==Ammo; break;
            case 35: Good=Z.Freeze==(Max?2.5f:1.5f) && P.Energy==1; break;
            case 36: Good=Struck==1 && Loss(5,Max?445:285) && K.Ammo==Ammo+13; break;
            case 37: Good=Z.RootTime==Rank && Z.RecoilTravel.X<0; break;
            case 38: Good=Struck==(Max?5:3) && A.Burn>0 && !P.DashCooldown; break;
            case 39: Good=P.Skill==(Max?9:11) && P.Rush==(Max?5:3); break;
            case 40: Good=Struck==5 && Loss(0,Max?290:180); break;
            case 41: Good=P.Buff==(Max?5:3) && P.Energy==1; break;
            case 42: Good=Struck==4 && Loss(0,Max?215:140); break;
            case 43: Good=Granted(Max?35:20); break;
            case 44: Good=Struck==1 && Loss(0,Max?390:265); break;
            case 45: Good=K.Ammo==Ammo+(Max?21:13) && !P.DashCooldown && P.Guard==(Max?2.5f:1.5f); break;
            case 46: Good=Struck==1 && Loss(5,Max?390:250); break;
            case 47: Good=Mob[3].Freeze==Rank && !Mob[4].Freeze && !P.DashCooldown; break;
            case 48: Good=Struck==1 && Loss(0,Max?320:210); break;
            case 49: Good=!P.DashCooldown && P.Guard==(Max?2.5f:1.5f); break;
            case 50: Good=Struck==5 && Loss(0,Max?340:220); break;
            case 51: Good=K.Ammo==Ammo+(Max?20:13); break;
            case 52: Good=Struck==4 && Loss(0,1.41f*((Max?170:110)+K.MaxHP()-HP)); break;
            case 53: Good=P.Guard==Rank && Granted(Max?40:24); break;
            case 54: Good=Struck==6 && Loss(0,1.41f*(Max?370:240)); break;
            case 55: Good=Granted(Max?32:20) && P.Skill==10; break;
            }
            Check(Good,Card.Name);
        }
    }
    Check(Names.Num()==56,TEXT("unique evolutions"));

    Reset(0);
    Mob[0].HP=0;
    Mob[2].Pos=Here+FVector(0,250,-42);
    Mob[3].Pos=Here+FVector(-200,0,-42);
    Strike();
    Check(!Mob[0].HP && !K.Frags && K.DamageDone==540 && Mob[2].HP==Mob[2].MaxHP &&
        Mob[3].HP==Mob[3].MaxHP,TEXT("keep the lethal hit axis and exclude flanks"));
    Reset(1);
    Mob[0].Boss=true;
    Mob[1].ControlLock=3;
    Strike();
    Check(Mob[0].RootTime==.5f && Mob[0].ControlLock==6.5f && !Mob[1].RootTime,TEXT("boss and root immunity"));
    Reset(25);
    Mob[0].Boss=true;
    Mob[1].ControlLock=1;
    Strike();
    Check(Mob[0].Freeze==.375f && !Mob[1].Freeze && Mob[1].Attack>.5f && !Mob[2].Attack,TEXT("stun and interrupt"));
    Reset(26);
    Mob[0].Boss=true;
    Mob[1].VaultRise=120;
    Mob[2].Perch=1;
    Strike();
    Check(Mob[0].RecoilTravel.IsZero() && Mob[1].RecoilTravel.IsZero() &&
        Mob[2].RecoilTravel.IsZero() && Mob[3].RecoilTravel.X<0,TEXT("stable boss and airborne targets"));
    Reset(24);
    Mob[5].Shield=1000;
    Strike();
    Check(Mob[5].Shield<1000 && Mob[2].HP==Mob[2].MaxHP,TEXT("shield priority"));
    Reset(34);
    Mob[1].HP=75;
    Mob[1].Reinforcement=1;
    S.Run.Remaining=7;
    Strike();
    Check(K.Frags==1 && K.DamageDone==75 && S.Run.Remaining==6 && K.Ammo==17,TEXT("one kill, one refund"));
    Reset(44);
    Mob[0].HP=0;
    Strike();
    Check(!K.Frags && Mob[1].HP==7000-265,TEXT("secondary shot after a lethal opener"));
    Reset(46);
    S.Level.Solids.Reset();
    Mob[5].Pos=Here+FVector(1450,0,-42);
    Strike();
    Check(K.DamageDone==500,TEXT("long distance bonus"));
    Reset(49);
    P.Guard=8;
    Strike();
    Check(P.Guard==8,TEXT("longer guard kept"));
    Reset(12);
    K.Evolution=0;
    Strike();
    K.Evolution=1;
    K.Rank=1;
    Strike();
    K.Rank=2;
    Apply(P,Id+1,At,Contact);
    Apply(P,Id,At,INDEX_NONE);
    K.HP=0;
    Strike();
    K.HP=25;
    S.Run.Stage=VM::Gate;
    Strike();
    S.Run.Stage=VM::Fight;
    Check(!K.DamageDone,TEXT("legacy kit, invalid path, miss, down and gate cannot trigger"));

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
        Reset(5);
        Ally->Kit.HP=12;
        Ally->Rush=0;
        Strike();
        Check(Ally->Kit.HP==12 && Ally->Kit.Barrier==18 && Ally->Rush==3,TEXT("nearby pilot receives Rally cry"));
        Ally->Kit.HP=0; Ally->Kit.ClearBarrier();
        Ally->Rush=0;
        Strike();
        Check(!Ally->Kit.HP && !Ally->Kit.Barrier && !Ally->Rush,TEXT("no revive"));
        Ally->Kit.HP=12;
        S.Level.Solids.Add(FBox(Here+FVector(-100,85,-100),Here+FVector(100,95,100)));
        Strike();
        Check(Ally->Kit.HP==12 && !Ally->Kit.Barrier && !Ally->Rush,TEXT("support respects cover"));
        Reset(48);
        Strike();
        Check(K.DamageDone==420 && !Ally->Kit.DamageDone,TEXT("one bolt per pilot, credit to caster"));
        Ally->SetActorLocation(Nearby+FVector(0,1000,0),false,nullptr,ETeleportType::TeleportPhysics);
        Strike();
        Check(K.DamageDone==630,TEXT("distant pilots cannot contribute"));
    }
    if(Ally) Ally->Destroy();
    for(auto& FX:S.Effects) if(auto* Actor=FX.Actor.Get()) Actor->Destroy();
    UE_LOG(LogTemp,Display,TEXT("VM EVOLUTION POWER branches=%d ranks=2 checks=%d errors=%d"),
        Names.Num(),Checks,Errors);
    return !Errors;
}
#endif
