#include "VMSurge.h"
#include "VMPair.h"
#if !UE_BUILD_SHIPPING
#include "VMGame.h"
#include "VMReward.h"
#include "VMImpact.h"

namespace VMSurge
{
namespace
{
bool DraftTest()
{
    using namespace VMReward;
    FVMRun R;
    R.Leg=1;
    R.World=0;
    FVMKit K;
    if(!Valid(0) || !Valid(7) || Valid(-1) || Valid(15) || Valid(1<<Count)) return false;
    for(int Id=0;Id<Count;++Id)
    {
        if(Partner(Partner(Id))!=Id || Requirement(R,Id).IsEmpty()!=(Id<4 || Id==Bloom || Id==Bell)) return false;
        FVMKit Probe;
        if(!Apply({EKind::Surge,Id},Probe) || Evolved(Probe,Id) || Apply({EKind::Surge,Id},Probe) ||
            !Apply({EKind::Surge,Partner(Id)},Probe) || !Evolved(Probe,Id) || !Evolved(Probe,Partner(Id))) return false;
    }
    int Seen=0,Common=0,Rare=0,Exotic=0;
    for(int Seed=1;Seed<=2048;++Seed)
    {
        R.Seed=Seed;
        R.XP=0;
        R.ClearMask=0;
        int Id=Offer(R,K);
        if(Id<0 || !Requirement(R,Id).IsEmpty() || !Forecast(R,K).Contains(Info(Id).Name)) return false;
        R.XP=300;
        if(Offer(R,K)==Thorns || Offer(R,K)==Blood) return false;
        R.ClearMask=1;
        Id=Offer(R,K);
        if(Id<0 || Id>=Count) return false;
        Seen|=1<<Id;
        if(Id<4 || Id==Bloom || Id==Bell) ++Common;
        else if(Id!=Thorns && Id!=Blood) ++Rare;
        else ++Exotic;
    }
    if(Seen!=(1<<Count)-1 || Common<=Rare || Rare<=Exotic || !Exotic) return false;
    R.XP=0;
    R.ClearMask=0;
    K.Surges=1;
    if(Offer(R,K)!=INDEX_NONE || !Forecast(R,K).IsEmpty()) return false;
    R.Leg=4;
    if(Offer(R,K)==INDEX_NONE) return false;
    R.Leg=12;
    if(Offer(R,K)!=Sun) return false;
    K.Surges=3;
    if(Offer(R,K)!=INDEX_NONE) return false;
    R.World=1; R.Leg=1;
    if(Offer(R,K)<Edge) return false;
    K.Surges=7;
    if(Offer(R,K)!=INDEX_NONE || Apply({EKind::Surge,Wake},K)) return false;
    // Late swaps always preserve the completed pair and a plain alternative.
    R.World=2; R.XP=300; R.ClearMask=1;
    for(int Mask=0;Mask<(1<<Count);++Mask)
    {
        if(FMath::CountBits(uint64(Mask))!=3) continue;
        K.Surges=Mask;
        for(R.Leg=1;R.Leg<=12;++R.Leg)
        {
            const int Id=Offer(R,K);
            if(R.Leg!=4 && R.Leg!=8)
            {
                if(Id!=INDEX_NONE) return false;
                continue;
            }
            if(Id<0) return false;
            const auto Hand=Deal(R,K);
            bool Keep=false,Swap=false;
            for(const auto& C:Hand)
            {
                if(C.Kind!=EKind::Surge)
                {
                    Keep|=C.Kind==EKind::Artifact || C.Kind==EKind::Upgrade;
                    continue;
                }
                const int Old=C.Mod-1;
                auto After=K;
                if(Old<0 || C.Id!=Id || !Apply(C,After) || !Owned(After,Id) || Owned(After,Old) ||
                   !Owned(K,Old) || Evolved(K,Old) || Old==Partner(Id) || !Valid(After.Surges)) return false;
                Swap=true;
            }
            if(!Keep || !Swap) return false;
        }
    }
    UE_LOG(LogTemp,Display,TEXT("VM SURGE draft=2048 common=%d rare=%d exotic=%d masks=220"),Common,Rare,Exotic);
    return true;
}
}

bool Test(AVMPilot& P)
{
    if(!P.State || !P.State->Test || P.GetNetMode()!=NM_Standalone || !DraftTest()) return false;
    AVMState& S=*P.State;
    TGuardValue<FVMKit> Kit(P.Kit,FVMKit());
    TGuardValue<FVMCombo> Combo(P.Combo,FVMCombo());
    TGuardValue<int32> Bursts(P.ComboBursts,0);
    TGuardValue<FVMRun> Run(S.Run,FVMRun());
    TGuardValue<FVMLevel> Level(S.Level,FVMLevel());
    TGuardValue<TArray<FVMFoe>> Foes(S.Foes,{});
    TGuardValue<TSharedPtr<VMImpact::FPool>> Pool(S.ImpactPool,{});
    TGuardValue<float> Volume(P.Volume,0),Mark(P.HitMark,0),Shown(P.ShownDamage,0),Guard(P.Guard,0);
    TGuardValue<float> Buff(P.Buff,0),Skill(P.Skill,9),Grenade(P.Grenade,8);
    TGuardValue<bool> Critical(P.Crit,false),Secondary(P.Proc,false);
    TGuardValue<int32> Flash(P.SurgeFlash,INDEX_NONE),Room(P.SurgeRoom,INDEX_NONE);
    TGuardValue<bool> Linked(P.SurgeLinked,false);
    TGuardValue<double> Until(P.SurgeUntil,0);
    const FVector Center(0,0,100);
    constexpr float Life=5000;
    auto Reset=[&](int Mask)
    {
        P.Kit.Surges=Mask;
        S.Foes.Reset();
        for(int I=0;I<6;++I)
        {
            auto& F=S.Foes.AddDefaulted_GetRef();
            F.Pos=FVector(I*90,0,58);
            F.HP=F.MaxHP=Life;
        }
    };
    int Checks=0,Errors=0;
    auto Check=[&](bool Good,const TCHAR* What)
    {
        ++Checks;
        if(!Good){++Errors; UE_LOG(LogTemp,Error,TEXT("VM SURGE FAIL %s"),What);}
    };
    Reset(3);
    Trigger(P,Sun,Center);
    Check(!VMImpact::Active(&S) && S.Foes[0].HP==Life,TEXT("base immunity"));
    S.Run.Stage=VM::Fight;
    // Test the independent evolved effects here. Live wave combos are exercised by VMPair::Test.
    S.Run.WaveBand=0;
    P.Proc=true;
    Trigger(P,Sun,Center);
    P.Proc=false;
    Check(!VMImpact::Active(&S) && S.Foes[0].HP==Life,TEXT("recursion blocked"));
    for(int I=0;I<2;++I) S.DamageFoe(0,10,VM::Kinetic,&P,true);
    Check(S.Foes[1].HP==Life,TEXT("charge"));
    S.DamageFoe(0,10,VM::Kinetic,&P,true);
    Check(S.Foes[1].HP<Life && S.Foes[3].HP<Life && S.Foes[4].HP==Life && VMImpact::Active(&S)==3,TEXT("three arcs"));
    Check(P.SurgeFlash==Spool && P.SurgeLinked && P.SurgeRoom==S.Run.Serial,TEXT("personal surge readout"));
    Trigger(P,Sun,Center);
    Check(S.Foes[0].Burn>0 && S.Foes[0].HP<Life-240,TEXT("linked opening round"));
    Reset(1);
    S.Level.Solids.Add(FBox(FVector(110,-50,0),FVector(120,50,500)));
    Trigger(P,Spool,Center,0);
    Check(S.Foes[1].HP<Life && S.Foes[2].HP==Life,TEXT("single arc"));
    Reset(1);
    S.Foes[1].HP=0;
    Trigger(P,Spool,Center,0);
    Check(S.Foes[2].HP==Life && S.Foes[5].HP==Life,TEXT("cover"));
    S.Level.Solids.Reset();
    Reset(1<<Wake);
    Trigger(P,Wake,Center);
    Check(S.Foes[1].Freeze>1 && S.Foes[4].Freeze==0,TEXT("dash radius"));
    Reset((1<<Wake)|(1<<Edge));
    S.Foes[5].Boss=true;
    Trigger(P,Wake,Center);
    Check(S.Foes[4].Freeze>1 && S.Foes[5].Freeze>0 && S.Foes[5].Freeze<.4f,TEXT("evolved dash and boss limit"));
    Trigger(P,Edge,Center);
    Check(S.Foes[2].HP<Life-180 && S.Foes[2].Slow>0,TEXT("frozen shatter"));
    Reset((1<<Meteor)|(1<<Choir));
    Trigger(P,Meteor,Center);
    Check(P.Skill==5 && S.Foes[2].Burn>0 && S.Foes[3].Burn==0,TEXT("meteors"));
    Trigger(P,Choir,Center);
    Check(P.Grenade==4 && S.Foes[4].Freeze>0 && S.Foes[5].Freeze==0,TEXT("choir"));
    Reset((1<<Thorns)|(1<<Blood));
    P.Kit.HP=50;
    Trigger(P,Thorns,Center);
    Check(P.Kit.HP==50 && P.Kit.Barrier==6 && S.Foes[1].HP<Life && S.Foes[2].HP==Life,TEXT("thorn return"));
    S.Foes[0].Shield=30;
    S.DamageFoe(0,50,VM::Shock,&P);
    Check(P.Kit.HP==50 && P.Kit.Barrier==11 && P.Guard==2 && S.Foes[3].HP<Life,TEXT("shield break"));
    Reset((1<<Bloom)|(1<<Bell));
    P.Kit.HP=40; P.Kit.ClearBarrier();
    Trigger(P,Bell,Center);
    Check(P.Kit.HP==40 && P.Kit.Barrier==12 && S.Foes[0].Slow>0,TEXT("frost bell shield cap"));
    Trigger(P,Bloom,Center);
    Check(S.Foes[3].Burn>0,TEXT("bloom toxin"));
    Reset((1<<Spike)|(1<<Vortex));
    P.DashCooldown=1;
    Trigger(P,Vortex,Center);
    Check(S.Foes[0].Freeze>0,TEXT("sinkhole stun"));
    Trigger(P,Spike,Center);
    Check(!P.DashCooldown && P.Kit.Ammo==P.Kit.MaxAmmo(),TEXT("pike reset"));
    UE_LOG(LogTemp,Display,TEXT("VM SURGE powers=%d pairs=%d checks=%d errors=%d"),Count,Count/2,Checks,Errors);
    return !Errors;
}
}

