#include "VMLink.h"
#if !UE_BUILD_SHIPPING
#include "VMGame.h"
#include "VMLinkFX.h"
#include "VMReaction.h"

bool VMLink::Test(AVMState& S,AVMPilot& P)
{
    if(!S.Test || !P.HasAuthority() || P.GetNetMode()!=NM_Standalone) return false;
    TGuardValue<FVMRun> Run(S.Run,FVMRun());
    TGuardValue<FVMKit> Kit(P.Kit,FVMKit());
    TGuardValue<FVMLevel> Level(S.Level,FVMLevel());
    TGuardValue<TArray<FVMFoe>> Foes(S.Foes,{});
    TGuardValue<VMHit::FQueue> Queue(P.HitQueue,{});
    TGuardValue<float> Volume(P.Volume,0),Mark(P.HitMark,0),Shown(P.ShownDamage,0),Buff(P.Buff,0);
    TGuardValue<bool> Secondary(P.Proc,false),Blade(P.IsMelee,false),Crit(P.Crit,false);
    TGuardValue<FVMLinkCharge> Charge(P.LinkCharge,FVMLinkCharge());
    TGuardValue<int32> Bursts(P.LinkBursts,0);
    auto& K=P.Kit;
    int Checks=0,Errors=0;
    auto Check=[&](bool Ok,const TCHAR* Why){
        ++Checks;
        if(Ok) return;
        ++Errors;
        UE_LOG(LogTemp,Error,TEXT("VM LINK FAIL %s gun=%d power=%d slot=%d"),Why,K.Gun,K.Power,P.LinkCharge.Slot);
    };
    auto& R=S.Run;
    R.Serial=500;
    R.Stage=VM::Fight;
    R.Countdown=0;
    R.WaveBand=1;
    const FVector Start=P.Origin()+FVector(700,0,1);
    auto Set=[&](int Id){
        K=FVMKit();
        K.HP=90;
        Equip(K,Id);
        P.LinkBursts=0;
        P.LinkCharge={};
        S.Level.Solids.Reset();
        S.Foes.Reset();
        for(int I=0;I<8;++I)
        {
            auto& F=S.Foes.AddDefaulted_GetRef();
            F.Type=0;
            F.HP=F.MaxHP=5000;
            F.Pos=Start+FVector(0,I*74,0);
            F.Arrival=1;
        }
    };
    FRandomStream Roll(85);
    for(int I=0;I<int(UE_ARRAY_COUNT(VM::Ops));++I)
    for(int A=0;A<2;++A)
    for(int Id=0;Id<int(UE_ARRAY_COUNT(VM::Guns));++Id)
    {
        K=FVMKit();
        K.Op=I; K.Alt=A;
        K.Gun=Id;
        K.Power=VM::Ops[I].Power;
        K.Blade=VM::Ops[I].Blade;
        Check(!Mask(K),TEXT("starters are plain"));
        K.BladeRoll=FVMRoll::Make(Roll,VMGear::Melee,K.Blade,1);
        Check(Mask(K)==(VMReaction::Element(K,2)==K.Arm().Element?4:0),TEXT("only the paired roll counts"));
        K.GunRoll=FVMRoll::Make(Roll,VMGear::Firearm,Id,1);
        int Expected=0;
        for(int Slot=1;Slot<=3;++Slot)
            if(VMReaction::Element(K,Slot)==K.Arm().Element) Expected|=1<<Slot;
        Check(Mask(K)==Expected,TEXT("found gun sources"));
    }
    for(int E=0;E<6;++E)
    {
        Set(E);
        Check(Element(K)==E && (Mask(K)&2) && K.GunRoll.Valid(VMGear::Firearm,K.Gun),TEXT("practice pair"));
        Arm(P,1);
        Check(Charged(P),TEXT("charge"));
        Arm(P,3);
        Hit(P,-1);
        P.Proc=true; Hit(P,0); P.Proc=false;
        P.IsMelee=true; Hit(P,0); P.IsMelee=false;
        Tick(P,30);
        Check(Charged(P) && P.LinkCharge.Slot==1 && !P.LinkBursts,TEXT("misses preserve one charge"));
        Hit(P,0);
        constexpr int Caps[]={4,5,6,4,3,6};
        int Count=0;
        for(const auto& F:S.Foes) Count+=int(F.HP<F.MaxHP);
        Check(!Charged(P) && Rest(P)==Cooldown && Count==Caps[E],TEXT("one bounded release"));
        Check(K.DamageDone>0 && K.Output.Effects==K.DamageDone && K.Output.Valid(K.DamageDone),TEXT("personal damage"));
        auto& F=S.Foes[2];
        if(E==VM::Kinetic) Check(F.RecoilTravel.Y>0,TEXT("knockback"));
        if(E==VM::Void) Check(F.RecoilTravel.Y<0,TEXT("pull"));
        if(E==VM::Cold) Check(F.Freeze==2 && F.ControlLock>2,TEXT("freeze"));
        if(E==VM::Toxic) Check(K.HP==90 && K.Barrier==18 && F.Burn>0,TEXT("leech cap"));
        if(E==VM::Heat) Check(F.Burn>=3.5f && F.BurnDamage>=9,TEXT("ignite"));
        const int Damage=K.DamageDone;
        Disarm(P); Arm(P,1); Hit(P,0);
        Check(P.LinkBursts==1 && K.DamageDone==Damage && !Charged(P),TEXT("swap cannot clear rest"));
        Tick(P,Cooldown);
        Arm(P,1); ++R.Serial; Tick(P,0);
        Check(!Charged(P) && P.LinkCharge.Room==INDEX_NONE,TEXT("room boundary"));
    }

    Set(VM::Shock);
    for(int I=1;I<8;++I) S.Foes[I].Pos=Start+FVector(0,I*670,0);
    Arm(P,1); Hit(P,0);
    Check(S.Foes[4].HP<5000 && S.Foes[5].HP==5000,TEXT("lightning hops from last enemy"));
    Set(VM::Cold);
    S.Foes[0].Boss=true; S.Foes[1].ControlLock=2;
    Arm(P,1); Hit(P,0);
    Check(S.Foes[0].Freeze==.5f && !S.Foes[1].Freeze,TEXT("boss resistance and control immunity"));
    Set(VM::Void);
    S.Foes[2].Boss=true;
    Arm(P,1); Hit(P,0);
    Check(S.Foes[2].RecoilTravel.IsNearlyZero(),TEXT("boss stands ground"));
    Set(VM::Kinetic);
    S.Level.Solids.Add(FBox(Start+FVector(-200,13,-40),Start+FVector(200,40,300)));
    Arm(P,2); Hit(P,0);
    Check(S.Foes[0].HP<5000 && S.Foes[1].HP==5000 && S.Foes.Last().HP==5000,TEXT("solid cover"));
    Set(VM::Kinetic);
    K.GunRoll={};
    K.PowerRoll=FVMRoll::Make(Roll,VMGear::Ordnance,K.Power,2);
    Arm(P,3);
    Check(!Charged(P),TEXT("unrelated found item"));
    Arm(P,1); Check(Charged(P),TEXT("found ordnance with starter rifle"));
    K.Power=2; Tick(P,0); K.Power=0;
    Check(!Charged(P),TEXT("stale partner"));
    Set(VM::Kinetic);
    R.Stage=VM::Base; Arm(P,1);
    R.Stage=VM::Fight; R.WaveBand=0; Arm(P,3); R.WaveBand=1;
    Check(!Charged(P),TEXT("no base or spawn priming"));
    Arm(P,3);
    Check(Charged(P),TEXT("tactical pair"));
    K.HP=0; Tick(P,0); K.HP=90;
    Check(!Charged(P),TEXT("downed"));
    Arm(P,1);
    S.Foes[0].HP=0; Hit(P,0);
    Check(S.Foes[1].HP<5000 && P.LinkBursts==1,TEXT("fatal impact still anchors blast"));
    S.LinkImpact(&P,R.Serial-1,0,Start,Start);
    Check(P.LinkBursts==1,TEXT("reject old room cue"));
    VMLinkFX::Reset(S);
    UE_LOG(LogTemp,Display,TEXT("VM LINK RULES checks=%d errors=%d"),Checks,Errors);
    return !Errors;
}
#endif
