#include "VMBlade.h"
#if !UE_BUILD_SHIPPING
#include "VMGame.h"
#include "VMRange.h"
#include "VMMove.h"
#include "GameFramework/PlayerController.h"
#include "UnrealClient.h"

bool VMBlade::Test(AVMState& S,AVMPilot& P)
{
    if(!S.Test || S.GetNetMode()!=NM_Standalone || P.State!=&S) return false;
    TGuardValue<FVMKit> Kit(P.Kit,{});
    TGuardValue<FVMRun> Run(S.Run,{});
    TGuardValue<FVMLevel> Level(S.Level,{});
    TGuardValue<TArray<FVMFoe>> Foes(S.Foes,{});
    TGuardValue<VMHit::FQueue> Queue(P.HitQueue,{});
    TGuardValue<TArray<VMHit::FNumber>> Numbers(P.HitNumbers,{});
    TGuardValue<float> Mark(P.HitMark,0),Shown(P.ShownDamage,0),Guard(P.Guard,0),Volume(P.Volume,0),Buff(P.Buff,0);
    TGuardValue<bool> Crit(P.Crit,false),Proc(P.Proc,false),Melee(P.IsMelee,false);
    int Checks=0,Errors=0;
    auto Check=[&](bool Pass,const TCHAR* Why)
    {
        ++Checks;
        if(Pass) return;
        ++Errors;
        UE_LOG(LogTemp,Error,TEXT("VM BLADE FAIL %s"),Why);
    };
    Reset(P);
    S.Run.Leg=1;
    auto& K=P.Kit;
    K.HP=100;
    K.Blade=0;
    const FVector D=FVector::ForwardVector,Here=P.GetActorLocation();
    auto& F=S.Foes.AddDefaulted_GetRef();
    F.Type=2;
    F.HP=F.MaxHP=20000;
    F.Pos=F.Source=Here+D*1000;
    F.Attack=.62f;
    F.Pattern=VMNav::Dart;
    const auto Party=S.Team();
    auto Try=[&](){return Intercept(S,0,0,Here+D*308,Here+D*116,Party);};
    S.Run.Stage=VM::Base;
    Begin(P,D);
    Check(!Try() && !P.ParryLeft,TEXT("no lobby return"));
    S.Run.Stage=VM::Fight;
    Begin(P,D);
    Tick(P,.31f);
    Check(!Try(),TEXT("early swing expired"));
    Begin(P,-D);
    Check(!Try(),TEXT("no rear catch"));
    Begin(P,D);
    F.Pattern=VMNav::Slam;
    Check(!Try(),TEXT("no ground catch"));
    F.Pattern=VMNav::Dart;
    F.Spent=1;
    Check(!Try(),TEXT("late swing cannot recall an impact"));
    F.Spent=0;
    Check(!Intercept(S,0,0,Here+D*307,Here+D*480,Party),TEXT("outbound"));
    Check(!Intercept(S,0,0,Here+D*450,Here+D*260,Party),TEXT("outside reach"));
    Check(Try() && F.Spent==1 && !P.ParryLeft && K.Output.Parries==1 && !K.Output.Arts &&
        K.Output.BladeDamage==150 && F.HP==19850,TEXT("starter return"));
    F.Spent=0;
    Check(!Try(),TEXT("one catch per swing"));
    FRandomStream R(753);
    K.BladeRoll=FVMRoll::Make(R,VMGear::Melee,0,2);
    Contact(P,0);
    Contact(P,0);
    Check(P.BladeHits==2 && !K.Output.Arts,TEXT("two contacts"));
    Begin(P,D);
    Tick(P,.25f);
    Check(Try() && P.BladeHits==2 && K.Output.Arts==1 && K.Output.Parries==2,TEXT("free art"));
    Check(!Try(),TEXT("no double credit"));
    Contact(P,0);
    Check(!P.BladeHits && K.Output.Arts==2 && K.Output.Melee==K.Output.BladeDamage &&
        K.DamageDone==K.Output.Melee && K.Output.Valid(K.DamageDone),TEXT("three contacts and subset damage"));
    auto Invalid=K.Output;
    ++Invalid.BladeDamage;
    Check(!Invalid.Valid(K.DamageDone),TEXT("reject excess damage"));
    Contact(P,0);
    Begin(P,D);
    K.HP=0;
    Tick(P,.01f);
    Check(!P.BladeHits && !P.ParryLeft && !P.ArtFlash && !P.ParryFlash,TEXT("downed reset"));
    Reset(P);
    UE_LOG(LogTemp,Display,TEXT("VM BLADE checks=%d errors=%d"),Checks,Errors);
    return !Errors;
}

