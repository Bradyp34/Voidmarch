#include "VMRange.h"
#if !UE_BUILD_SHIPPING
#include "GameFramework/PlayerController.h"
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"

void VMRange::Test(AVMState& S,AVMPilot& P,APlayerController& PC,int Step,bool Snaps)
{
    static int Errors=0,Verified=0,Generation=0;
    static float PausedAt=0,VolleyLoss=0;
    static FVMRun Account;
    constexpr int Count=UE_ARRAY_COUNT(VM::Guns);
    constexpr int StartFrame=90,Period=21,EndFrame=StartFrame+Period*Count;
    const auto& K=P.Kit;
    auto Check=[&](bool Pass,const TCHAR* What)
    {
        if(Pass) return;
        ++Errors;
        UE_LOG(LogTemp,Error,TEXT("VM RANGE FAIL step=%d gun=%d %s"),Step,K.Gun,What);
    };
    auto Finish=[&]()
    {
        UE_LOG(LogTemp,Display,TEXT("VM RANGE COMPLETE guns=%d errors=%d"),Verified,Errors);
        S.Test=false;
        FPlatformMisc::RequestExitWithStatus(false,Errors?3:0);
    };
    auto Picture=[&](const TCHAR* Name)
    {
        if(!Snaps) return;
        const FString Dir=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Review"));
        IFileManager::Get().MakeDirectory(*Dir,true);
        FScreenshotRequest::RequestScreenshot(Dir/(FString(Name)+TEXT(".png")),false,false);
    };
    auto Press=[&](int When,FKey Key)
    {
        if(Step<When || Step>When+3) return;
        P.Auto=false;
        if(Step==When || Step==When+2)
            PC.InputKey(FInputKeyEventArgs::CreateSimulated(Key,Step==When?IE_Pressed:IE_Released,Step==When?1.f:0.f));
    };
    if(Step==8)
    {
        Check(S.Run.Stage==VM::Base && P.Screen==VM::Title && S.Profile,TEXT("clean title"));
        if(!S.Profile){Finish();return;}
        Account=S.Profile->Account;
        P.Choose(0);
    }
    if(Step<12) return;
    if(!Active(S) || S.Foes.Num()!=5 || S.Puppets.Num()<5)
    {
        Check(false,TEXT("missing range or targets"));
        Finish();
        return;
    }
    if(Step==15)
    {
        Check(P.Screen==VM::None && Select(P,0),TEXT("launch"));
        Check(!Select(P,Count) && !Select(P,-1),TEXT("invalid gun accepted"));
    }
    Press(19,EKeys::Left);
    if(Step==24) Check(K.Gun==Count-1,TEXT("previous wraps"));
    Press(25,EKeys::MouseScrollDown);
    if(Step==30) Check(K.Gun==0,TEXT("wheel wraps"));
    Press(32,EKeys::P);
    if(Step==37)
    {
        Check(P.Screen==VM::Pause,TEXT("pause input"));
        PausedAt=S.RunClock;
    }
    if(Step==44)
    {
        Check(S.RunClock==PausedAt,TEXT("range advanced while paused"));
        P.Choose(0);
    }
    if(Step==51) Check(S.RunClock>PausedAt && P.Screen==VM::None,TEXT("resume"));
    if(Step==56) PC.SetControlRotation(FRotator(-4,0,0));
    if(Step==81) Picture(TEXT("70-Range"));

    if(Step>=StartFrame && Step<EndFrame)
    {
        const int Gun=(Step-StartFrame)/Period;
        const int Beat=(Step-StartFrame)%Period;
        const int Target=Gun<2?1:Gun==5?3:0;
        auto& F=S.Foes[Target];
        const auto& Actor=S.Puppets[Target];
        if(Beat==0)
        {
            Check(Select(P,Gun) && K.Gun==Gun && K.Shots==0 && !K.DamageDone &&
                K.Ammo==K.MaxAmmo() && P.HitNumbers.IsEmpty(),TEXT("switch did not reset"));
        }
        if(Beat>=3 && Beat<=8)
        {
            Check(Actor.Actor.IsValid(),TEXT("target puppet"));
            // Hit the bulwark low to exercise armor, then deliberately aim for the eye.
            const FVector Point=Target==1?Actor.Model.Core()-FVector(0,0,23):Actor.Model.WeakSpot();
            const FVector Dir=(Point-P.Origin()).GetSafeNormal();
            PC.SetControlRotation(Dir.Rotation());
            if(Beat==8)
            {
                const float Before=F.HP+F.Shield;
                P.Scoped=true;
                P.Act(0,0,Dir);
                P.Scoped=false;
                VolleyLoss=Before-F.HP-F.Shield;
            }
        }
        if(Beat==11)
        {
            const bool Fired=K.Shots==1 && K.Ammo==K.MaxAmmo()-1 && K.DamageDone>0 && VolleyLoss>0 &&
                P.HitNumbers.ContainsByPredicate([&](const auto& H){return H.Target==Target && H.Damage>0 && !H.Periodic;});
            Check(Fired,TEXT("real shot, impact or receipt missing"));
            if(Fired) ++Verified;
            if(Gun==0) Check(P.HitNumbers.ContainsByPredicate([](const auto& H){return H.Armor;}),TEXT("armor"));
            if(Gun==1)
            {
                int Lines=0,Pellets=0;
                float Total=0;
                for(const auto& H:P.HitNumbers) if(H.Target==1 && !H.Periodic)
                {
                    ++Lines;
                    Pellets+=H.Count;
                    Total+=H.Damage;
                }
                Check(Lines==1 && Pellets>1 && FMath::IsNearlyEqual(Total,VolleyLoss,.02f) &&
                    K.DamageDone==FMath::RoundToInt(Total),
                    TEXT("one combined figure for shotgun volley"));
                UE_LOG(LogTemp,Display,TEXT("VM RANGE VOLLEY lines=%d pellets=%d figure=%.2f actual=%.2f"),Lines,Pellets,Total,VolleyLoss);
            }
            if(Gun==2) Check(F.Shield<=0 && P.HitNumbers.ContainsByPredicate([](const auto& H){
                return H.Target==0 && H.Weak && H.Broken;}),TEXT("railcaster eye and shield break"));
            if(Gun==5) Check(P.HitNumbers.ContainsByPredicate([](const auto& H){
                return H.Target==2 || H.Target==4;}),TEXT("splash missing"));
        }
        if(Beat==17)
        {
            if(Gun==0) Picture(TEXT("70-Plate"));
            if(Gun==1) Picture(TEXT("70-Volley"));
            if(Gun==2) Picture(TEXT("70-Shield"));
            if(Gun==5) Picture(TEXT("70-Cluster"));
        }
    }
    if(Step==EndFrame)
    {
        P.Act(1,0,PC.GetControlRotation().Vector());
        Check(P.Reload>0,TEXT("live reload"));
        P.SetActorLocation(P.GetActorLocation()+FVector(145,0,0));
    }
    Press(EndFrame+3,P.Binds[VM::UseKey]);
    if(Step==EndFrame+9)
    {
        Check(K.Gun==Count-1 && K.Shots==0 && K.Ammo==K.MaxAmmo() && P.HitNumbers.IsEmpty() &&
            P.Reload<=0 && FVector::Dist2D(P.GetActorLocation(),S.Level.Start)<5,TEXT("reset input"));
        Generation=S.Foes[3].Reinforcement;
        S.DamageFoe(3,20000,VM::Kinetic,&P);
        Check(S.Foes[3].HP<=0,TEXT("target death"));
    }
    if(Step==EndFrame+118)
    {
        const auto& F=S.Foes[3];
        Check(F.HP==F.MaxHP && F.Reinforcement>Generation && P.HitNumbers.IsEmpty(),TEXT("respawn and clear numbers"));
        Check(K.Money==0 && S.Drops.IsEmpty() && !S.Pending && S.Run.Remaining==5 && !S.Run.Kills &&
            !S.Run.CanResume && S.Run.TotalKills==Account.TotalKills && S.Run.Secrets==Account.Secrets &&
            S.Run.XP==Account.XP && S.Run.Points==Account.Points,TEXT("range granted progress"));
        Check(S.Profile && FVMRun::StaticStruct()->CompareScriptStruct(&S.Profile->Account,&Account,0),
            TEXT("range changed account"));
        Check(Verified==Count,TEXT("incomplete gun coverage"));
        Finish();
    }
}
#endif
