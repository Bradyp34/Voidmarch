#include "VMEvade.h"
#if !UE_BUILD_SHIPPING
#include "VMGame.h"
#include "VMMove.h"
#include "VMEvadeArt.h"

bool VMEvade::Test(AVMPilot& P)
{
    if(!P.State || P.GetNetMode()!=NM_Standalone || !P.State->Test || P.State->Team().Num()!=1) return false;
    auto& S=*P.State;
    TGuardValue<FVMRun> Run(S.Run,FVMRun());
    TGuardValue<FVMKit> Kit(P.Kit,FVMKit());
    TGuardValue<FVMLevel> Level(S.Level,FVMLevel());
    TGuardValue<TArray<FVMFoe>> Foes(S.Foes,{});
    TGuardValue<TArray<FVMEffect>> Fx(S.Effects,{});
    TGuardValue<int32> Pending(S.Pending,0),Last(P.EvadeId,INDEX_NONE);
    TGuardValue<FWindow> Window(P.Evade,{});
    TGuardValue<float> Volume(P.Volume,0),Guard(P.Guard,0),Age(S.FightAge,1.f),
        Grenade(P.Grenade,10.f),Skill(P.Skill,10.f),Flash(P.EvadeFlash,0);
    int Checked=0,Errors=0;
    auto Check=[&](bool Good,const TCHAR* Why)
    {
        ++Checked;
        if(!Good)
        {
            ++Errors;
            UE_LOG(LogTemp,Error,TEXT("VM EVADE FAIL %s skill=%.1f flash=%.2f id=%d"),Why,P.Skill,P.EvadeFlash,P.EvadeId);
        }
    };
    for(int Id=0;Id<3;++Id) Check(S.EvadeSounds.IsValidIndex(Id) && S.EvadeSounds[Id],TEXT("cooked cue"));
    auto& R=S.Run;
    R.Stage=VM::Fight; R.Countdown=0; R.World=0; R.Leg=1; R.Serial=33; R.WaveBand=0;
    P.Kit.Op=4; P.Kit.HP=100;
    Start(P);
    Check(P.Evade.Room==INDEX_NONE,TEXT("safe spawn"));
    R.WaveBand=1;
    R.Stage=VM::Gate;
    Start(P);
    Check(P.Evade.Room==INDEX_NONE,TEXT("shopping"));
    R.Stage=VM::Fight;
    const FVector Here=P.GetActorLocation(),Back=Here-FVector(0,340,0);
    auto Arm=[&](){
        S.FightAge=1;
        Start(P);
        P.Evade.Start=Back;
        P.Evade.Feet-=FVector(0,340,0);
        S.FightAge+=.16f;
    };
    Arm();
    ++R.Serial;
    Check(!Armed(P),TEXT("previous room"));
    Arm();
    S.FightAge+=.19f;
    Check(!Armed(P),TEXT("too early"));
    Arm();
    P.Evade.Start=Here+FVector(23,0,0);
    Check(!Armed(P),TEXT("blocked by wall"));
    Arm();
    Escaped(P,0,Back);
    P.Guard=1;
    P.Wound(20);
    Resolve(S);
    Check(!P.EvadeFlash && P.Skill==10 && P.Kit.HP==100,TEXT("guarded contact cancels the dodge"));
    P.Guard=0;
    Arm();
    Escaped(P,0,Back);
    Escaped(P,1,Here);
    Check(P.Evade.Pending && P.Evade.Attacker==0 && P.Skill==10,TEXT("first escape held until end of frame"));
    Resolve(S);
    Escaped(P,0,Here);
    Resolve(S);
    Check(P.EvadeFlash>0 && P.EvadeId==4 && P.Skill==7 && P.Grenade==7 && !Armed(P),TEXT("one counter per dash"));
    Arm();
    P.Kit.HP=0;
    Escaped(P,0,Back);
    Resolve(S);
    Check(P.Skill==7,TEXT("downed"));
    Reset(S);
    UE_LOG(LogTemp,Display,TEXT("VM EVADE RULES checks=%d errors=%d"),Checked,Errors);
    return !Errors;
}
#endif