void VMBlade::Review(AVMState& S,AVMPilot& P,APlayerController& PC,int Step,bool Snaps)
{
    static int Errors=0,Returned=0,Prompt=0,Hit=0;
    static FVMRun Before;
    auto& K=P.Kit;
    auto Check=[&](bool Pass,const TCHAR* Why)
    {
        if(Pass) return;
        ++Errors;
        UE_LOG(LogTemp,Error,TEXT("VM BLADE RANGE FAIL step=%d id=%d %s"),Step,K.Blade,Why);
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
        FScreenshotRequest::RequestScreenshot(Dir/FString::Printf(TEXT("75-%02d-%s.png"),K.Blade,Name),false,false);
    };
    if(Step==8)
    {
        Check(S.Run.Stage==VM::Base && P.Screen==VM::Title && S.Profile,TEXT("title"));
        if(S.Profile) Before=S.Profile->Account;
        P.Choose(0);
    }
    if(Step<14) return;
    if(!VMRange::Active(S) || S.Foes.Num()!=5)
    {
        Check(false,TEXT("range unavailable"));
        S.Test=false;
        FPlatformMisc::RequestExitWithStatus(false,3);
        return;
    }
    Press(19,EKeys::Left);
    if(Step==24) Check(K.Blade==4,TEXT("previous wraps"));
    Press(25,EKeys::MouseScrollDown);
    if(Step==30) Check(K.Blade==0,TEXT("wheel wraps"));
    Press(31,P.Binds[VM::PackKey]);
    if(Step==38) Check(!Enabled(P) && !VMWeaponTrait::Enabled(P),TEXT("starter"));
    Press(41,P.Binds[VM::UseKey]);
    if(Step<200) return;
    if(Step==200) Check(S.Foes[0].Spent && !P.RangeParries && !K.DamageTaken &&
        FMath::IsNearlyEqual(K.HP,K.MaxHP()*.65f),TEXT("practice shot harmless"));
    constexpr int Period=192;
    const int Id=(Step-200)/Period,Beat=(Step-200)%Period;
    if(Id==6)
    {
        // Three real melee swings against the nearby armored target.
        const FVector Aim=(S.Foes[1].Pos+FVector(0,0,100)-P.Origin()).GetSafeNormal();
        if(!Beat)
        {
            Check(VMRange::Select(P,0),TEXT("reset for melee"));
            const FVector Spot=S.Foes[1].Pos+(S.Level.Start-S.Foes[1].Pos).GetSafeNormal2D()*218.+FVector(0,0,92);
            P.SetActorLocation(Spot,false,nullptr,ETeleportType::TeleportPhysics);
            PC.SetControlRotation((S.Foes[1].Pos+FVector(0,0,100)-P.Origin()).Rotation());
        }
        if(Beat==5 || Beat==56 || Beat==107) P.Act(2,0,Aim);
        if(Beat==70){Check(P.BladeHits==2 && P.RangeArts==0,TEXT("two swings"));Photo(TEXT("Charge"));}
        if(Beat==117){Check(P.RangeArts==1 && !P.BladeHits && !P.RangeParries,TEXT("melee release"));Photo(TEXT("Swing"));}
        return;
    }
    if(Id>6)
    {
        Check(Returned==6 && !S.Run.CanResume && !S.Run.Kills && !K.Output.Arts && !K.Output.Parries &&
            S.Profile && FVMRun::StaticStruct()->CompareScriptStruct(&Before,&S.Profile->Account,0),TEXT("isolated progress"));
        UE_LOG(LogTemp,Display,TEXT("VM BLADE RANGE COMPLETE returns=%d arts=5 errors=%d"),Returned,Errors);
        S.Test=false;
        FPlatformMisc::RequestExitWithStatus(false,Errors?3:0);
        return;
    }
    if(!Beat)
    {
        P.RangeTraits=Id>0;
        Check(VMRange::Select(P,FMath::Max(0,Id-1)) && Enabled(P)==P.RangeTraits &&
            !P.RangeParries && !P.RangeArts && !P.BladeHits,TEXT("reset"));
        PC.SetControlRotation((S.Foes[0].Pos+FVector(0,0,104)-P.Origin()).Rotation());
        Prompt=Hit=0;
    }
    if(!Prompt && Incoming(P))
    {
        Prompt=Step;
        if(Id) Photo(TEXT("Ready"));
    }
    if(Prompt) Press(Prompt+5,P.Binds[VM::MeleeKey]);
    if(P.RangeParries && !Hit) Hit=Step;
    if(Hit && Step==Hit+10) Photo(Id?TEXT("Release"):TEXT("Starter"));
    if(Beat==Period-1)
    {
        Check(Prompt && Hit && P.RangeParries==1 && P.RangeArts==(Id?1:0) && !P.BladeHits &&
            !K.DamageTaken && K.DamageDone>0 && !K.Output.BladeDamage,TEXT("one reflected dart and correct art"));
        UE_LOG(LogTemp,Display,TEXT("VM BLADE RANGE found=%d id=%d prompt=%d hit=%d parries=%d arts=%d damage=%d"),
            int(Id>0),K.Blade,Prompt,Hit,P.RangeParries,P.RangeArts,K.DamageDone);
        Returned+=P.RangeParries;
    }
}
#endif
