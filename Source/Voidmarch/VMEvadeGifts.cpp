#include "VMEvade.h"
#include "VMGame.h"
#include "VMRange.h"
#if !UE_BUILD_SHIPPING
#include "Engine/World.h"
#endif

namespace VMEvade
{
namespace
{
constexpr FGift Gifts[]={
    {TEXT("Ram lock"),TEXT("Pin 2 foes within 5 m of your start for 1.6 s."),0xFFBC61},
    {TEXT("Field stitch"),TEXT("Give the most wounded pilot within 12 m 14 shield."),0x71FFC1},
    {TEXT("Fleetfoot"),TEXT("Refill stamina and move 27% faster for 2.5 s."),0xFFE365},
    {TEXT("Cinder trap"),TEXT("Ignite up to 3 foes within 5 m of your start."),0xFF8044},
    {TEXT("Short fuse"),TEXT("Cut ordnance and active cooldowns by 3 s each."),0xD49BFF},
    {TEXT("Supply dome"),TEXT("Refill 25% of each pilot's magazine within 12 m."),0x75DAFF},
    {TEXT("Forked bolt"),TEXT("Shock 2 foes within 20 m for 75 damage each."),0x84AEFF},
    {TEXT("Rimebite"),TEXT("Freeze 1 foe within 20 m for 2 s. Bosses thaw faster."),0xA8F6FF},
    {TEXT("Stolen breath"),TEXT("Hit a foe within 18 m for 85 void damage. Gain 8 shield."),0xCA91FF},
    {TEXT("Jetstream"),TEXT("Pilots within 12 m move 27% faster for 2 s."),0xFFD764},
    {TEXT("Spore trail"),TEXT("Poison up to 4 foes within 3 m of your dash path."),0xB6FF6F},
    {TEXT("Parting shot"),TEXT("Hit the farthest foe within 32 m for 160 damage."),0xFFF297},
    {TEXT("Quick relay"),TEXT("Cut active cooldowns by 2 s for pilots within 12 m."),0x68E7FF},
    {TEXT("Reprisal"),TEXT("Hit a foe within 20 m for 100 damage, 200 if shielded."),0xA9AEFF}
};
static_assert(UE_ARRAY_COUNT(Gifts)==UE_ARRAY_COUNT(VM::Ops));

void Aid(AVMPilot& P)
{
    auto* Patient=&P;
    const auto Here=P.GetActorLocation();
    for(auto* Mate:P.State->Team())
    {
        auto& K=Mate->Kit;
        if(K.HP<=0) continue;
        const FVector There=Mate->GetActorLocation();
        if(Mate!=&P && (FVector::DistSquared(Here,There)>1200.*1200. || !P.State->Clear(Here,There))) continue;
        switch(P.Kit.Op)
        {
        case 1:
            if(K.HP*Patient->Kit.MaxHP()<Patient->Kit.HP*K.MaxHP()) Patient=Mate;
            continue;
        case 5:
        {
            const int Max=K.MaxAmmo();
            K.Ammo=FMath::Min(Max,K.Ammo+(Max+3)/4);
            break;
        }
        case 9: Mate->Rush=FMath::Max(Mate->Rush,2.f); break;
        case 12: Mate->Skill=FMath::Max(0.f,Mate->Skill-2.f); break;
        }
        Mate->ForceNetUpdate();
    }
    if(P.Kit.Op==1)
    {
        Patient->Kit.Shield(14);
        Patient->ForceNetUpdate();
    }
}

// Attempt the attacker first, then fill from visible targets. Parting
// shot deliberately picks the farthest even if someone else attacked.
void Counter(AVMPilot& P,int Attacker,FVector Origin)
{
    const int Op=P.Kit.Op;
    auto& S=*P.State;
    const FVector End=P.GetActorLocation();
    const bool Trail=Op==10;
    const FVector Anchor=Op==0 || Op==3?Origin:End;
    const int Limit=Trail?4:Op==3?3:Op==0 || Op==6?2:1;
    const double Reach=Trail?300.:Op==0 || Op==3?500.:Op==11?3200.:Op==8?1800.:2000.;
    TArray<int,TInlineAllocator<4>> Chosen;
    TGuardValue<bool> Chain(P.Proc,true);
    TGuardValue<EVMSource> Source(P.DamageSource,EVMSource::Effects);
    while(Chosen.Num()<Limit)
    {
        int Pick=INDEX_NONE;
        double Best=Reach*Reach+1.;
        for(int I=0;I<S.Foes.Num();++I)
        {
            const auto& F=S.Foes[I];
            if(F.HP<=0 || F.Arrival<.26f || Chosen.Contains(I)) continue;
            if(Op==0 && F.ControlLock>0) continue;
            const FVector At=F.Pos+FVector(0,0,(F.Type==0?42:100)*F.Size());
            const FVector From=Trail?FMath::ClosestPointOnSegment(At,Origin,End):Anchor;
            const double Dist=FVector::DistSquared(At,From);
            if(Dist>Reach*Reach) continue;
            const double Score=Op==11?-Dist:I==Attacker?-1.:Dist;
            if(Score>=Best || !S.Clear(From,At)) continue;
            // A chord across a turn can cut through a corner of cover.
            if(Trail && !S.Clear(Origin,At) && !S.Clear(End,At)) continue;
            Best=Score;
            Pick=I;
        }
        if(Pick==INDEX_NONE) break;
        Chosen.Add(Pick);
        auto& F=S.Foes[Pick];
        const float Power=P.Kit.Damage;
        switch(Op)
        {
        case 0:
            F.RootTime=FMath::Max(F.RootTime,F.Boss?.4f:1.6f);
            F.ControlLock=F.RootTime+(F.Boss?6.f:2.5f);
            break;
        case 3: S.DamageFoe(Pick,48*Power,VM::Heat,&P); break;
        case 6: S.DamageFoe(Pick,75*Power,VM::Shock,&P); break;
        case 7:
            S.DamageFoe(Pick,60*Power,VM::Cold,&P);
            if(F.HP>0 && F.ControlLock<=0)
            {
                F.Freeze=FMath::Max(F.Freeze,F.Boss?.5f:2.f);
                F.ControlLock=F.Freeze+(F.Boss?6.f:2.5f);
                F.Interrupt();
            }
            break;
        case 8:
            S.DamageFoe(Pick,85*Power,VM::Void,&P);
            P.Kit.Shield(8);
            break;
        case 10: S.DamageFoe(Pick,40*Power,VM::Toxic,&P); break;
        case 11: S.DamageFoe(Pick,160*Power,VM::Kinetic,&P); break;
        case 13: S.DamageFoe(Pick,(F.Shield>0?200:100)*Power,VM::Kinetic,&P); break;
        }
    }
}
}

const FGift& Info(int Op)
{
    return Gifts[FMath::Clamp(Op,0,int(UE_ARRAY_COUNT(Gifts))-1)];
}

void Reward(AVMPilot& P,int Attacker,FVector Origin)
{
    if(!P.HasAuthority() || !P.State || P.Kit.HP<=0 || Origin.ContainsNaN()) return;
    const auto& R=P.State->Run;
    if(R.Stage!=VM::Fight || !R.WaveBand || R.Countdown>0 || VMRange::Active(*P.State)) return;
    switch(P.Kit.Op)
    {
    case 1: case 5: case 9: case 12: Aid(P); return;
    case 2:
        P.Energy=1;
        P.Rush=FMath::Max(P.Rush,2.5f);
        break;
    case 4:
        P.Grenade=FMath::Max(0.f,P.Grenade-3.f);
        P.Skill=FMath::Max(0.f,P.Skill-3.f);
        break;
    case 0: case 3: case 6: case 7: case 8: case 10: case 11: case 13:
        Counter(P,Attacker,Origin);
        break;
    default: return;
    }
    P.ForceNetUpdate();
}

#if !UE_BUILD_SHIPPING
bool RewardTest(AVMPilot& P)
{
    if(!P.State || !P.State->Test || !P.HasAuthority() ||
        P.GetNetMode()!=NM_Standalone || P.State->Team().Num()!=1) return false;
    auto& S=*P.State;
    TGuardValue<FVMKit> Kit(P.Kit,FVMKit());
    TGuardValue<FVMRun> Run(S.Run,FVMRun());
    TGuardValue<FVMLevel> Level(S.Level,FVMLevel());
    TGuardValue<TArray<FVMFoe>> Foes(S.Foes,{});
    TGuardValue<VMHit::FQueue> Hits(P.HitQueue,{});
    TGuardValue<TArray<VMHit::FNumber>> Numbers(P.HitNumbers,{});
    TGuardValue<float> Volume(P.Volume,0),Mark(P.HitMark,0),Shown(P.ShownDamage,0);
    TGuardValue<float> Skill(P.Skill,0),Grenade(P.Grenade,0),Rush(P.Rush,0),Energy(P.Energy,0);
    TGuardValue<float> Buff(P.Buff,0),Guard(P.Guard,0),Reload(P.Reload,0),DashWait(P.DashCooldown,1.f);
    TGuardValue<bool> Crit(P.Crit,false),Proc(P.Proc,false),Melee(P.IsMelee,false),First(P.FirstShot,true);
    TGuardValue<EVMSource> Source(P.DamageSource,EVMSource::Gun);
    auto& K=P.Kit;
    auto& Mob=S.Foes;
    const FVector Here=P.GetActorLocation(),Origin=Here-FVector(360,0,0);
    S.Run.Stage=VM::Fight;
    S.Run.World=0;
    S.Run.Leg=1;
    S.Run.WaveBand=1;
    S.Run.Countdown=0;
    int Checks=0,Errors=0;
    auto Check=[&](bool OK,const TCHAR* Label)
    {
        ++Checks;
        if(OK) return;
        ++Errors;
        UE_LOG(LogTemp,Error,TEXT("VM EVADE GIFT FAIL op=%d check=%d %s"),K.Op,Checks,Label);
    };
    auto Prepare=[&](int Op)
    {
        K=FVMKit();
        K.Op=Op;
        K.HP=50;
        K.Ammo=0;
        P.Rush=0;
        P.Energy=.1f;
        P.Skill=5;
        P.Grenade=1;
        P.Reload=.4f;
        VMHit::Reset(P);
        Mob.Reset();
        S.Level.Solids.Reset();
        S.Level.Solids.Add(FBox(Here+FVector(580,-500,-500),Here+FVector(590,500,500)));
        // 4 behind cover, 5 too far, 6 arriving, 7 only inside the middle of the trail.
        constexpr int Range[]={100,-160,-460,-300,700,-3350,200,-180};
        for(int I=0;I<8;++I)
        {
            auto& F=Mob.AddDefaulted_GetRef();
            F.Pos=Here+FVector(Range[I],I==7?260:0,-42);
            F.Arrival=I==6?.1f:1.f;
            F.HP=F.MaxHP=1000;
        }
    };
    Prepare(0);
    Reward(P,0,Origin);
    Check(Mob[0].RootTime==1.6f && Mob[3].RootTime==1.6f && !Mob[2].RootTime,TEXT("ram pins attacker and nearest"));
    Mob[0].RootTime=.3f;
    Mob[2].Boss=true;
    Reward(P,0,Origin);
    Check(Mob[0].RootTime==.3f && Mob[2].RootTime==.4f,TEXT("lockout and short boss pin"));
    Prepare(1);
    Reward(P,INDEX_NONE,Origin);
    Check(K.HP==50 && K.Barrier==14,TEXT("solo shield"));
    Prepare(2);
    Reward(P,INDEX_NONE,Origin);
    Check(P.Energy==1 && P.Rush==2.5f && P.DashCooldown==1,TEXT("sprint recovery without dash reset"));
    Prepare(3);
    Reward(P,1,Origin);
    Check(Mob[1].Burn && Mob[2].Burn && Mob[3].Burn && !Mob[0].Burn && !Mob[7].Burn &&
        (Mob[1].ElementMarks&3)==1 && Mob[1].Instigator.Get()==&P,TEXT("takeoff ignition and cap"));
    Prepare(4);
    Reward(P,0,Origin);
    Check(!P.Grenade && P.Skill==2,TEXT("personal timers"));
    Prepare(5);
    K.Mag=1.03f;
    Reward(P,0,Origin);
    Check(K.Ammo==(K.MaxAmmo()+3)/4 && P.Reload==.4f,TEXT("rounded supply without interrupting reload"));
    Prepare(6);
    K.Damage=2;
    K.Relics=1<<3;
    Reward(P,2,Origin);
    Check(K.Output.Effects==300 && K.DamageDone==300 && Mob[0].HP==850 && Mob[2].HP==850 &&
        !Mob[0].Freeze && P.FirstShot && !P.Proc && P.DamageSource==EVMSource::Gun,TEXT("two secondary shocks"));
    Prepare(7);
    Mob[1].Attack=.4f;
    Reward(P,1,Origin);
    Check(Mob[1].Freeze==2 && !Mob[1].Attack && Mob[1].ControlLock>2,TEXT("interrupt and freeze"));
    Mob[2].Boss=true;
    Reward(P,2,Origin);
    Check(Mob[2].Freeze==.5f,TEXT("shorter boss freeze"));
    Prepare(8);
    Reward(P,4,Origin);
    Check(K.HP==50 && K.Barrier==8 && Mob[0].Slow && Mob[0].HP==915 && Mob[4].HP==1000,TEXT("drain falls back from hidden attacker"));
    Mob.Reset();
    Reward(P,4,Origin);
    Check(K.HP==50 && K.Barrier==8,TEXT("no free drain on miss"));
    Prepare(9);
    P.Rush=4;
    Reward(P,0,Origin);
    Check(P.Rush==4,TEXT("longer speed bonus preserved"));
    Prepare(10);
    Reward(P,INDEX_NONE,Origin);
    Check(K.DamageDone==160 && !Mob[7].Burn && (Mob[0].ElementMarks&3)==2,TEXT("four trail targets"));
    Prepare(10);
    Mob[0].HP=0;
    Reward(P,0,Origin);
    Check((Mob[7].ElementMarks&3)==2 && !Mob[6].Burn,TEXT("trail midpoint and invalid targets"));
    Prepare(11);
    Reward(P,1,Origin);
    Check(Mob[2].HP==840 && K.DamageDone==160,TEXT("farthest visible counter shot"));
    Prepare(12);
    Reward(P,0,Origin);
    Check(P.Skill==3 && P.Grenade==1,TEXT("team tactical only"));
    Prepare(13);
    Mob[1].Shield=400;
    Reward(P,1,Origin);
    Check(FMath::IsNearlyEqual(Mob[1].Shield,234.f) && K.DamageDone==166,TEXT("double base damage against shields"));
    Reward(P,0,Origin);
    Check(Mob[0].HP==900,TEXT("ordinary reprisal"));
    Prepare(11);
    K.HP=0;
    Reward(P,INDEX_NONE,Origin);
    K.HP=50;
    S.Run.Stage=VM::Gate;
    Reward(P,INDEX_NONE,Origin);
    S.Run.Stage=VM::Fight;
    Check(!K.DamageDone,TEXT("no counter at a gate or while downed"));

    FActorSpawnParameters Params;
    Params.ObjectFlags|=RF_Transient;
    Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Ally=S.GetWorld()->SpawnActor<AVMPilot>(Here+FVector(0,200,0),FRotator::ZeroRotator,Params);
    if(Ally) Ally->SpawnDefaultController();
    const bool Joined=Ally && S.Team().Contains(Ally);
    Check(Joined,TEXT("squad fixture"));
    if(Joined)
    {
        Prepare(1);
        Ally->Kit=FVMKit();
        Ally->Kit.HP=56; // 40% is lower than the Mender's 50/115.
        Reward(P,0,Origin);
        Check(Ally->Kit.HP==56 && Ally->Kit.Barrier==14 && K.HP==50,TEXT("lowest fraction wins"));
        Ally->Kit.HP=0; Ally->Kit.ClearBarrier();
        Reward(P,0,Origin);
        Check(!Ally->Kit.HP && !Ally->Kit.Barrier && K.HP==50 && K.Barrier==14,TEXT("no resurrection"));
        Prepare(5);
        Ally->Kit.HP=30;
        Ally->Kit.Ammo=Ally->Kit.MaxAmmo()-1;
        Reward(P,0,Origin);
        Check(Ally->Kit.Ammo==Ally->Kit.MaxAmmo() && K.Ammo==8,TEXT("squad supply caps each weapon"));
        Prepare(9);
        Ally->Rush=0;
        Reward(P,0,Origin);
        Check(Ally->Rush==2 && P.Rush==2,TEXT("team speed"));
        Prepare(12);
        Ally->Skill=1;
        Reward(P,0,Origin);
        Check(!Ally->Skill && P.Skill==3,TEXT("squad timer floor"));
        Prepare(1);
        S.Level.Solids.Add(FBox(Here+FVector(-100,85,-100),Here+FVector(100,95,100)));
        Reward(P,0,Origin);
        Check(Ally->Kit.HP==30 && !Ally->Kit.Barrier && K.HP==50 && K.Barrier==14,TEXT("support respects cover"));
        Prepare(1);
        Ally->SetActorLocation(Here+FVector(0,1230,0),false,nullptr,ETeleportType::TeleportPhysics);
        Reward(P,0,Origin);
        Check(Ally->Kit.HP==30 && !Ally->Kit.Barrier && K.HP==50 && K.Barrier==14,TEXT("support radius"));
    }
    if(Ally) Ally->Destroy();
    UE_LOG(LogTemp,Display,TEXT("VM EVADE GIFTS operators=14 checks=%d errors=%d"),Checks,Errors);
    return !Errors;
}
#endif
}
