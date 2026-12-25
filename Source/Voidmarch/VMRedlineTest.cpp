#include "VMRedline.h"
#if !UE_BUILD_SHIPPING
#include "VMGame.h"
#include "VMRedlineFX.h"

bool VMRedline::Test(AVMState& S,AVMPilot& P)
{
    if(!S.Test || !P.HasAuthority() || P.GetNetMode()!=NM_Standalone) return false;
    TGuardValue<FVMRun> Run(S.Run,FVMRun());
    TGuardValue<FVMKit> Kit(P.Kit,FVMKit());
    TGuardValue<FVMLevel> Level(S.Level,FVMLevel());
    TGuardValue<TArray<FVMFoe>> Foes(S.Foes,{});
    TGuardValue<VMHit::FQueue> Queue(P.HitQueue,{});
    TGuardValue<float> Volume(P.Volume,0),Buff(P.Buff,0),Mark(P.HitMark,0),Shown(P.ShownDamage,0);
    TGuardValue<float> Grenade(P.Grenade,8),Dash(P.DashCooldown,1),Guard(P.Guard,0);
    TGuardValue<bool> Secondary(P.Proc,false),Blade(P.IsMelee,false),Crit(P.Crit,false);
    TGuardValue<FVMRedlineState> State(P.RedlineState,{});
    TGuardValue<int32> Bursts(P.RedlineBursts,0),Damage(P.RedlineDamage,0),Shielded(P.RedlineAbsorbed,0);
    auto& K=P.Kit;
    auto& R=S.Run;
    auto& C=P.RedlineState;
    int Checks=0,Errors=0;
    auto Check=[&](bool Ok,const TCHAR* Why){
        ++Checks;
        if(Ok) return;
        ++Errors;
        UE_LOG(LogTemp,Error,TEXT("VM REDLINE FAIL %s id=%d charges=%d hits=%d"),Why,K.Redline,C.Count,P.RedlineBursts);
    };
    R.Serial=703;
    R.Stage=VM::Fight;
    R.Countdown=0;
    R.WaveBand=1;
    const FVector Start=P.Origin()+FVector(700,0,-42);
    auto Prepare=[&](int Id){
        K=FVMKit();
        K.HP=100;
        K.Op=1;
        K.Redline=Id;
        K.RedlineActive=true;
        K.RedlineStop=1;
        Reset(P);
        P.RedlineBursts=P.RedlineDamage=0;
        S.Level.Solids.Reset();
        S.Foes.Reset();
        for(int I=0;I<7;++I)
        {
            auto& F=S.Foes.AddDefaulted_GetRef();
            F.Arrival=1;
            F.HP=F.MaxHP=10000;
            F.Pos=Start+FVector(I*75,0,0);
        }
    };
    Check(Valid(K),TEXT("old kit"));
    K.RedlineActive=true;
    Check(!Valid(K),TEXT("invalid activation"));
    Prepare(Count+1);
    Check(!Valid(K) && !K.Overclocked(),TEXT("invalid id"));
    Prepare(Splitstream);
    K.Shield(100);
    P.Wound(16);
    Check(K.Barrier==5 && K.HP==100 && P.RedlineAbsorbed==20,TEXT("reduced cap and 25 percent extra damage"));
    K.RedlineActive=false;
    P.Guard=0;
    K.Shield(100);
    P.Wound(16);
    Check(K.Barrier==59 && K.HP==100 && P.RedlineAbsorbed==36,TEXT("standard protection restored"));
    Arm(P,Splitstream); Shot(P,0,true,true);
    Check(C.Count==0 && !P.RedlineBursts,TEXT("safety"));
    for(int Id=1;Id<=Count;++Id)
    {
        Prepare(Id);
        Check(Valid(K) && *Name(Id) && *Trigger(Id) && *Benefit(Id) && !Status(P).IsEmpty(),TEXT("definition"));
        const bool Armed=Id==Splitstream || Id==SkyVolley || Id==Rimeburst;
        R.WaveBand=0; Arm(P,Id); R.WaveBand=1;
        R.Stage=VM::Gate; Arm(P,Id); R.Stage=VM::Fight;
        P.Proc=true; Arm(P,Id); Melee(P,0); Shot(P,0,true,true); P.Proc=false;
        Shot(P,0,false,false);
        Check(!C.Count && !P.RedlineBursts,TEXT("no secondary or pre-combat triggers"));
        if(Id==Deadeye)
        {
            Shot(P,0,true,false); Shot(P,0,true,false); Shot(P,INDEX_NONE,false,false);
            Check(C.Count==0,TEXT("miss breaks streak"));
            Shot(P,0,true,false); Shot(P,0,false,false);
            Check(C.Count==0,TEXT("body breaks streak"));
            Shot(P,0,true,false); Shot(P,0,true,false);
        }
        if(Armed)
        {
            Arm(P,Id); Arm(P,Id);
            Shot(P,INDEX_NONE,false,false);
            Check(C.Count==(Id==Splitstream?4:Id==SkyVolley?5:1),TEXT("refresh without stacking, miss preserved"));
        }
        if(Id==Faultbreaker) Melee(P,0);
        else Shot(P,0,true,true);
        int Injured=0;
        for(auto& F:S.Foes) Injured+=int(F.HP<F.MaxHP);
        Check(Injured==(Id==Splitstream?3:Id==Deadeye?4:5) && P.RedlineBursts==1,TEXT("target cap"));
        Check(P.RedlineDamage>0 && K.DamageDone==P.RedlineDamage && K.Output.Effects==K.DamageDone &&
            K.Output.Valid(K.DamageDone),TEXT("owner effect credited once"));
        if(Id==LastEmber) Check(S.Foes[1].Burn>3,TEXT("fire"));
        if(Id==Rimeburst) Check(S.Foes[0].Freeze==2 && P.Grenade==5,TEXT("ice and refund"));
        if(Id==Faultbreaker) Check(S.Foes[1].RecoilTravel.X>0 && P.DashCooldown<.5f,TEXT("knockback and refund"));
        for(int I=0;I<6;++I){Shot(P,0,true,true);Melee(P,0);}
        Check(P.RedlineBursts==(Id==Splitstream?4:Id==SkyVolley?5:1) && !C.Count,TEXT("cooldown or exhaustion"));
        Tick(P,3);
        Check(!C.Until,TEXT("cooldown elapsed"));
        Arm(P,Id); ++R.Serial; Tick(P,.01f);
        Check(!C.Count && C.Room==INDEX_NONE,TEXT("room reset"));
    }
    Prepare(Splitstream);
    Arm(P,Splitstream);
    K.HP=0; Tick(P,.1f); K.HP=100; Shot(P,0,true,true);
    Check(!C.Count && !P.RedlineBursts,TEXT("lost on down"));
    S.Foes[0].HP=0;
    S.Foes[1].Arrival=.2f;
    Arm(P,Splitstream); Shot(P,0,false,false);
    Check(S.Foes[1].HP==10000 && S.Foes[2].HP<10000,TEXT("fatal hit chains past arriving enemy"));
    Prepare(Rimeburst);
    S.Foes[0].Boss=true;
    S.Foes[1].ControlLock=2;
    S.Level.Solids.Add(FBox(Start+FVector(100,-200,-40),Start+FVector(120,200,300)));
    Arm(P,Rimeburst); Shot(P,0,false,false);
    Check(S.Foes[0].Freeze==.5f && !S.Foes[1].Freeze && S.Foes[2].HP==10000,TEXT("boss, control lock and wall"));
    VMRedlineFX::Reset(S);
    UE_LOG(LogTemp,Display,TEXT("VM REDLINE RULES checks=%d errors=%d"),Checks,Errors);
    return Errors==0;
}
#endif
