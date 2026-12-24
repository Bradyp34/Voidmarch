#include "VMCore.h"
#if !UE_BUILD_SHIPPING
#include "VMGame.h"
#include "VMRange.h"
#include "GameFramework/PlayerController.h"
#include "UnrealClient.h"

bool VMCore::Test(AVMState& S,AVMPilot& P)
{
    if(!S.Test || S.GetNetMode()!=NM_Standalone || P.State!=&S) return false;
    TGuardValue<FVMKit> Kit(P.Kit,{});
    TGuardValue<FVMRun> Run(S.Run,{});
    TGuardValue<FVMLevel> Level(S.Level,{});
    TGuardValue<TArray<FVMFoe>> Foes(S.Foes,{});
    TGuardValue<VMHit::FQueue> Queue(P.HitQueue,{});
    TGuardValue<TArray<VMHit::FNumber>> Numbers(P.HitNumbers,{});
    TGuardValue<float> Mark(P.HitMark,0),Shown(P.ShownDamage,0),Guard(P.Guard,0);
    TGuardValue<bool> Crit(P.Crit,false),Proc(P.Proc,false);
    TGuardValue<FVMCore> Saved(P.OrdnanceCore,{});
    TGuardValue<float> Left(P.CoreLeft,0);
    TGuardValue<uint32> Sequence(P.CoreSequence,0);
    TGuardValue<int32> Uses(P.RangeCores,0);
    int Checks=0,Errors=0;
    auto Check=[&](bool Pass,const TCHAR* Why)
    {
        ++Checks;
        if(Pass) return;
        ++Errors;
        UE_LOG(LogTemp,Error,TEXT("VM CORE FAIL %s"),Why);
    };
    FRandomStream R(373);
    const FVector Eye=P.Origin(),At=Eye+FVector(750,0,0);
    auto Make=[&](int32 Id){return FVMRoll::Make(R,VMGear::Ordnance,Id,2);};
    const auto Roll=Make(0);
    S.Run.Stage=VM::Base;
    S.Run.WaveBand=3;
    S.Run.Countdown=0;
    Create(P,0,At,1,Roll);
    Check(P.OrdnanceCore.Id==INDEX_NONE,TEXT("no lobby cores"));
    S.Run.Stage=VM::Fight;
    Create(P,0,At,1,FVMRoll{});
    Create(P,12,At,1,Roll);
    Create(P,-1,At,1,Roll);
    Check(!Live(P),TEXT("starter and invalid gear excluded"));
    for(int32 Id=0;Id<12;++Id)
    {
        Create(P,Id,At,1,Make(Id));
        Check(Live(P) && P.OrdnanceCore.Id==Id && P.OrdnanceCore.Token==uint32(Id+1) && P.OrdnanceCore.Life==6,
            TEXT("one replacement per impact"));
    }
    Create(P,0,At,1,Roll);
    const auto Token=P.OrdnanceCore.Token;
    const FVector D=(P.OrdnanceCore.Point-Eye).GetSafeNormal();
    Check(Aim(P,Eye,D,10000)==&P && !Aim(P,Eye,-D,10000) && !Aim(P,Eye,D,300),TEXT("target, angle and distance"));
    Shoot(P,Eye,D.RotateAngleAxis(15,FVector::UpVector),10000);
    S.Level.Solids.Emplace(Eye+FVector(320,-200,-500),Eye+FVector(380,200,500));
    Shoot(P,Eye,D,10000);
    Check(!Aim(P,Eye,D,10000) && Live(P) && !P.Kit.Output.Cores,TEXT("no shots through cover"));
    S.Level.Solids.Reset();
    P.Kit.HP=0;
    Shoot(P,Eye,D,10000);
    P.Kit.HP=P.Kit.MaxHP();
    Tick(P,5.94f);
    Check(Live(P) && P.OrdnanceCore.Token==Token && P.OrdnanceCore.Life<.11f,TEXT("no downed shot or early expiry"));
    Tick(P,.06f);
    Check(!Live(P),TEXT("six second expiry"));
    Create(P,0,At,1,Roll);
    ++S.Run.Serial;
    Shoot(P,Eye,D,10000);
    Tick(P,.01f);
    Check(P.OrdnanceCore.Id==INDEX_NONE && !P.Kit.Output.Cores,TEXT("room change rejects stale shot"));
    auto& F=S.Foes.AddDefaulted_GetRef();
    F.Pos=At-FVector(0,0,42);
    F.HP=F.MaxHP=5000;
    F.Arrival=1;
    Create(P,0,At,1,Roll);
    P.Kit.Power=7;
    P.Kit.PowerRoll={};
    Shoot(P,Eye,D,10000);
    const int Loss=P.Kit.DamageDone;
    Shoot(P,Eye,D,10000);
    const auto& O=P.Kit.Output;
    Check(!Live(P) && Loss>0 && P.Kit.DamageDone==Loss && O.Cores==1 && O.CoreDamage==Loss &&
        O.Ordnance==Loss && !O.Effects && O.Valid(Loss) && !P.Proc,TEXT("single credit, captured roll and type"));
    P.Kit.Output.CoreDamage++;
    Check(!O.Valid(Loss),TEXT("bad damage rejected"));
    P.Kit.Output.CoreDamage--;
    Create(P,7,Eye,1,Make(7));
    Check(FVector::Dist(Eye,P.OrdnanceCore.Point)>120,TEXT("self cast leaves a reachable target"));
    Reset(P);
    Check(!Live(P) && !P.CoreLeft,TEXT("reset"));
    UE_LOG(LogTemp,Display,TEXT("VM CORE CHECKS checks=%d errors=%d"),Checks,Errors);
    return Errors==0;
}

