#include "VMGame.h"
#include "VMArchive.h"
#include "VMBuild.h"
#include "VMNav.h"
#include "VMRejoin.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/GameUserSettings.h"

void AVMPilot::Identify_Implementation(const FString& Id)
{
    if(!Participant.IsEmpty() || Id.Len()!=32 || IsLocallyControlled()) return;
    FGuid Parsed;
    if(FGuid::ParseExact(Id,EGuidFormats::Digits,Parsed) && Parsed.IsValid())
    {
        Participant=Parsed.ToString(EGuidFormats::Digits);
        if(State && State->Profile) Kit.Coat=State->Profile->FinishFor(Participant);
        ForceNetUpdate();
    }
}

bool AVMState::MatchCrew(TArray<int32>& Indices) const
{
    auto Review=VMRejoin::Review(*this);
    if(!Review.Problem.IsEmpty()){Indices.Reset();return false;}
    Indices=MoveTemp(Review.Slots);
    return true;
}
void AVMState::Snapshot()
{
    Profile->Crew.Reset(); Profile->Kits.Reset(); Profile->Timers.Reset();
    for(auto* P:Team())
    {
        Profile->Crew.Add(P->Participant);
        Profile->Kits.Add(P->Kit);
        Profile->Timers.Add(FVector(P->Skill,P->Grenade,P->Buff));
    }
    Run.CanResume=true;
    Run.SavedCount=Profile->Kits.Num();
    Run.SavedWorld=Run.World;
    Run.SavedLeg=Run.Leg;
    Profile->Field=Drops;
    Profile->Checkpoint=Run;
}
void AVMState::Resume(const TArray<int32>* ApprovedSlots)
{
    if(!HasAuthority() || Run.Stage!=VM::Base || !Profile) return;
    const auto Players=Team();
    auto Review=VMRejoin::Review(*this);
    auto& IDs=Review.Slots;
    if(!Review.Problem.IsEmpty() || (ApprovedSlots && (!Review.Smaller || IDs!=*ApprovedSlots)))
    {
        for(auto* P:Players)
        {
            if(ApprovedSlots && P->IsLocallyControlled()) P->Menu(VM::Launch);
            P->Tell(Review.Problem.IsEmpty()?FString(TEXT("Squad changed. Review it again.")):Review.Problem,6);
        }
        return;
    }
    const auto C=Profile->Checkpoint;
    if(C.World<0 || C.World>5 || C.Leg<1 || C.Leg>12) return;
    if(Review.Smaller)
    {
        if(!ApprovedSlots)
        {
            for(auto* P:Players) if(P->IsLocallyControlled())
            {
                P->Menu(VM::ReviewCrew);
                P->ReviewedSlots=IDs;
            }
            return;
        }
        if(!VMRejoin::Commit(*this,IDs)) return;
    }
    Run.World=C.World; Run.Seed=C.Seed; Run.Kills=C.Kills;
    Run.VisitVersion=C.VisitVersion;
    Run.Junction=C.Junction;
    Run.ChoiceBits=C.ChoiceBits;
    Run.Pushes=C.Pushes; Run.Stake=C.Stake;
    Run.PriorKills=C.PriorKills; Run.PriorSeconds=C.PriorSeconds;
    Run.ClearedHere=C.ClearedHere;
    Run.Elapsed=C.Elapsed; RunClock=Run.Elapsed;
    bool Cleared=C.Stage==VM::Gate;
    auto RestoreKit=[&](AVMPilot* P,int32 Id)
    {
        P->Kit=Id<0?Profile->Inventory:Profile->Kits[Id];
        // A base selection made after banking wins over the checkpoint.
        P->Kit.Coat=Profile->FinishFor(P->Participant);
    };
    for(int I=0;I<Players.Num();I++) RestoreKit(Players[I],IDs[I]);
    // Place resets transient room state. Restore each participant by identity afterwards.
    SetRoom(C.Leg,C.Route,false);
    if(Cleared)
    {
        Run.Stage=VM::Gate; Pending=Run.Remaining=0;
        Run.Countdown=0; Run.Charge=C.Charge;
        Run.ObjectiveStep=C.ObjectiveStep;
        Run.ObjectiveMask=C.ObjectiveMask;
    }
    if(Cleared || !Profile->Field.IsEmpty()) Drops=Profile->Field;
    // Earlier checkpoints used flat floors and different wall positions.
    // Preserve each item's ID and kit while returning it to open ground.
    for(auto& D:Drops)
    {
        DropId=FMath::Max(DropId,D.ID);
        const bool Outside=D.Pos.X<Level.Bounds.Min.X || D.Pos.X>Level.Bounds.Max.X ||
            D.Pos.Y<Level.Bounds.Min.Y || D.Pos.Y>Level.Bounds.Max.Y;
        if(Outside) D.Pos=Level.Stations[0]-FVector(240,0,0);
        D.Pos=VMNav::Project(D.Pos,Level,24);
        if(!Level.Bounds.IsInsideOrOn(FVector(D.Pos.X,D.Pos.Y,0)))
            D.Pos=Level.Stations[0]-FVector(240,0,0);
    }
    for(int I=0;I<Players.Num();I++)
    {
        auto* P=Players[I]; const int Id=IDs[I];
        RestoreKit(P,Id);
        if(Profile->Timers.IsValidIndex(Id))
        {
            FVector T=Profile->Timers[Id]; P->Skill=T.X; P->Grenade=T.Y; P->Buff=T.Z;
        }
        if(Cleared) P->SetActorLocation(Level.Stations[0]+FVector(-178,(I-1)*88,93));
    }
    if(!Review.Smaller) Save(true);
    ForceNetUpdate();
}
void AVMState::SecureWorld()
{
    if(!HasAuthority() || Run.World<0 || Run.World>5 || Run.Leg!=11) return;
    const int32 Bit=1<<Run.World;
    if(Run.ClearMask&Bit) return;
    Run.ClearMask|=Bit;
    Run.ClearedHere=true;
    Run.Points+=FVMRun::FirstClearPoints;
    const int32 Before=Run.Furthest;
    Run.Furthest=FMath::Max(Before,FMath::Min(5,Run.World+1));
    // Save the award even if reinforcements wipe the team or the game closes
    // before the cache. Leave the playable checkpoint at its safe boundary.
    if(Profile && Run.CanResume && Profile->Checkpoint.World==Run.World)
        Profile->Checkpoint.ClearedHere=true;
    Save(false);
    FString Award=FString::Printf(TEXT("First clear   /   +%d points"),FVMRun::FirstClearPoints);
    if(Run.Furthest>Before) Award+=FString::Printf(TEXT("   /   %s unlocked"),VM::Worlds[Run.Furthest]);
    for(auto* P:Team()) P->Tell(Award,7);
    ForceNetUpdate();
}
int32 AVMPilot::PageTabs() const
{
    switch(Screen)
    {
    case VM::Archive:return 8;
    case VM::Backpack:return VMBuild::Tabs(Kit)+1;
    case VM::Settings:
    case VM::Keys:return 2;
    case VM::Shop:return 3;
    case VM::Roster:return 2;
    default:return 1;
    }
}
void AVMPilot::Buy(int32 Book,int32 Slot)
{
    if(!IsLocallyControlled()){Tell(TEXT("The host manages squad unlocks"),6);return;}
    auto& R=State->Run;
    if(Book<0 || Book>=5 || Slot<0 || Slot>=VM::ArchiveRows[Book]) return;
    bool Owned=R.HasUnlock(Book,Slot);
    if(Owned && Book<3){Tell(TEXT("Already available"),6);return;}
    if(!Owned)
    {
        if(Book==0 && VMArchive::ChallengeOnly(Slot))
        {
            Tell(VMArchive::Requirement(R,Book,Slot),6);
            return;
        }
        const auto Gate=VMArchive::Requirement(R,Book,Slot);
        if(!Gate.IsEmpty()){Tell(Gate,6);return;}
        int Cost=VM::Price(Book,Slot);
        if(R.Points<Cost){Tell(TEXT("Earn points with XP and boss kills"),6);return;}
        R.Points-=Cost;
        if(Book==0) R.Unlocked|=1<<(2+Slot);
        if(Book==1) R.GunMask|=1<<VM::GunId(Slot);
        if(Book==2)
        {
            if(Slot<3) R.BladeMask|=1<<(Slot+2);
            else R.PowerMask|=1<<VM::PowerIndex(Slot);
        }
        if(Book==3) R.PerkMask|=1<<Slot;
        if(Book==4) R.CoatMask|=1<<(1+Slot);
    }
    if(Book==3) Kit.Perk=Kit.Perk==Slot?-1:Slot;
    if(Book==4 && !EquipFinish(Kit.Coat==Slot+1?0:Slot+1)) return;
    State->Save(false);
    Tell(Owned?TEXT("Equipment updated"):TEXT("Squad unlock acquired"),7);
}
