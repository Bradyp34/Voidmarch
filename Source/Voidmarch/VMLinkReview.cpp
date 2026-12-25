#include "VMGame.h"
#if !UE_BUILD_SHIPPING
#include "VMBuild.h"
#include "VMLinkFX.h"
#include "VMReward.h"
#include "VMReaction.h"
#include "VMObjective.h"
#include "GameFramework/PlayerController.h"
#include "UnrealClient.h"

// Real abilities and weapon traces against a stationary group. No game-time
// cheats on the link itself. The separate tour check covers all six launches.
void VMLinkReview(AVMState& S,AVMPilot& P,APlayerController& PC,int Frame,bool Capture)
{
    static int Errors=0,Seen=0,PriorDamage=0,PriorBursts=0;
    const int Scene=(Frame-1)/150,Beat=(Frame-1)%150;
    auto& R=S.Run;
    auto& K=P.Kit;
    auto Check=[&](bool Ok,const TCHAR* Why)
    {
        if(Ok) return;
        ++Errors;
        UE_LOG(LogTemp,Error,TEXT("VM FAIL link scene=%d beat=%d %s"),Scene,Beat,Why);
    };
    auto Photo=[&](FString Name)
    {
        if(!Capture) return;
        const FString Dir=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Review"));
        IFileManager::Get().MakeDirectory(*Dir,true);
        FScreenshotRequest::RequestScreenshot(Dir/(TEXT("85-")+Name+TEXT(".png")),false,false);
    };
    if(Scene==8)
    {
        if(Beat==0)
        {
            P.Menu(VM::None);
            K=FVMKit();
            R.World=0;
            R.VisitVersion=FVMRun::CurrentVisit;
            R.ChoiceBits=0;
            int Pick=INDEX_NONE;
            for(R.Seed=483404;R.Seed<484404 && Pick==INDEX_NONE;)
            {
                R.Itinerary=VMTravel::Roll(R.Seed);
                R.Leg=1;R.Route=1;
                const auto Cards=VMReward::Deal(R,K);
                for(int I=0;I<3;++I)
                {
                    const auto& C=Cards[I];
                    if(C.Kind==VMReward::EKind::Gun && VM::Guns[C.Id].Element==VM::Kinetic) Pick=I;
                }
                if(Pick==INDEX_NONE) ++R.Seed;
            }
            Check(Pick!=INDEX_NONE,TEXT("generated gear pairing"));
            S.SetRoom(1,1,false);
            S.Pending=S.OpeningBudget=R.Remaining=0;
            S.Grant();
            P.SetActorLocation(S.Level.Stations[0]+FVector(-98,0,94),false,nullptr,ETeleportType::TeleportPhysics);
            PC.SetControlRotation(FRotator::ZeroRotator);
        }
        if(Beat==9)
        {
            // Room changes close any open panels on the first pilot tick.
            P.Interact();
            const auto Cards=VMReward::Deal(P.ViewRun(),K);
            for(int I=0;I<3;++I)
                if(Cards[I].Kind==VMReward::EKind::Gun) P.Selected=I;
        }
        if(Beat==22)
        {
            Check(P.Screen==VM::Loot && !VMLink::Mask(K),TEXT("cache comparison"));
            Photo(TEXT("Cache"));
        }
        if(Beat==28) P.Choose(P.Selected);
        if(Beat==37) Check(K.Claimed && VMLink::Mask(K)==14,TEXT("reward enables all sources"));
        if(Beat==41){P.Menu(VM::Backpack);P.Panel=VMBuild::Tabs(K);P.Selected=0;}
        if(Beat==65) Photo(TEXT("Bag"));
        if(Beat==74)
        {
            Check(Seen==63,TEXT("all six elements"));
            UE_LOG(LogTemp,Display,TEXT("VM LINK REVIEW elements=%d sources=3 errors=%d"),Seen,Errors);
            S.Test=false;
            FPlatformMisc::RequestExitWithStatus(false,Errors?3:0);
        }
        return;
    }
    const int E=Scene<6?Scene:0;
    if(Beat==0)
    {
        P.Menu(VM::None);
        K=FVMKit();
        VMLink::Equip(K,E);
        R.World=0;R.Seed=483404;R.VisitVersion=FVMRun::CurrentVisit;
        R.Itinerary=VMTravel::Roll(R.Seed);
        R.ChoiceBits=(2<<2)|(2<<8);
        S.SetRoom(5,1,false);
        S.Pending=S.OpeningBudget=S.SpawnIndex=0;
        R.WaveBand=3;
        R.Remaining=3;
        P.Skill=P.Grenade=P.Buff=P.Guard=P.MessageTime=0;
        K.HP=K.MaxHP()-30;
        PriorBursts=P.LinkBursts;
        S.Foes.SetNum(3);
        float Range=1080;
        for(;Range>400;Range-=120)
        {
            const FVector Far=S.Level.Start+FVector(Range,0,0);
            if(S.Clear(P.Origin(),Far+FVector(0,0,S.Level.Floor(Far)-Far.Z+105))) break;
        }
        for(int I=0;I<3;++I)
        {
            auto& F=S.Foes[I];
            F.Type=2;
            F.Pos=S.Level.Start+FVector(Scene==6 && !I?163.f:Range,I==1?250:I==2?-230:0,0);
            F.Pos.Z=S.Level.Floor(F.Pos);
            F.HP=F.MaxHP=8500;
            F.Wait=F.Freeze=12;
            F.Arrival=1;
            F.Yaw=180;
        }
    }
    if(S.Foes.Num()!=3){if(Beat==75) Check(false,TEXT("targets"));return;}
    const FVector D=(S.Foes[0].Pos+FVector(0,0,104)-P.Origin()).GetSafeNormal();
    PC.SetControlRotation(D.Rotation());
    const bool Ads=Beat>=62 && (E==VM::Shock || E==VM::Void);
    P.WantsScope=Ads;
    P.Stance(false,Ads);
    if(Beat==14 && Scene==0) Photo(TEXT("Ready"));
    if(Beat==18)
    {
        Check(!VMLink::Charged(P),TEXT("clean start"));
        if(Scene==6) P.UseSkill(2,D);
        else if(Scene==7) P.UseSkill(4,D);
        else P.UseSkill(3,FVector(0,1,.05).GetSafeNormal());
        Check(VMLink::Charged(P) && P.LinkCharge.Slot==(Scene<6?1:Scene==6?2:3),TEXT("source primed"));
    }
    if(Beat==68)
    {
        P.Shoot(FVector::UpVector);
        Check(VMLink::Charged(P) && P.LinkBursts==PriorBursts && K.Shots==1,TEXT("miss keeps charge"));
    }
    if(Beat==91 && Scene==1) Photo(TEXT("Sights"));
    if(Beat==96)
    {
        PriorDamage=K.Output.Effects;
        P.Shoot(D);
        Check(K.Shots==2 && P.LinkBursts==PriorBursts+1 && !VMLink::Charged(P) && VMLink::Rest(P)>4.8f &&
            K.Output.Effects>PriorDamage && K.Output.Valid(K.DamageDone),TEXT("direct impact"));
        Seen|=1<<E;
    }
    if(Capture && Scene<6)
    {
        // Drive the actual arena tick, including guns with no trait effect active.
        if(Beat==105)
        {
            Check(VMLinkFX::VisibleAge(S,E)>.09f,TEXT("impact visible and animating"));
            Photo(FString::Printf(TEXT("Hit-%d"),E));
        }
        if(Beat==143) Check(VMLinkFX::VisibleAge(S,E)<0,TEXT("impact expired"));
    }
    if(Beat==130)
    {
        P.Shoot(D);
        Check(K.Shots==3 && P.LinkBursts==PriorBursts+1 && VMLink::Rest(P)>0,TEXT("no second release"));
    }
}
#endif
