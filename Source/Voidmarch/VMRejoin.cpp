#include "VMRejoin.h"
#include "VMGame.h"

VMRejoin::FReview VMRejoin::Review(const AVMState& State)
{
    FReview Out;
    auto Block=[&](const TCHAR* Problem,const TCHAR* Advice)
    {
        Out.Problem=Problem;
        Out.Advice=Advice;
        return Out;
    };
    const auto* Save=State.Profile.Get();
    if(!Save || !State.Run.CanResume)
        return Block(TEXT("No checkpoint available."),TEXT("Start a new expedition."));
    const auto Players=State.Team();
    if(Players.IsEmpty() || State.PlayerArray.Num()>Players.Num())
        return Block(TEXT("A player is still connecting."),TEXT("Wait for everyone to arrive at the base."));
    if(Save->Crew.IsEmpty()) // Original solo save, before squad support.
    {
        if(Players.Num()!=1 || !Players[0]->IsLocallyControlled())
            return Block(TEXT("This checkpoint is solo."),TEXT("The host can resume after guests leave."));
        Out.Slots.Add(INDEX_NONE);
        return Out;
    }
    for(const auto* P:Players)
    {
        if(P->Participant.IsEmpty())
            return Block(TEXT("Waiting for a guest profile ID."),TEXT("Wait for the guest to finish joining."));
        const int32 Slot=Save->Crew.IndexOfByKey(P->Participant);
        if(Slot==INDEX_NONE)
            return Block(TEXT("Guest profile ID changed or not in this save."),
                TEXT("Rejoin with the saved profile or leave the lobby."));
        if(Out.Slots.Contains(Slot))
            return Block(TEXT("Two players share a profile ID."),TEXT("Each guest needs their own saved profile."));
        if(!Save->Kits.IsValidIndex(Slot))
            return Block(TEXT("A saved loadout is missing."),TEXT("The checkpoint cannot be restored."));
        Out.Slots.Add(Slot);
    }
    Out.Smaller=Out.Slots.Num()<Save->Crew.Num();
    return Out;
}

bool VMRejoin::Commit(AVMState& State,TArray<int32>& Slots)
{
    // Stage the exact approved profiles in live order. Keep the original
    // checkpoint, lobby and pawns intact until the save reaches disk.
    auto* Previous=State.Profile.Get();
    auto* Next=DuplicateObject<UVMProfile>(Previous,&State);
    Next->Crew.Reset();
    Next->Kits.Reset();
    Next->Timers.Reset();
    for(const int32 Slot:Slots)
    {
        Next->Crew.Add(Previous->Crew[Slot]);
        Next->Kits.Add(Previous->Kits[Slot]);
        if(!Previous->Timers.IsEmpty())
            Next->Timers.Add(Previous->Timers.IsValidIndex(Slot)?Previous->Timers[Slot]:FVector::ZeroVector);
    }
    const int32 OldCount=State.Run.SavedCount;
    Next->Checkpoint.SavedCount=State.Run.SavedCount=Slots.Num();
    State.Profile=Next;
    if(!State.Save(false))
    {
        State.Profile=Previous;
        State.Run.SavedCount=OldCount;
        return false;
    }
    for(int32 I=0;I<Slots.Num();++I) Slots[I]=I;
    return true;
}