bool VMPair::Test(AVMPilot& P)
{
    if(!P.State || !P.State->Test || P.GetNetMode()!=NM_Standalone) return false;
    AVMState& S=*P.State;
    TGuardValue<FVMKit> Kit(P.Kit,FVMKit());
    TGuardValue<FVMRun> Run(S.Run,FVMRun());
    TGuardValue<FVMCombo> Combo(P.Combo,FVMCombo());
    TGuardValue<int32> Bursts(P.ComboBursts,0);
    TGuardValue<FVMLevel> Level(S.Level,FVMLevel());
    TGuardValue<TArray<FVMFoe>> Foes(S.Foes,{});
    TGuardValue<TSharedPtr<VMImpact::FPool>> Pool(S.ImpactPool,{});
    TGuardValue<float> Volume(P.Volume,0),Mark(P.HitMark,0),Shown(P.ShownDamage,0),Guard(P.Guard,0);
    TGuardValue<float> Clock(S.RunClock,30),Buff(P.Buff,0),Skill(P.Skill,9),Grenade(P.Grenade,8),Dash(P.DashCooldown,0);
    TGuardValue<bool> Critical(P.Crit,false),Secondary(P.Proc,false),Linked(P.SurgeLinked,false);
    TGuardValue<int32> Flash(P.SurgeFlash,INDEX_NONE),Room(P.SurgeRoom,INDEX_NONE);
    TGuardValue<double> Until(P.SurgeUntil,0);
    const FVector Center(0,0,100);
    int Checks=0,Errors=0;
    auto Check=[&](bool Good,const TCHAR* What)
    {
        ++Checks;
        if(!Good){++Errors; UE_LOG(LogTemp,Error,TEXT("VM PAIR FAIL %s check=%d"),What,Checks);}
    };
    auto Reset=[&](int Pair)
    {
        P.Kit=FVMKit();
        P.Kit.Surges=3<<(2*Pair);
        P.Kit.HP=35;
        P.Combo={};
        P.ComboBursts=0;
        P.Guard=0;
        P.DashCooldown=2;
        S.Foes.Reset();
        for(int I=0;I<6;++I)
        {
            auto& F=S.Foes.AddDefaulted_GetRef();
            F.Pos=FVector(I*110,0,58);
            F.HP=F.MaxHP=5000;
        }
        S.Run.Stage=VM::Fight;
        S.Run.WaveBand=3;
        S.Run.Countdown=0;
    };
    Check(S.ComboSounds.Num()==6 && !S.ComboSounds.Contains(nullptr),TEXT("six sound assets"));
    float Left=0;
    for(int Id=0;Id<VMSurge::Count;++Id)
    {
        const int Pair=Id/2;
        const int Next=VMSurge::Partner(Id);
        Reset(Pair);
        VMSurge::Trigger(P,Id,Center);
        Check(Primed(P,Left)==Next && FMath::IsNearlyEqual(Left,Info(Pair).Window,.001f),TEXT("first action"));
        const float Deadline=P.Combo.Until;
        S.RunClock+=.5f;
        VMSurge::Trigger(P,Id,Center);
        Check(P.Combo.Until==Deadline && !P.ComboBursts,TEXT("no refresh on spam"));
        VMSurge::Trigger(P,Next,Center);
        Check(Finished(P,Left)==Pair && Left>2 && P.ComboBursts==1 && P.Combo.Need<0,TEXT("both orders"));
        VMSurge::Trigger(P,Id,Center);
        VMSurge::Trigger(P,Next,Center);
        Check(P.ComboBursts==1 && Primed(P,Left)<0,TEXT("cooldown"));
        S.RunClock+=8.01f;
        VMSurge::Trigger(P,Next,Center);
        Check(Primed(P,Left)==Id && Finished(P,Left)<0,TEXT("rearm"));
        S.RunClock+=Info(Pair).Window+.1f;
        VMSurge::Trigger(P,Id,Center);
        Check(P.ComboBursts==1 && Primed(P,Left)==Next,TEXT("expiry starts new chain"));
        ++S.Run.Serial;
        VMSurge::Trigger(P,Next,Center);
        Check(P.ComboBursts==1 && Primed(P,Left)==Id,TEXT("stale room"));
    }
    Reset(1);
    S.Run.WaveBand=0;
    VMSurge::Trigger(P,VMSurge::Edge,Center);
    Check(P.Combo.Need<0,TEXT("idle landing"));
    S.Run.WaveBand=1;
    P.Kit.Surges=1<<VMSurge::Edge;
    VMSurge::Trigger(P,VMSurge::Edge,Center);
    Check(P.Combo.Need<0,TEXT("unpaired"));
    Reset(1);
    P.Proc=true;
    VMSurge::Trigger(P,VMSurge::Edge,Center);
    P.Proc=false;
    Check(P.Combo.Need<0,TEXT("secondary"));
    VMSurge::Trigger(P,VMSurge::Wake,Center);
    P.Kit.Surges=1<<VMSurge::Wake;
    Check(Primed(P,Left)<0,TEXT("pair removed"));
    auto Complete=[&](int Pair)
    {
        Trigger(P,Pair*2,Center);
        Trigger(P,Pair*2+1,Center);
        Check(P.ComboBursts==1,TEXT("one multicast"));
    };
    Reset(0);
    Complete(0);
    Check(S.Foes[0].HP==4820 && S.Foes[3].HP==4820 && S.Foes[4].HP==5000,TEXT("four distinct arcs"));
    Reset(0);
    S.Level.Solids.Add(FBox(FVector(60,-100,0),FVector(90,100,500)));
    Complete(0);
    Check(S.Foes[0].HP==4820 && S.Foes[1].HP==5000,TEXT("arc cover"));
    S.Level.Solids.Reset();
    Reset(1);
    S.Foes[0].Freeze=1;
    Complete(1);
    Check(P.DashCooldown==0 && S.Foes[0].HP==4790 && S.Foes[1].HP==4910,TEXT("shatter bonus and dash"));
    Reset(2);
    const FVector Near=P.Origin()+FVector(300,0,0);
    S.Foes.SetNum(2);
    S.Foes[0].Pos=Near-FVector(0,0,42);
    S.Foes[1].Pos=Near+FVector(550,0,-42);
    S.Foes[1].HP=7000;
    Complete(2);
    Check(S.Foes[1].HP<6700 && S.Foes[0].HP<5000 && S.Foes[1].Burn>0,TEXT("ignite toughest and pack"));
    Reset(3);
    Complete(3);
    Check(P.Kit.HP==35 && P.Kit.Barrier==20 && P.Guard==2.5f,TEXT("lifeline"));
    Reset(4);
    S.Foes[1].Boss=true;
    S.Foes[2].Pos.X=1200;
    Complete(4);
    Check(S.Foes[0].Burn>0 && S.Foes[0].Freeze>2 && S.Foes[1].Freeze>0 && S.Foes[1].Freeze<.4f &&
          S.Foes[2].HP==5000,TEXT("winter poison and boss limit"));
    Reset(5);
    P.Kit.Ammo=0;
    Complete(5);
    Check(Charged(P) && P.Kit.Ammo==P.Kit.MaxAmmo(),TEXT("thunderhead loaded"));
    P.HitMark=0;
    P.Confirm(30,true,false);
    P.Confirm(12,false,false);
    Check(P.Crit && P.ShownDamage==42,TEXT("charged critical feedback"));
    S.RunClock+=4.01f;
    Check(!Charged(P),TEXT("thunderhead duration"));
    UE_LOG(LogTemp,Display,TEXT("VM PAIR powers=12 orders=12 checks=%d errors=%d"),Checks,Errors);
    return !Errors;
}
#endif
