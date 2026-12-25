#include "VMGame.h"
#include "VMArchive.h"
#include "VMCheckpoint.h"
#include "VMBuild.h"
#include "VMNav.h"
#include "VMRejoin.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/GameUserSettings.h"

namespace
{
// A trusted LAN player brings progression from their own save. Only this list
// crosses the account boundary. Never copy a joining player's route, checkpoint,
// pending payout, inventory, history or party into another player's save.
void CopyAccess(FVMRun& To,const FVMRun& From)
{
    To.XP=From.XP;
    To.Points=From.Points;
    To.GunMask=From.GunMask;
    To.BladeMask=From.BladeMask;
    To.PowerMask=From.PowerMask;
    To.Unlocked=From.Unlocked;
    To.PerkMask=From.PerkMask;
    To.CoatMask=From.CoatMask;
    To.Mastery=From.Mastery;
    To.TraitMastery=From.TraitMastery;
    To.Tactics=From.Tactics;
    To.Passives=From.Passives;
    To.Secrets=From.Secrets;
    To.SeenPowers=From.SeenPowers;
    To.SeenEchoes=From.SeenEchoes;
    To.SeenConversions=From.SeenConversions;
    To.SeenSurges=From.SeenSurges;
    To.SeenRelics=From.SeenRelics;
    To.SeenUpgrades=From.SeenUpgrades;
    To.SeenAugments=From.SeenAugments;
    To.ClearMask=From.ClearMask;
    To.Visited=From.Visited;
    To.Conquered=From.Conquered;
    To.LegacySecrets=From.LegacySecrets;
    To.PersonalChallenges=To.ChallengeRoster=true;
}
bool ValidAccess(const FVMRun& A,int32 Coat)
{
    return A.XP>=0 && A.XP<1000000000 && A.Points>=0 && A.Points<1000000000 &&
        !(A.Visited&~VMTravel::Mask) && !(A.Conquered&~A.Visited) &&
        !(A.ClearMask&~63) && !(A.Unlocked&~16383) && (A.Unlocked&3)==3 &&
        !(A.GunMask>>24) && (A.GunMask&9)==9 && !(A.PowerMask>>12) && (A.PowerMask&129)==129 &&
        !(A.BladeMask>>5) && (A.BladeMask&3)==3 && !(A.PerkMask&~15) &&
        !(A.CoatMask&~15) && (A.CoatMask&1) && A.OwnsFinish(Coat) &&
        !(A.Mastery&~16383) && !(A.Tactics&~A.Mastery) && !(A.Passives&~16383) &&
        VMArchive::Valid(A);
}
bool RetainsProgress(const FVMRun& Next,const FVMRun& Old)
{
    return Next.XP>=Old.XP &&
        !(Old.GunMask&~Next.GunMask) &&
        !(Old.BladeMask&~Next.BladeMask) &&
        !(Old.PowerMask&~Next.PowerMask) &&
        !(Old.Unlocked&~Next.Unlocked) &&
        !(Old.PerkMask&~Next.PerkMask) &&
        !(Old.CoatMask&~Next.CoatMask) &&
        !(Old.Mastery&~Next.Mastery) &&
        !(Old.TraitMastery&~Next.TraitMastery) &&
        !(Old.Tactics&~Next.Tactics) &&
        !(Old.Passives&~Next.Passives) &&
        !(Old.Secrets&~Next.Secrets) &&
        !(Old.SeenPowers&~Next.SeenPowers) &&
        !(Old.SeenEchoes&~Next.SeenEchoes) &&
        !(Old.SeenConversions&~Next.SeenConversions) &&
        !(Old.SeenSurges&~Next.SeenSurges) &&
        !(Old.SeenRelics&~Next.SeenRelics) &&
        !(Old.SeenUpgrades&~Next.SeenUpgrades) &&
        !(Old.SeenAugments&~Next.SeenAugments) &&
        !(Old.Visited&~Next.Visited) && !(Old.Conquered&~Next.Conquered) &&
        !(Old.ClearMask&~Next.ClearMask);
}
}

FVMRun& AVMPilot::Progress()
{
    return HasAuthority() && IsLocallyControlled() && State?State->Run:Personal;
}
const FVMRun& AVMPilot::Progress() const
{
    return HasAuthority() && IsLocallyControlled() && State?State->Run:Personal;
}
FVMRun AVMPilot::ViewRun() const
{
    FVMRun View=State->Run;
    if(&Progress()!=&State->Run) CopyAccess(View,Personal);
    return View;
}
int32 AVMPilot::SelectedCoat() const
{
    if(HasAuthority() && IsLocallyControlled() && State && State->Profile)
        return State->Profile->FinishFor(Participant);
    return Personal.OwnsFinish(PersonalCoat)?PersonalCoat:0;
}

void AVMPilot::JoinWithArchive()
{
    FString NoticeText;
    bool Persist=!VM::NetCheck();
#if !UE_BUILD_SHIPPING
    Persist|=FParse::Param(FCommandLine::Get(),TEXT("VMFinishCheck"));
#endif
    if(Persist)
    {
        LocalArchive=VMCheckpoint::Load(NoticeText);
        if(!LocalArchive) LocalArchive=NewObject<UVMProfile>(this);
        VMArchive::Restore(LocalArchive->Account);
        CopyAccess(Personal,LocalArchive->Account);
        PersonalCoat=LocalArchive->FinishFor(TEXT("Captain"));
    }
    if(!NoticeText.IsEmpty()) Tell(NoticeText,6);
    Identify(Participant,Personal,PersonalCoat);
}

