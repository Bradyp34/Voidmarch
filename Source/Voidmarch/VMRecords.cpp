#include "VMGame.h"
#include "VMEvolution.h"
#include "VMTalents.h"

void UVMProfile::Migrate()
{
    for(const FString& Summary:History) Debriefs.AddDefaulted_GetRef().Summary=Summary;
    History.Reset();

    // Only the host account grants finishes. A checkpoint or preference can
    // request an owned finish, never grant one, even on the first load.
    Account.CoatMask|=1;
    auto Validate=[this](int32& Id){ if(!Account.OwnsFinish(Id)) Id=0; };
    for(auto& Pair:Finishes) Validate(Pair.Value);
    Validate(Inventory.Coat);
    if(Crew.IsEmpty() && Account.CanResume && !Finishes.Contains(TEXT("Captain")))
        Finishes.Add(TEXT("Captain"),Inventory.Coat);
    for(int32 I=0;I<Kits.Num();++I)
    {
        Validate(Kits[I].Coat);
        if(Crew.IsValidIndex(I) && !Crew[I].IsEmpty() && !Finishes.Contains(Crew[I]))
            Finishes.Add(Crew[I],Kits[I].Coat);
    }
}

int32 UVMProfile::FinishFor(const FString& Id) const
{
    const int32 Coat=Finishes.FindRef(Id);
    return Account.OwnsFinish(Coat)?Coat:0;
}

bool AVMPilot::EquipFinish(int32 Id)
{
    if(!HasAuthority() || !State || !State->Profile || State->Run.Stage!=VM::Base) return false;
    if(!Progress().OwnsFinish(Id)){Tell(TEXT("Unlock this finish in the Archive"),6);return false;}
    if(Participant.IsEmpty()){Tell(TEXT("Waiting for your squad profile"),6);return false;}
    for(auto* P:State->Team()) if(P!=this && P->Participant==Participant)
    {
        Tell(TEXT("Waiting for distinct crew profiles"),6);
        return false;
    }
    Kit.Coat=Id;
    if(IsLocallyControlled()) State->Profile->Finishes.Add(Participant,Id);
    else PersonalCoat=Id;
    ForceNetUpdate();
    return true;
}

FString FVMRun::Difficulty() const
{
    FString Result;
    for(int32 From=1;From<Leg && From<RoomCount();++From)
    {
        if(ShortVisit()?From!=1 && From!=4:From%4>1) continue; // Boss and recovery gates are mandatory.
        const int32 Code=(ChoiceBits>>(2*From))&3;
        if(!Result.IsEmpty()) Result+=TEXT("   /   ");
        Result+=Code?VM::Paths[Code-1]:TEXT("Unknown");
    }
    return Result.IsEmpty()?FString(TEXT("No gates chosen")):Result;
}

FVMOutfit FVMOutfit::Capture(const FVMKit& K)
{
    FVMOutfit Out;
    Out.Highlight=K.Output.Highlight(K.DamageDone);
    Out.Suit=FString::Printf(TEXT("%s   /   %s"),VM::Ops[K.Op].Name,VM::Coats[K.Coat]);
    if(K.Perk>=0 && K.Perk<int32(UE_ARRAY_COUNT(VM::Augments)))
    {
        FString Name;
        if(FString(VM::Augments[K.Perk]).Split(TEXT("   /   "),&Name,nullptr))
            Out.Suit+=TEXT("   /   ")+Name;
    }
    if(VMEvolution::Choice(K)) Out.Suit+=FString::Printf(TEXT("    %s   Rank %d"),VMEvolution::Info(2*K.Op+K.Path,K.Evolution,K.Rank).Name,K.Rank);
    else if(K.Path>=0) Out.Suit+=FString::Printf(TEXT("    %s   Rank %d"),VMTalents::Name(K.Op,K.Path),K.Rank);
    Out.Gear=FString::Printf(TEXT("%s%s +%d   /   %s   /   %s"),VM::Prefix[K.Mod],K.Arm().Name,K.Tier,
        VM::Blades[K.Blade],VM::Powers[K.Power]);
    return Out;
}

void AVMState::RecordDebrief(bool Win,bool Pushing)
{
    FVMDebrief Entry;
    Entry.Summary=FString::Printf(TEXT("%s    /    %s    /    %d kills    /    %02d:%02d"),
        Run.PlaceName(),Pushing?TEXT("Pushed on"):Win?TEXT("Extracted"):TEXT("Lost"),Run.Kills,Run.Elapsed/60,Run.Elapsed%60);
    Entry.Difficulty=Run.Difficulty();
    Entry.ExpeditionSeconds=Run.PriorSeconds+Run.Elapsed;
    Entry.Seed=Run.Seed;
    Entry.FirstClear=Run.ClearedHere;
    for(auto* P:Team())
    {
        Entry.CrewTaken+=P->Kit.DamageTaken;
        auto Outfit=FVMOutfit::Capture(P->Kit);
        // Only the summary enters shared history. The damage timeline stays private.
        if(!Win && P->Kit.HP<=0 && !P->LastStand.IsEmpty())
        {
            if(!Outfit.Highlight.IsEmpty()) Outfit.Highlight+=TEXT("    /    ");
            Outfit.Highlight+=TEXT("Downed by ")+P->LastStand[0].Source;
        }
        if(P->IsLocallyControlled()) Entry.Loadouts.Insert(MoveTemp(Outfit),0);
        else Entry.Loadouts.Add(MoveTemp(Outfit));
    }
    History.Insert(MoveTemp(Entry),0);
    if(History.Num()>7) History.SetNum(7);
}
