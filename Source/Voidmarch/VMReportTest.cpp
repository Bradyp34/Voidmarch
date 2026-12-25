#include "VMReport.h"
#if !UE_BUILD_SHIPPING
#include "VMGame.h"
#include "VMArena.h"
#include "VMCrown.h"
#include "VMMove.h"

bool VMReport::Test(AVMState& S,AVMPilot& P)
{
    if(!S.Test || S.GetNetMode()!=NM_Standalone || P.State!=&S || !P.HasAuthority()) return false;
    TGuardValue<FVMKit> Kit(P.Kit,{});
    TGuardValue<FVMRun> Run(S.Run,{});
    TGuardValue<TArray<FVMFoe>> Foes(S.Foes,{});
    TGuardValue<float> Clock(S.RunClock,1),Volume(P.Volume,0),Guard(P.Guard,0),Buff(P.Buff,0);
    TGuardValue<float> Revive(P.Revive,0),Harm(P.Harm,0),Time(P.MessageTime,0);
    TGuardValue<FString> Notice(P.Notice,{});
    TGuardValue<TWeakObjectPtr<AVMPilot>> Rescue(P.Rescue,{});
    TGuardValue<FVMCombo> Combo(P.Combo,{});
    TGuardValue<TArray<FVMWoundEntry>> Recent(P.RecentHits,{}),Last(P.LastStand,{});
    TGuardValue<VMHit::FQueue> Queue(P.HitQueue,{});
    TGuardValue<TArray<VMHit::FNumber>> Numbers(P.HitNumbers,{});
    TGuardValue<float> Mark(P.HitMark,0),Shown(P.ShownDamage,0);
    TGuardValue<bool> Crit(P.Crit,false),Secondary(P.Proc,false),Blade(P.IsMelee,false),Fresh(P.FirstShot,false);
    TGuardValue<EVMSource> Source(P.DamageSource,EVMSource::Gun);
    int32 Checks=0,Errors=0;
    auto Check=[&](bool Pass,const TCHAR* What)
    {
        ++Checks;
        if(Pass) return;
        ++Errors;
        UE_LOG(LogTemp,Error,TEXT("VM REPORT FAIL check=%d %s"),Checks,What);
    };
    auto Readable=[](const FVMThreat& T)
    {
        return !T.Source.IsEmpty() && !T.Move.IsEmpty() && !T.Advice.IsEmpty() && T.Advice.Len()<65;
    };
    auto& R=S.Run;
    R.Stage=VM::Fight;
    R.VisitVersion=5;
    R.Seed=100746;
    FVMFoe Enemy;
    TSet<FString> Hazards;
    for(R.World=0;R.World<6;++R.World)
    {
        // Each planet has at least one of each arena in its three boss rooms.
        for(R.Leg=3;R.Leg<=11;R.Leg+=4)
        {
            const auto T=FVMThreat::Arena(R);
            Check(Readable(T) && T.Move==VMArena::AttackTitle(R),TEXT("arena variant"));
            Hazards.Add(T.Move);
        }
        for(int32 I=0;I<VMNav::MoveCount;++I)
        {
            Enemy.Type=I%3;
            Enemy.Variant=I%18;
            Enemy.Pattern=I;
            for(bool Boss:{false,true})
            {
                Enemy.Boss=Boss;
                const auto T=FVMThreat::Enemy(R,Enemy);
                Check(Readable(T) && T.Source==Enemy.Name(R.World) && T.Move==Enemy.SkillName(),TEXT("attack identity"));
            }
        }
    }
    Check(Hazards.Num()==12,TEXT("both hazards on every planet"));
    R.World=0;
    R.Leg=3;
    Enemy=FVMFoe();
    Enemy.Variant=18;
    Enemy.Pattern=VMNav::MoveCount;
    Check(Readable(FVMThreat::Enemy(R,Enemy)),TEXT("invalid move and model"));
    Enemy=FVMFoe();
    for(int32 I=VMCrown::Ember;I<=VMCrown::Rime;++I)
    {
        Enemy.Crown=I;
        const auto T=FVMThreat::Crown(R,Enemy);
        Check(Readable(T) && T.Source.Contains(VMCrown::Info(I).Name),TEXT("elite source"));
    }
    const FVMThreat Frost=FVMThreat::Crown(R,Enemy);
    Enemy=FVMFoe();
    const FVMThreat Bite=FVMThreat::Enemy(R,Enemy);
    const FVMThreat Hazard=FVMThreat::Arena(R);
    const FVMThreat Shock=FVMThreat::Junction();
    Check(Readable(Shock),TEXT("overload advice"));

    auto& K=P.Kit;
    K.HP=0;
    K.Shield(75);
    Check(!K.Barrier && !K.HP,TEXT("a shield cannot revive"));
    K.HP=K.MaxHP();
    K.Shield(50);
    K.AdvanceBarrier(7.5f);
    Check(K.Barrier==50 && K.BarrierSeconds==1,TEXT("shield can protect an uninjured pilot"));
    K.Shield(50);
    Check(K.Barrier==FVMKit::BarrierCap && K.BarrierSeconds==FVMKit::BarrierDuration,
        TEXT("stack to cap and refresh the timer"));
    K.AdvanceBarrier(FVMKit::BarrierDuration);
    Check(!K.Barrier && !K.BarrierSeconds,TEXT("unused protection expires"));
    K.HP=100;
    K.Armor=100;
    K.Relics=1<<5;
    P.Guard=1;
    P.Wound(100,Bite);
    Check(P.RecentHits.IsEmpty() && !K.DamageTaken && K.HP==100,TEXT("guard blocks the entire hit"));
    auto Hit=[&](float Amount,const FVMThreat& Threat)
    {
        S.RunClock+=.25f;
        P.Guard=0;
        P.Wound(Amount,Threat);
    };
    K.Shield(63);
    P.Guard=0;
    P.Wound(100,Bite); // Vanguard takes 84%, then armor halves it.
    Check(FMath::IsNearlyEqual(K.Barrier,21.f) && K.HP==100 && !K.DamageTaken && P.RecentHits.IsEmpty(),
        TEXT("protection absorbs mitigated damage before HP"));
    Hit(150,Bite);
    Check(!K.Barrier && !K.BarrierSeconds,TEXT("the unblocked remainder reaches HP"));
    Check(FMath::IsNearlyEqual(K.HP,58.f,.001f) && K.DamageTaken==42 && P.RecentHits.Num()==1 && P.RecentHits[0].Damage==42,
        TEXT("passive and armor applied before recording"));
    Hit(20,Hazard);
    Hit(1000,Frost);
    Check(K.HP==35 && !K.Has(5) && P.Guard==3 && !K.Downs && P.LastStand.IsEmpty() &&
        P.RecentHits.Num()==3 && P.RecentHits[0].Saved && !P.RecentHits[0].Down &&
        P.RecentHits[0].Damage==50,TEXT("Second Heart caps loss and prevents down"));
    P.Wound(1000,Bite);
    Check(K.HP==35 && K.DamageTaken==100,TEXT("Second Heart guard"));
    Hit(1000,Shock);
    P.Guard=0;
    P.Wound(1000,Bite);
    const auto& Hits=P.LastStand;
    Check(K.HP==0 && K.Downs==1 && K.DamageTaken==135 && Hits.Num()==3 &&
        Hits[0].Down && !Hits[0].Saved && Hits[0].Damage==35 && Hits[0].AtMs==2000 &&
        Hits[0].Source==Shock.Source && Hits[0].Advice==Shock.Advice &&
        Hits[1].Move==Frost.Move && Hits[1].Saved && Hits[1].Advice.IsEmpty() &&
        Hits[2].Move==Hazard.Move && Hits[2].Damage==8 && Hits[2].AtMs==1500,
        TEXT("newest three hits, capped overkill and no further hits while down"));
    K.HP=70;
    Hit(20,Bite); // A revive and a new hit can land before the next pilot tick.
    Check(Hits.IsEmpty() && P.RecentHits.Num()==1 && P.RecentHits[0].Move==Bite.Move,
        TEXT("revive separates lives"));
    Clear(P);
    Check(P.LastStand.IsEmpty() && P.RecentHits.IsEmpty(),TEXT("room reset"));

    // No kills, loot, or profile changes. Verify actual shield and armor losses,
    // plus secondary hits that happen inside another source's damage scope.
    K=FVMKit();
    auto& Target=S.Foes.AddDefaulted_GetRef();
    Target.HP=Target.MaxHP=1000;
    Target.Shield=Target.MaxShield=20;
    auto Deal=[&](EVMSource Kind,float Amount,bool Proc=false,bool Tick=false)
    {
        P.DamageSource=Kind;
        P.Proc=Proc;
        S.DamageFoe(0,Amount,VM::Kinetic,&P,false,Tick);
    };
    Deal(EVMSource::Gun,10);
    Check(K.Output.Gun==8 && Target.HP==1000,TEXT("shield damage"));
    Target.Shield=0;
    Target.Type=1;
    Deal(EVMSource::Melee,20);
    Target.Type=0;
    Deal(EVMSource::Ordnance,30);
    Deal(EVMSource::Active,40);
    Deal(EVMSource::Trait,50,true);
    Deal(EVMSource::Gun,11,true);
    Deal(EVMSource::Trait,13,true,true);
    const auto& O=K.Output;
    Check(O.Gun==8 && O.Melee==17 && O.Ordnance==30 && O.Active==40 && O.Trait==50 && O.Effects==24 &&
        K.DamageDone==169 && O.Valid(K.DamageDone) && !O.Valid(K.DamageDone-1) &&
        O.Highlight(K.DamageDone).Contains(TEXT("50 of 169")),TEXT("personal output reconciles across all six sources"));
    FVMOutput Legacy;
    Check(Legacy.Valid(1500) && Legacy.Highlight(1500).IsEmpty(),TEXT("old save has no invented breakdown"));
    Legacy.Add(EVMSource::Gun,25);
    Check(Legacy.Valid(1525) && Legacy.Highlight(1525).Contains(TEXT("25 of 1525")),TEXT("resume tracks only new damage"));
    Legacy.Melee=-1;
    Check(!Legacy.Valid(1525),TEXT("negative output rejected"));
    Legacy.Melee=MAX_int32;
    Check(!Legacy.Valid(MAX_int32),TEXT("sum cannot overflow validation"));
    UE_LOG(LogTemp,Display,TEXT("VM REPORT attacks=%d hazards=%d checks=%d errors=%d"),
        int32(VMNav::MoveCount),Hazards.Num(),Checks,Errors);
    return !Errors;
}
#endif
