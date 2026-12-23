#include "VMGame.h"
#include "VMNav.h"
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

// The host owns the LAN save. Each guest supplies a persistent, local profile ID.
// Returning with a subset is permitted. The next snapshot prunes absent members.
bool AVMState::MatchCrew(TArray<int32>& Indices) const
{
    Indices.Reset();
    if(!Profile || !Run.CanResume) return false;
    const auto Players=Team();
    if(Profile->Crew.IsEmpty()) // original solo save
    {
        if(Players.Num()!=1 || !Players[0]->IsLocallyControlled()) return false;
        Indices.Add(-1);
        return true;
    }
    for(auto* P:Players)
    {
        int32 I=Profile->Crew.IndexOfByKey(P->Participant);
        if(I<0 || !Profile->Kits.IsValidIndex(I) || Indices.Contains(I)) return false;
        Indices.Add(I);
    }
    return !Indices.IsEmpty();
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
void AVMState::Resume()
{
    TArray<int32> IDs;
    if(!MatchCrew(IDs))
    {
        for(auto* P:Team()) P->Tell(TEXT("Resume requires the original squad or a subset"),6);
        return;
    }
    const auto& C=Profile->Checkpoint;
    if(C.World<0 || C.World>5 || C.Leg<1 || C.Leg>12) return;
    Run.World=C.World; Run.Seed=C.Seed; Run.Kills=C.Kills;
    Run.ChoiceBits=C.ChoiceBits;
    Run.Elapsed=C.Elapsed; RunClock=Run.Elapsed;
    bool Cleared=C.Stage==VM::Gate;
    auto Players=Team();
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
    Save(true);
    ForceNetUpdate();
}
void AVMState::BankSector()
{
    if(Run.World>=5) return;
    Snapshot();
    auto& Next=Profile->Checkpoint;
    Next.World=Run.World+1; Next.Leg=1; Next.Route=1; Next.Stage=VM::Fight;
    Next.Kills=0; Next.Elapsed=0;
    Next.ChoiceBits=0;
    Profile->Field.Reset();
    for(auto& K:Profile->Kits)
    {
        K.Ammo=K.MaxAmmo(); K.Heal(K.MaxHP()); K.Claimed=false;
        K.Frags=K.Shots=K.WeakHits=K.DamageDone=K.DamageTaken=K.Rescues=0;
        K.Earned=K.FieldSpent=K.ShopSpent=K.Downs=0;
    }
    Profile->Timers.Reset();
    Run.SavedWorld=Next.World; Run.SavedLeg=1;
}
int32 AVMPilot::PageTabs() const
{
    switch(Screen)
    {
    case VM::Bench:return 3;
    case VM::Archive:return 5;
    case VM::Roster:return 2;
    default:return 1;
    }
}
void AVMPilot::Buy(int32 Book,int32 Slot)
{
    if(!IsLocallyControlled()){Tell(TEXT("The host manages squad unlocks"),6);return;}
    auto& R=State->Run;
    constexpr int CountByBook[]={9,18,6,4,3};
    if(Book<0 || Book>=5 || Slot<0 || Slot>=CountByBook[Book]) return;
    bool Owned=R.HasUnlock(Book,Slot);
    if(Owned && Book<3){Tell(TEXT("Already available"),6);return;}
    if(!Owned)
    {
        int Cost=VM::Price(Book,Slot);
        if(R.Points<Cost){Tell(TEXT("Earn points with XP and boss kills"),6);return;}
        R.Points-=Cost;
        if(Book==0) R.Unlocked|=1<<(5+Slot);
        if(Book==1) R.GunMask|=1<<(6+Slot);
        if(Book==2)
        {
            if(Slot<2) R.BladeMask|=1<<(3+Slot);
            else R.PowerMask|=1<<(1+Slot);
        }
        if(Book==3) R.PerkMask|=1<<Slot;
        if(Book==4) R.CoatMask|=1<<(1+Slot);
    }
    if(Book==3) Kit.Perk=Kit.Perk==Slot?-1:Slot;
    if(Book==4 && !EquipFinish(Kit.Coat==Slot+1?0:Slot+1)) return;
    State->Save(false);
    Tell(Owned?TEXT("Equipment updated"):TEXT("Squad unlock acquired"),7);
}
FString AVMPilot::Button(int I) const
{
    if(!Binds.IsValidIndex(I)) return TEXT("?");
    FKey Key=Binds[I];
    if(Key==EKeys::LeftMouseButton) return TEXT("LMB");
    if(Key==EKeys::RightMouseButton) return TEXT("RMB");
    if(Key==EKeys::LeftShift) return TEXT("Shift");
    if(Key==EKeys::SpaceBar) return TEXT("Space");
    return Key.GetDisplayName().ToString();
}
void AVMPilot::SaveKeys()
{
    for(int I=0;I<Binds.Num();I++)
        GConfig->SetString(TEXT("Voidmarch"),*FString::Printf(TEXT("Key%d"),I),*Binds[I].ToString(),GGameUserSettingsIni);
    GConfig->Flush(false,GGameUserSettingsIni);
}
bool AVMPilot::ReadBind(APlayerController* PC)
{
    if(Rebinding<0) return false;
    if(PC->WasInputKeyJustPressed(EKeys::Escape)){Rebinding=-1;return true;}
    TArray<FKey> Keys;
    EKeys::GetAllKeys(Keys);
    for(const auto& K:Keys)
    {
        if(!K.IsValid() || K==EKeys::AnyKey || K.IsAxis1D() || K.IsAxis2D() || K.IsAxis3D() || K.IsGamepadKey() || K.IsTouch() || !PC->WasInputKeyJustPressed(K)) continue;
        if(K==EKeys::P || K==EKeys::Enter || K==EKeys::I || K==EKeys::Escape)
        {Tell(TEXT("Reserved for menus"),6);return true;}
        int Existing=Binds.IndexOfByKey(K);
        if(Existing!=-1) Swap(Binds[Existing],Binds[Rebinding]);
        else Binds[Rebinding]=K;
        Rebinding=-1; SaveKeys(); State->Sound(7,.35f); break;
    }
    return true;
}
