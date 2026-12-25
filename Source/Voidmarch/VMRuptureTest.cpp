#include "VMRupture.h"
#if !UE_BUILD_SHIPPING
#include "VMGame.h"
#include "VMFamily.h"
#include "VMNav.h"
#include "VMArena.h"
#include "Components/CapsuleComponent.h"

bool VMRupture::Test(AVMPilot& P)
{
    auto& S=*P.State;
    if(!S.Test || S.GetNetMode()!=NM_Standalone) return false;
    TGuardValue<FVMRun> Run(S.Run,FVMRun());
    TGuardValue<FVMLevel> Level(S.Level,FVMLevel());
    TGuardValue<FVMKit> Kit(P.Kit,FVMKit());
    TGuardValue<TArray<FVMFoe>> Foes(S.Foes,TArray<FVMFoe>());
    TGuardValue<bool> Blade(P.IsMelee,false),Proc(P.Proc,false),Seal(P.StruckSeal,false);
    TGuardValue<EVMSource> Damage(P.DamageSource,EVMSource::Gun);
    TGuardValue<float> Guard(P.Guard,0.f);
    auto& R=S.Run;
    R.Stage=VM::Fight;
    R.VisitVersion=FVMRun::CurrentVisit;
    R.World=0;
    R.Leg=3;
    R.Route=3;
    R.Seed=481537;
    R.Itinerary=VMTravel::Roll(R.Seed);
    FVMFoe& B=S.Foes.AddDefaulted_GetRef();
    int Cases=0,Errors=0;
    auto Check=[&](bool Pass,const TCHAR* Name)
    {
        ++Cases;
        if(!Pass){++Errors;UE_LOG(LogTemp,Error,TEXT("VM RUPTURE FAIL %s case=%d"),Name,Cases);}
    };
    Check(S.RuptureSounds.Num()==3 && !S.RuptureSounds.Contains(nullptr),TEXT("three combat cues"));
    auto Reset=[&](int32 Risk)
    {
        R.ChoiceBits=(Risk+1)<<2;
        FRandomStream Roll;
        B=VMNav::MakeFoe(R,0,0,true,Roll);
        B.MaxHP=10000;
        B.HP=6400;
        B.Shield=B.MaxShield=0;
        B.Arrival=1;
        B.Pos=P.GetActorLocation()+FVector(630,0,0);
        B.Pos.Z=0;
        P.StruckSeal=false;
    };
    float Prior=5;
    for(int Risk=0;Risk<3;++Risk)
    {
        Reset(Risk);
        Check(Tick(S,B,.01f) && B.RupturePhase==1 && B.Resolve==Risk+2 &&
            B.RuptureTime<Prior && !Field(S,B).IsEmpty(),TEXT("risk, target and phase"));
        Check(Threatens(S,B,P),TEXT("local warning over the locked zone"));
        Prior=B.RuptureTime;
        VMArena::Step(&S,.1f);
        Check(R.ArenaTime<=0 && R.ArenaCycle==0,TEXT("no second hazard during charge"));
        Check(Strike(S,B,&P,false,false,25)==.55f && B.Resolve==Risk+2,TEXT("body hits resist, never immune"));
        P.Proc=true;
        Strike(S,B,&P,true,false,100);
        P.Proc=false;
        Strike(S,B,&P,true,true,4);
        Strike(S,B,&P,true,false,0);
        Check(B.Resolve==Risk+2,TEXT("no chains, ticks or empty hits"));
        Strike(S,B,&P,true,false,25);
        Strike(S,B,&P,true,false,25);
        Check(B.Resolve==Risk+1,TEXT("one contact per trigger"));
        {
            TGuardValue<bool> Melee(P.IsMelee,true);
            Strike(S,B,&P,false,false,220);
            Check(B.Resolve==FMath::Max(0,Risk-1),TEXT("close attack breaks two segments"));
        }
        P.StruckSeal=false;
        Strike(S,B,&P,true,false,25);
        Check(B.BrokenTime==Stagger && !Threatens(S,B,P) && !B.RupturePhase && Field(S,B).IsEmpty() &&
            Strike(S,B,nullptr,false,true,2)==Bonus,TEXT("cancel and reward whole squad"));
        Tick(S,B,Stagger+.1f);
        Check(!Tick(S,B,.1f) && !B.RupturePhase && Strike(S,B,&P,true,false,25)==1,TEXT("no repeated cast"));
        B.HP=3100;
        Check(Tick(S,B,.05f) && B.RupturePhase==2,TEXT("final threshold"));
        const FVector Aim=B.RuptureTarget;
        P.Guard=10;
        const float Life=P.Kit.HP;
        Tick(S,B,B.RuptureTime+.01f);
        Check(!B.BrokenTime && B.RuptureTime<0 && B.RuptureTarget.Equals(Aim) &&
            Strike(S,B,&P,true,false,25)==1 && B.RuptureHits.Num()==1,TEXT("impact locked, late break rejected"));
        P.Guard=0;
        for(int I=0;I<60;++I) Tick(S,B,.05f);
        Check(!B.RupturePhase && P.Kit.HP==Life,TEXT("one hit per target including guard"));
    }
    Reset(2);
    B.Family=0;
    Check(!Tick(S,B,.1f),TEXT("legacy boss"));
    Reset(2);
    B.HP=3100;
    B.Attack=.7f;
    Check(!Tick(S,B,.1f),TEXT("let committed attacks resolve"));
    B.Attack=0;
    Check(Tick(S,B,.1f) && B.RupturePhase==2,TEXT("burst damage skips earlier cast"));
    B.HP=0;
    Check(!Tick(S,B,3.f) && P.Kit.HP==140,TEXT("no posthumous attack"));
    FZone Z{FVector(0,0,0),200.f,0};
    S.Level.Solids.Add(FBox(FVector(55,-100,0),FVector(85,100,200)));
    Check(!Exposed(S,Z,FVector(160,0,0)) && Exposed(S,Z,FVector(-160,0,0)),TEXT("cover"));
    UE_LOG(LogTemp,Display,TEXT("VM RUPTURE GAMEPLAY checks=%d errors=%d"),Cases,Errors);
    return Errors==0;
}
#endif
