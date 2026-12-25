#include "VMGame.h"
#if !UE_BUILD_SHIPPING
#include "VMRedlineFX.h"
#include "VMRedlineShop.h"
#include "VMTravel.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "UnrealClient.h"

// Exercise the fabricator with real inputs, then deliver the six combat
// events to a fixed enemy formation. All damage and effects use live code.
void VMRedlineReview(AVMState& S,AVMPilot& P,APlayerController& PC,int Frame,bool Capture)
{
    if(!S.Test || S.GetNetMode()!=NM_Standalone) return;
    static int Errors=0,Seen=0,Offer=0,Before=0,Damage=0;
    auto& R=S.Run;
    auto& K=P.Kit;
    auto Check=[&](bool Pass,const TCHAR* Why)
    {
        if(Pass) return;
        ++Errors;
        UE_LOG(LogTemp,Error,TEXT("VM FAIL redline frame=%d %s"),Frame,Why);
    };
    auto Photo=[&](const FString& Name)
    {
        if(!Capture) return;
        const FString Dir=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Review"));
        IFileManager::Get().MakeDirectory(*Dir,true);
        FScreenshotRequest::RequestScreenshot(Dir/(TEXT("87-")+Name+TEXT(".png")),false,false);
    };
    auto Key=[&](int When,FKey Button)
    {
        if(Frame==When || Frame==When+2)
            PC.InputKey(FInputKeyEventArgs::CreateSimulated(Button,Frame==When?IE_Pressed:IE_Released,Frame==When?1.f:0.f));
    };

    if(Frame<100)
    {
        if(Frame==8)
        {
            P.Menu(VM::None);
            K=FVMKit();
            K.Credit(2*VMRedline::Price);
            R.World=0;
            R.Seed=483404;
            R.VisitVersion=FVMRun::CurrentVisit;
            R.Itinerary=VMTravel::Roll(R.Seed);
            R.ChoiceBits=2<<2;
            S.SetRoom(4,4,false);
            R.Stage=VM::Gate;
            R.Remaining=S.Pending=0;
            K.Claimed=true;
            Offer=VMRedlineShop::Offer(R,K,0);
            Check(VMRedlineShop::Test(),TEXT("shop tests"));
            Check(VMRedlineFX::Test(S,P),TEXT("effect tests"));
        }
        if(Frame==16)
        {
            P.GetCharacterMovement()->StopMovementImmediately();
            P.SetActorLocation(S.Level.Stations[0]+FVector(-158,0,92));
            PC.SetControlRotation(FRotator::ZeroRotator);
            P.View(.016f,0,0);
        }
        if(Frame>=16 && Frame<70) P.Auto=false;
        Key(21,EKeys::E);
        Key(28,EKeys::Tab);
        Key(34,EKeys::Gamepad_RightShoulder);
        Key(40,EKeys::Gamepad_RightShoulder);
        if(Frame==50)
        {
            Check(P.Screen==VM::Shop && P.Panel==VMRedlineShop::Panel && P.PageTabs()==4 && P.Count()==2 &&
                !K.Redline && P.Selected==0,TEXT("fourth tab with two offers"));
            Photo(TEXT("Fabricator"));
        }
        Key(55,EKeys::Gamepad_FaceButton_Bottom);
        if(Frame==70)
        {
            Check(P.Screen==VM::Shop && P.Count()==3 && K.Redline==Offer && K.Overclocked() &&
                K.Money==VMRedline::Price && K.ShieldLimit()==VMRedline::Capacity,TEXT("installed module and cost"));
            P.MessageTime=0;
            P.Selected=VMRedlineShop::Toggle;
        }
        if(Frame==76) Photo(TEXT("Installed"));
        if(Frame==79)
        {
            P.Choose(VMRedlineShop::Toggle);
            Check(!K.Overclocked() && K.Redline==Offer && K.Money==VMRedline::Price,TEXT("free disable"));
        }
        if(Frame==88)
        {
            P.Choose(VMRedlineShop::Toggle);
            Check(K.Overclocked() && K.Money==VMRedline::Price,TEXT("free reactivation"));
            P.Menu(VM::None);
        }
        return;
    }

    const int Id=(Frame-100)/95+1,Beat=(Frame-100)%95;
    if(Id>VMRedline::Count)
    {
        Check(Seen==63,TEXT("all modules released"));
        UE_LOG(LogTemp,Display,TEXT("VM REDLINE REVIEW modules=%d errors=%d"),Seen,Errors);
        S.Test=false;
        FPlatformMisc::RequestExitWithStatus(false,Errors?3:0);
        return;
    }
    if(Beat==0)
    {
        P.Menu(VM::None);
        K=FVMKit();
        K.Gun=Id==VMRedline::Splitstream?1:Id==VMRedline::LastEmber?5:0;
        K.Redline=Id;
        K.RedlineStop=1;
        K.RedlineRevision=1;
        K.RedlineActive=true;
        R.ChoiceBits=(2<<2)|(2<<8);
        S.SetRoom(5,1,false);
        // Room entry refills the magazine. Prepare the last-round shot afterwards.
        if(Id==VMRedline::LastEmber) K.Ammo=1;
        S.Pending=S.OpeningBudget=S.SpawnIndex=0;
        R.WaveBand=3;
        R.Remaining=3;
        P.Skill=P.Grenade=P.Buff=P.Guard=P.MessageTime=0;
        Before=P.RedlineBursts;
        Damage=P.RedlineDamage;
        double Range=Id==VMRedline::Faultbreaker?236.:1010.;
        for(;Range>440.;Range-=105.)
        {
            FVector Aim=S.Level.Start+FVector(Range,0,0);
            Aim.Z=S.Level.Floor(Aim)+100.;
            if(S.Clear(P.Origin(),Aim)) break;
        }
        for(int I=0;I<3;++I)
        {
            auto& F=S.Foes.AddDefaulted_GetRef();
            F.Type=2;
            const double Side=I==1?218.:I==2?-218.:0.;
            const bool Pierce=Id==VMRedline::Deadeye && I==1;
            F.Pos=S.Level.Start+FVector(Range+(Pierce?246.:I*61.),Pierce?26.:Side,0);
            F.Pos.Z=S.Level.Floor(F.Pos);
            F.HP=F.MaxHP=8500;
            F.Wait=F.RootTime=10;
            F.Arrival=1;
            F.Yaw=180;
        }
    }
    if(S.Foes.Num()!=3){if(Beat==54) Check(false,TEXT("targets"));return;}
    const double AimHeight=Id==VMRedline::Faultbreaker?45.:100.;
    const FVector AimAt=S.Foes[0].Pos+FVector(0,0,AimHeight);
    if(Beat<54) PC.SetControlRotation((AimAt-P.Origin()).Rotation());
    const bool ADS=Id==VMRedline::Deadeye || Id==VMRedline::Rimeburst;
    P.WantsScope=ADS;
    P.Stance(false,ADS);
    auto Fire=[&](){
        const FVector Target=Id==VMRedline::Deadeye && S.Puppets.IsValidIndex(0)?
            S.Puppets[0].Model.WeakSpot():AimAt;
        P.Shoot((Target-P.Origin()).GetSafeNormal());
    };
    if(Beat==12)
    {
        if(Id==VMRedline::Rimeburst) P.UseSkill(3,FVector(0,1,.05).GetSafeNormal());
        if(Id==VMRedline::SkyVolley) P.UseSkill(4,FVector(0,1,0));
    }
    if(Beat==27 && Id==VMRedline::Splitstream)
    {
        Check(P.TryDash(1,0),TEXT("ground dash"));
        P.CancelDash(); // Keep the camera in the same place for comparison.
    }
    if((Beat==27 || Beat==40) && Id==VMRedline::Deadeye) Fire();
    if(Beat==54)
    {
        Check(P.RedlineBursts==Before,TEXT("no early release"));
        if(Id==VMRedline::Faultbreaker) P.UseSkill(2,(AimAt-P.Origin()).GetSafeNormal());
        else Fire();
        if(Id==VMRedline::Splitstream) Check(P.RedlineState.Count==3,TEXT("nine pellets use one charge"));
        const bool Fired=P.RedlineBursts==Before+1 && P.RedlineDamage>Damage;
        Check(Fired,TEXT("impact and damage"));
        if(Fired) Seen|=1<<(Id-1);
    }
    if(Beat==63 && Capture)
    {
        const float Age=VMRedlineFX::VisibleAge(S,Id);
        Check(Age>.09f && Age<.21f,TEXT("animated impact"));
        Photo(FString::Printf(TEXT("Hit-%d"),Id));
    }
    if(Beat==93 && Capture) Check(VMRedlineFX::VisibleAge(S,Id)<0,TEXT("impact expired"));
    if(Capture && Id==VMRedline::Rimeburst && Beat==93){P.Menu(VM::Pause);Photo(TEXT("Pause"));}
    if(Capture && Id==VMRedline::SkyVolley && Beat==93){P.Menu(VM::Squad);Photo(TEXT("Squad"));}
}
#endif
