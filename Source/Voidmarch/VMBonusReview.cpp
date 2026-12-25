#include "VMGame.h"
#if !UE_BUILD_SHIPPING
#include "VMCacheLayout.h"
#include "VMObjective.h"
#include "VMVisit.h"
#include "VMNav.h"
#include "VMReward.h"
#include "VMBuild.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UnrealClient.h"

// Timed and late finishes in both races, with live inputs at the cache.
// Use the real generated level and objective, isolate it from enemy waves.
void VMBonusReview(AVMState& S,AVMPilot& P,APlayerController& PC,int Frame,bool Capture)
{
    static int Errors=0;
    static FVMKit Expected;
    const int Test=(Frame-1)/180,Beat=(Frame-1)%180;
    const bool Rod=Test<2, OnTime=Test%2==0;
    auto& R=S.Run;
    auto Check=[&](bool OK,const TCHAR* Label){
        if(OK) return;
        ++Errors;
        UE_LOG(LogTemp,Error,TEXT("VM FAIL bonus scene=%d beat=%d %s"),Test,Beat,Label);
    };
    if(Test>=4)
    {
        UE_LOG(LogTemp,Display,TEXT("VM BONUS REVIEW races=4 errors=%d"),Errors);
        S.Test=false;
        FPlatformMisc::RequestExitWithStatus(false,Errors?3:0);
        return;
    }
    const auto Photo=[&](FString Name){
        if(!Capture) return;
        const FString Dir=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Review"));
        IFileManager::Get().MakeDirectory(*Dir,true);
        FScreenshotRequest::RequestScreenshot(Dir/(TEXT("84-")+Name+TEXT(".png")),false,false);
    };
    const auto Place=[&](FVector At){
        At.Z=S.Level.Floor(At)+92;
        P.GetCharacterMovement()->StopMovementImmediately();
        P.SetActorLocation(At,false,nullptr,ETeleportType::TeleportPhysics);
    };
    if(Beat==0)
    {
        PC.FlushPressedKeys();
        P.Menu(VM::None);
        P.Kit=FVMKit();
        R.VisitVersion=FVMRun::CurrentVisit;
        R.Seed=483417;
        R.Itinerary=VMTravel::Roll(R.Seed);
        R.World=Rod?4:3;
        R.ChoiceBits=3<<2;
        S.SetRoom(2,2,false);
        S.OpeningBudget=S.Pending=S.SpawnIndex=R.Remaining=0;
        R.WaveBand=3;
        Check(R.Destination()==(Rod?9:4) && VMVisit::Alternate(R)==Rod,TEXT("ordered course"));
        Check(!R.BonusTime && !R.ObjectiveBonus && !P.Kit.Claimed,TEXT("ready for a new race"));
        Check(VMCacheLayout::PageAt(-60,-280)==0 && VMCacheLayout::PageAt(130,-280)==1 &&
            VMCacheLayout::PageAt(79,-280)==INDEX_NONE && VMCacheLayout::PageAt(103,-251)==INDEX_NONE,
            TEXT("mouse tab regions"));
    }
    if(Beat<=96)
    {
        const auto Nodes=VMObjective::Nodes(&S);
        if(Nodes.Num()!=3){Check(false,TEXT("three live props"));return;}
        const int I=Beat<34?0:Beat<62?1:2;
        const auto& N=Nodes[I];
        const FVector Aim=VMObjective::Center(R,N);
        if(Beat==0 || Beat==34 || Beat==62)
        {
            double Best=-1;
            FVector Spot=N.Pos;
            for(double D:{800.,660.,500.,330.,245.})
            for(int A=0;A<16;++A)
            {
                FVector At=N.Pos+FRotator(0,180+A*22.5,0).Vector()*D;
                At.Z=S.Level.Floor(At);
                if(!VMNav::Walkable(S.Level,At,At,45) || !S.Clear(At+FVector(0,0,155),Aim)) continue;
                const double Score=D+FMath::Abs(At.X-N.Pos.X)*.25;
                if(Score>Best){Best=Score;Spot=At;}
            }
            Check(Best>0,TEXT("clear line to prop"));
            Place(Spot);
        }
        PC.SetControlRotation((Aim-P.Origin()).Rotation());
        if(Beat==19 && OnTime) Photo(Rod?TEXT("Rod"):TEXT("Sprint"));
        if(Beat==25 || Beat==54 || Beat==96)
        {
            if(Rod)
            {
                P.FireTimer=0;
                P.Shoot((Aim-P.Origin()).GetSafeNormal());
            }
            else Place(N.Pos);
        }
        if(Beat==45)
        {
            Check(R.ObjectiveStep==1 && R.BonusTime>0 && R.BonusTime<VMObjective::BonusLimit(R),TEXT("timer started"));
            if(OnTime) Photo(Rod?TEXT("Circuit"):TEXT("Race"));
        }
        if(Beat==64)
        {
            Check(R.ObjectiveStep==2 && !R.BonusCache(),TEXT("two secured"));
            if(!OnTime) VMObjective::Step(&S,R.BonusTime+.1f);
        }
        if(Beat==83 && !OnTime)
        {
            Check(R.ObjectiveStep==2 && R.ObjectiveMask==3 && R.BonusTime==0 &&
                R.ObjectiveBonus==FVMRun::MissedBonus,TEXT("timeout keeps both targets"));
            Photo(Rod?TEXT("LateRod"):TEXT("LateGate"));
        }
    }
    if(Beat==102)
    {
        Check(R.Stage==VM::Reward && R.BonusCache()==OnTime,TEXT("mission grants the intended hand"));
        Place(S.Level.Stations[0]-FVector(96,0,0));
        PC.SetControlRotation(FRotator::ZeroRotator);
    }
    if(Beat==108)
    {
        P.Interact();
        P.Act(97,4*R.Serial+3,FVector::ForwardVector);
        P.Act(97,4*(R.Serial-1),FVector::ForwardVector);
        if(!OnTime) P.Act(97,4*R.Serial,FVector::ForwardVector);
        Check(!P.Kit.Claimed && P.Screen==VM::Loot && !P.Panel,TEXT("invalid claims refused"));
    }
    if(Beat==120 && Rod) Photo(OnTime?TEXT("Standard"):TEXT("Normal"));
    if(Beat>=121 && Beat<=163)
    {
        P.Auto=false;
        auto Press=[&](FKey Key,int At)
        {
            if(Beat==At || Beat==At+2)
                PC.InputKey(FInputKeyEventArgs::CreateSimulated(Key,Beat==At?IE_Pressed:IE_Released,Beat==At?1.f:0.f));
        };
        Press(Rod?EKeys::Tab:EKeys::Gamepad_RightShoulder,122);
        if(Beat==130)
        {
            Check(P.Panel==int(OnTime) && !P.Kit.Claimed,TEXT("input toggles only earned hand"));
            if(OnTime)
            {
                auto Cards=VMReward::BonusHand(P.ViewRun(),P.Kit);
                P.Selected=VMReward::BonusSlot(R,Cards);
            }
        }
        if(Beat==142 && OnTime) Photo(Rod?TEXT("Extra"):TEXT("Gamepad"));
        Press(EKeys::Gamepad_LeftShoulder,143);
        if(Beat==147) Check(!P.Panel,TEXT("return to primary"));
        Press(EKeys::Tab,148);
        if(Beat==153)
        {
            Check(P.Panel==int(OnTime),TEXT("revisit same page"));
            const auto View=P.ViewRun();
            Expected=P.Kit;
            const auto Cards=VMReward::Deal(View,P.Kit);
            int Seen=INDEX_NONE;
            for(const auto& C:Cards) if(C.Kind==VMReward::EKind::Surge) Seen=C.Id;
            const int Slot=FMath::Clamp(P.Selected,0,2);
            Check(VMReward::Apply(OnTime?VMReward::BonusHand(View,P.Kit)[Slot]:Cards[Slot],Expected),TEXT("valid option"));
            VMBuild::Earn(View,Expected,Seen);
            Expected.Ammo=Expected.MaxAmmo();
            Expected.Claimed=true;
        }
        Press(Rod?EKeys::Enter:EKeys::Gamepad_FaceButton_Bottom,155);
    }
    if(Beat==169)
    {
        Check(R.Stage==VM::Gate && P.Screen==VM::None && P.Kit.Claimed,TEXT("claimed and closed"));
        Check(FVMKit::StaticStruct()->CompareScriptStruct(&P.Kit,&Expected,0),TEXT("applied previewed reward"));
        UE_LOG(LogTemp,Display,TEXT("VM BONUS ROUTE dest=%d earned=%d claimed=%d"),R.Destination(),int(OnTime),int(P.Kit.Claimed));
    }
}
#endif