void AVMPilot::Identify_Implementation(const FString& Id,const FVMRun& Access,int32 Coat)
{
    if(!Participant.IsEmpty() || Id.Len()!=32 || IsLocallyControlled() || !ValidAccess(Access,Coat)) return;
    FGuid Parsed;
    if(!FGuid::ParseExact(Id,EGuidFormats::Digits,Parsed) || !Parsed.IsValid()) return;
    Participant=Parsed.ToString(EGuidFormats::Digits);
    CopyAccess(Personal,Access);
    PersonalCoat=Kit.Coat=Coat;
    ForceNetUpdate();
}

void AVMPilot::SyncArchive()
{
    if(HasAuthority() && !IsLocallyControlled() && !Participant.IsEmpty())
        ReceiveArchive(Personal,PersonalCoat);
}

void AVMPilot::ReceiveArchive_Implementation(const FVMRun& Access,int32 Coat)
{
    if(HasAuthority() || !IsLocallyControlled() || !ValidAccess(Access,Coat) ||
        !RetainsProgress(Access,Personal)) return;
    CopyAccess(Personal,Access);
    PersonalCoat=Coat;
    if(!LocalArchive) return;
    auto& Account=LocalArchive->Account;
    if(!RetainsProgress(Access,Account)) return;
    // Avoid disk I/O for a replicated checkpoint with no personal changes.
    if(Access.Points==Account.Points && RetainsProgress(Account,Access) &&
        LocalArchive->FinishFor(TEXT("Captain"))==Coat) return;
    CopyAccess(Account,Access);
    for(int32 World=0;World<6;++World)
        if(Account.ClearMask&(1<<World)) Account.Furthest=FMath::Max(Account.Furthest,FMath::Min(5,World+1));
    LocalArchive->Finishes.Add(TEXT("Captain"),Coat);
    FString Reason;
    if(!VMCheckpoint::Save(LocalArchive,Reason))
    {
        Tell(Reason,6);
        UE_LOG(LogTemp,Warning,TEXT("VM guest Archive save failed %s"),*Reason);
    }
#if !UE_BUILD_SHIPPING
    else if(FParse::Param(FCommandLine::Get(),TEXT("VMExpeditionCheck")) ||
        FParse::Param(FCommandLine::Get(),TEXT("VMDisconnectCheck")))
    {
        if(Account.CanResume || LocalArchive->Crew.Num())
        { UE_LOG(LogTemp,Error,TEXT("VM guest received a shared checkpoint")); }
        else
        { UE_LOG(LogTemp,Display,TEXT("VM PERSONAL PASS guest archive without host checkpoint")); }
    }
#endif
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
        Profile->Kits.Last().ClearBarrier();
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
    if(C.World<0 || C.World>5 || C.Leg<1 || C.Leg>C.RoomCount()) return;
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
    Run.Itinerary=C.Itinerary;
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
        P->Kit.ClearBarrier();
        // A base selection made after banking wins over the checkpoint.
        P->Kit.Coat=P->SelectedCoat();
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
    if(!HasAuthority() || Run.World<0 || Run.World>5 || !Run.FinalBoss()) return;
    const int32 Bit=1<<Run.World;
    const int32 PlaceBit=1<<Run.Destination();
    for(auto* Member:Team()) if(!Member->IsLocallyControlled())
    {
        auto& A=Member->Progress();
        const bool First=(A.Conquered&PlaceBit)==0;
        const bool NewDepth=!(A.ClearMask&Bit);
        A.ClearMask|=Bit;
        A.Conquered|=PlaceBit;
        A.Visited|=PlaceBit;
        if(First)
        {
            A.Points+=FVMRun::FirstClearPoints;
            Member->Tell(FString::Printf(TEXT("First clear of %s   +%d points"),Run.PlaceName(),FVMRun::FirstClearPoints),7);
        }
        if(First || NewDepth) Member->SyncArchive();
    }
    const bool First=!(Run.Conquered&PlaceBit);
    if(!First && (Run.ClearMask&Bit)) return;
    Run.ClearMask|=Bit;
    Run.Visited|=PlaceBit;
    Run.Conquered|=PlaceBit;
    Run.ClearedHere=First;
    if(First) Run.Points+=FVMRun::FirstClearPoints;
    const int32 Before=Run.Furthest;
    Run.Furthest=FMath::Max(Before,FMath::Min(5,Run.World+1));
    // Retain the award if the squad falls to reinforcements before the cache.
    if(Profile && Run.CanResume && Profile->Checkpoint.World==Run.World)
        Profile->Checkpoint.ClearedHere=First;
    Save(false);
    FString Award=First?FString::Printf(TEXT("First clear of %s   +%d points"),Run.PlaceName(),FVMRun::FirstClearPoints):
        FString::Printf(TEXT("%s secured"),Run.PlaceName());
    if(Run.Furthest>Before) Award+=FString::Printf(TEXT("    Stop %d unlocked"),Run.Furthest+1);
    for(auto* P:Team()) if(P->IsLocallyControlled()) P->Tell(Award,7);
    ForceNetUpdate();
}
int32 AVMPilot::PageTabs() const
{
    switch(Screen)
    {
    case VM::Archive:return 8;
    case VM::Backpack:return VMBuild::Tabs(Kit)+2; // Reactions, then Echoes
    case VM::Settings:
    case VM::Keys:return 2;
    case VM::Shop:return State && State->Run.ShortVisit()?4:3;
    case VM::Roster:return 2;
    default:return 1;
    }
}
void AVMPilot::Buy(int32 Book,int32 Slot)
{
    if(!HasAuthority() || !State || State->Run.Stage!=VM::Base || Participant.IsEmpty()) return;
    auto& R=Progress();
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
    Tell(Owned?TEXT("Equipment updated"):TEXT("Personal unlock acquired"),7);
}
