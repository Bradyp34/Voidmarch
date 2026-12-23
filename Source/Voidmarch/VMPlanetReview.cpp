#include "VMGame.h"
#if !UE_BUILD_SHIPPING
#include "VMArena.h"
#include "VMNav.h"
#include "VMObjective.h"
#include "VMVisit.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "UnrealClient.h"

// -VMVerify -VMPictures -VMPlanetPictures. Only the disposable verifier
// stages the poses. Room construction, props, cues and HUD use the live path.
bool VMPlanetReview(AVMState* S,AVMPilot* P,APlayerController* PC,int32 Step)
{
    if(!S->Test || S->GetNetMode()!=NM_Standalone || Step<1) return false;
    constexpr int32 Frames=40;
    const int32 Shot=(Step-1)/Frames,Frame=(Step-1)%Frames;
    if(Shot>=12) return true;
    const int32 World=Shot/2;
    const bool Boss=Shot%2!=0;
    const FString Dir=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Review"));
    static const TCHAR* Names[]={TEXT("Earth"),TEXT("Luna"),TEXT("Mars"),TEXT("Europa"),TEXT("Belt"),TEXT("Ruins")};
    auto& R=S->Run;
    const bool Variant=FParse::Param(FCommandLine::Get(),TEXT("VMVisitPictures"));
    if(Frame==0)
    {
        if(Step==1 && !IFileManager::Get().MakeDirectory(*Dir,true)) return false;
        R.World=World;
        R.Seed=280001+World;
        R.VisitVersion=Variant?1:0;
        R.Leg=Boss?3:2;
        if(Variant)
            while(!(Boss?VMVisit::AlternateBoss(R):VMVisit::Alternate(R))) ++R.Seed;
        S->SetRoom(Boss?3:2,Boss?3:1,false);
        S->Pending=0;
        R.Remaining=Boss?1:0;
        S->Drops.Reset();
        R.Countdown=0;
        R.WaveBand=3;
        P->FOV=95;
        P->WantsScope=P->WantsSprint=false;
        P->Harm=P->HitMark=P->MessageTime=0;
        P->Guard=0;
        const auto& Level=S->Level;
        auto Stand=[&](FVector Point)
        {
            Point.Z=Level.Floor(Point)+92.;
            P->GetCharacterMovement()->StopMovementImmediately();
            P->SetActorLocation(Point,false,nullptr,ETeleportType::TeleportPhysics);
        };
        FVector Aim;
        if(Boss)
        {
            if(Level.Spawns.IsEmpty()) return false;
            // Aim down a clear diameter of the pit. Lock the target before
            // retreating, so the foreground shows the hazard and its source.
            const FVector Mid=Level.Spawns[0];
            const double Azimuth=World==3?.51:.42*World-.84;
            const FVector Forward(FMath::Cos(Azimuth),FMath::Sin(Azimuth),0);
            const FVector Side(-Forward.Y,Forward.X,0);
            FRandomStream Roll;
            FVMFoe& F=S->Foes.Add_GetRef(VMNav::MakeFoe(R,0,0,true,Roll));
            F.Pos=VMNav::Project(Mid+Forward*315-Side*85,Level,74);
            F.Yaw=float((-Forward).Rotation().Yaw);
            F.HP=F.MaxHP*.52f;
            F.Freeze=10;
            F.Arrival=1;
            Stand(Mid-Forward*(World==3?265:75));
            VMArena::Step(S,.016f);
            if(R.ArenaTime<=0) return false;
            R.ArenaTime=World==4?1.03f:1.55f;
            Stand(Mid-Forward*475);
            Aim=Mid+Forward*70+FVector(0,0,48);
            Aim.Z=Level.Floor(Aim)+48;
        }
        else
        {
            if(World==2)
            {
                const auto Cells=VMObjective::Nodes(S);
                if(Cells.IsEmpty()) return false;
                Stand(Cells[0].Pos);
                VMObjective::Step(S,.016f);
                if(P->Cargo<0) return false;
                P->MessageTime=0;
            }
            const auto Nodes=VMObjective::Nodes(S);
            const auto* Target=Nodes.FindByPredicate([P](const VMObjective::FNode& N)
                {return N.Active && !N.Complete && VMObjective::Relevant(P,N);});
            if(!Target) return false;
            // Dish faces, hieroglyphs and race gates face the entry route.
            // Prefer a three-quarter view and step sideways if blocked.
            const FVector To=(Target->Pos-Level.Start).GetSafeNormal2D();
            const double Distance=World==4?510.:World==3?290.:360.;
            bool Found=false;
            for(double Scale:{1.,.82,1.22,.68})
            {
                for(double Angle:{15.,-15.,0.,35.,-35.,58.,-58.,90.,-90.,140.,-140.,180.})
                {
                    FVector D=To.RotateAngleAxis(Angle,FVector::UpVector);
                    FVector Foot=Target->Pos-D*(Distance*Scale);
                    if(!Level.Bounds.IsInsideXY(Foot) || !VMNav::Walkable(Level,Foot,Target->Pos,43)) continue;
                    Foot.Z=Level.Floor(Foot);
                    if(!S->Clear(Foot+FVector(0,0,150),Target->Pos+FVector(0,0,65))) continue;
                    Stand(Foot);
                    constexpr double Height[]={83.,120.,92.,80.,180.,95.};
                    Aim=Target->Pos+FVector(-D.Y,D.X,0)*52+FVector(0,0,Height[World]);
                    Found=true;
                    break;
                }
                if(Found) break;
            }
            if(!Found) return false;
        }
        PC->SetControlRotation((Aim-P->Origin()).Rotation());
        P->View(.016f,0,0);
    }
    if(Frame==32)
    {
        if(R.Stage!=VM::Fight || R.World!=World || R.Boss()!=Boss ||
            (Boss && (!VMArena::WarningVisible(S) || VMArena::Hint(S,P).IsEmpty())) ||
            (!Boss && VMObjective::Nodes(S).IsEmpty())) return false;
        const FString Name=FString::Printf(TEXT("%d-%d-%s%s.png"),Variant?42:28,World,Names[World],Boss?TEXT("-Boss"):TEXT(""));
        FScreenshotRequest::RequestScreenshot(Dir/Name,false,false);
        UE_LOG(LogTemp,Display,TEXT("VM PLANET PICTURE %s"),*Name);
    }
    if(Step==Frames*12)
    {
        UE_LOG(LogTemp,Display,TEXT("VM PLANET PICTURES COMPLETE"));
        S->Test=false;
        FPlatformMisc::RequestExitWithStatus(false,0);
    }
    return true;
}
#endif // !UE_BUILD_SHIPPING