void VMCore::Review(AVMState& S,AVMPilot& P,APlayerController& PC,int Step,bool Snaps)
{
    static int Errors=0,Count=0;
    static FVMRun Before;
    auto& K=P.Kit;
    constexpr int First=100,Period=162;
    auto Check=[&](bool Pass,const TCHAR* Why)
    {
        if(Pass) return;
        ++Errors;
        UE_LOG(LogTemp,Error,TEXT("VM CORE RANGE FAIL step=%d id=%d %s"),Step,K.Power,Why);
    };
    auto Press=[&](int When,FKey Key)
    {
        if(Step<When || Step>When+3) return;
        P.Auto=false;
        if(Step==When || Step==When+2)
            PC.InputKey(FInputKeyEventArgs::CreateSimulated(Key,Step==When?IE_Pressed:IE_Released,Step==When?1.f:0.f));
    };
    auto Photo=[&](const TCHAR* Name)
    {
        if(!Snaps) return;
        const FString Dir=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Review"));
        IFileManager::Get().MakeDirectory(*Dir,true);
        FScreenshotRequest::RequestScreenshot(Dir/FString::Printf(TEXT("73-%02d-%s.png"),K.Power,Name),false,false);
    };
    if(Step==8)
    {
        Check(S.Run.Stage==VM::Base && P.Screen==VM::Title && S.Profile,TEXT("title"));
        if(S.Profile) Before=S.Profile->Account;
        P.Choose(0);
    }
    if(Step<14) return;
    if(!VMRange::Active(S) || S.Foes.Num()!=5 || S.Puppets.Num()<5)
    {
        Check(false,TEXT("range did not load"));
        S.Test=false;
        FPlatformMisc::RequestExitWithStatus(false,3);
        return;
    }
    Press(19,EKeys::Left);
    if(Step==24) Check(K.Power==11,TEXT("previous wraps"));
    Press(25,EKeys::MouseScrollDown);
    if(Step==30) Check(K.Power==0,TEXT("wheel wraps"));
    Press(31,P.Binds[VM::PackKey]);
    if(Step==38)
    {
        Check(!K.PowerRoll.Level && !VMWeaponTrait::Enabled(P),TEXT("starter toggle"));
        Photo(TEXT("Starter"));
    }
    Press(42,P.Binds[VM::PackKey]);
    if(Step==50) Check(K.PowerRoll.Level==1 && P.RangeTraits,TEXT("found toggle"));
    Press(53,P.Binds[VM::UseKey]);
    if(Step==60) Check(!P.Grenade && !Live(P) && !K.Shots,TEXT("reset"));
    if(Step<First) return;
    const int Id=(Step-First)/Period,Beat=(Step-First)%Period;
    if(Id>=12)
    {
        Check(Count==12 && !S.Run.CanResume && !S.Run.Kills && !K.Output.Cores && S.Profile &&
            FVMRun::StaticStruct()->CompareScriptStruct(&Before,&S.Profile->Account,0),TEXT("isolated progress"));
        UE_LOG(LogTemp,Display,TEXT("VM CORE RANGE COMPLETE powers=%d errors=%d"),Count,Errors);
        S.Test=false;
        FPlatformMisc::RequestExitWithStatus(false,Errors?3:0);
        return;
    }
    // Actual input path and real launch, flight, fuse, spell wind-up and gunshot.
    const FVector Target=S.Foes[0].Pos+FVector(0,0,106);
    const FVector D=(Target-P.Origin()).GetSafeNormal();
    if(Beat==0)
    {
        Check(VMRange::Select(P,Id) && K.Power==Id && K.PowerRoll.Level==1 && !Live(P) && !P.RangeCores &&
            !VMWeaponTrait::Enabled(P) && !P.Grenade && !K.Shots,TEXT("distinct target reset"));
        PC.SetControlRotation(D.Rotation());
    }
    if(Beat==6) P.Act(3,0,D);
    if(Beat==10) Check(P.Grenade>0 && (Id==7 || !Live(P)),TEXT("impact timing"));
    if(Beat==14 && !Id) Photo(TEXT("Flight"));
    if(Beat==101)
    {
        Check(Live(P) && P.OrdnanceCore.Id==Id && P.OrdnanceCore.Life>3 && S.Thrown.IsEmpty(),TEXT("impact created core"));
        PC.SetControlRotation((P.OrdnanceCore.Point-P.Origin()).Rotation());
    }
    if(Beat==114)
    {
        Check(Aim(P,P.Origin(),PC.GetControlRotation().Vector(),10000)==&P,TEXT("visible in sights"));
        Photo(TEXT("Ready"));
    }
    if(Beat==121) P.Act(0,0,PC.GetControlRotation().Vector());
    if(Beat==130)
    {
        Check(!Live(P) && P.RangeCores==1 && K.Shots==1 && (Id==7?P.Guard>0:K.DamageDone>0),TEXT("shot released effect"));
        UE_LOG(LogTemp,Display,TEXT("VM CORE RANGE id=%d damage=%d uses=%d"),Id,K.DamageDone,P.RangeCores);
        Photo(TEXT("Release"));
        ++Count;
    }
    if(Beat==142) P.Act(0,0,PC.GetControlRotation().Vector());
    if(Beat==150) Check(K.Shots==2 && P.RangeCores==1,TEXT("repeat shot is harmless to spent core"));
}
#endif
