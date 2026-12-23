#include "VMGame.h"
#include "VMArmory.h"
#if !UE_BUILD_SHIPPING

// Two successive guest processes share a fresh local identity. Only the
// first guest makes a selection. The second acknowledges a restored suit
// with the normal aim RPC, then verifies both loadouts on a real wipe.
void VMFinishCheck(AVMState* S)
{
    enum EStep { Prepare, Equipped, Disconnect, Rejoin, Wipe, Done };
    static EStep Step=Prepare;
    static FString Original;
    static const bool Returning=FParse::Param(FCommandLine::Get(),TEXT("VMReturningGuest"));
    const bool Host=S->HasAuthority();
    auto& R=S->Run;
    AVMPilot* Local=nullptr;
    AVMPilot* Remote=nullptr;
    for(auto* P:S->Team())
    {
        if(P->IsLocallyControlled()){Local=P; P->Auto=true;}
        else Remote=P;
    }
    if(!Local || !Local->State || !Local->GetController()) return;
    if(Host && !Remote)
    {
        if(Step==Disconnect) Step=Rejoin;
        if(Step==Done) FPlatformMisc::RequestExitWithStatus(false,0);
        return;
    }
    if(!Remote || !Remote->State || (Host && Remote->Participant.IsEmpty())) return;
    if(Host && Step==Prepare)
    {
        Original=Remote->Participant;
        R.Points=VM::Price(4,0)+VM::Price(4,1);
        Local->SetActorLocation(S->Level.Stations[2]+FVector(-147,0,92));
        Local->Act(10+VM::Archive,401,FVector::ForwardVector);
        Local->Act(10+VM::Archive,400,FVector::ForwardVector);
        Remote->SetActorLocation(S->Level.Stations[0]+FVector(-147,0,92),false,nullptr,ETeleportType::TeleportPhysics);
        Step=Equipped;
    }
    if(!Host && !Returning && Step==Prepare && R.OwnsFinish(2) && Local->Near(0))
    {
        Local->Menu(VM::Roster); Local->Panel=1; Local->Choose(VMArmory::Extras(R).Find(6));
        Step=Equipped;
    }
    if(Local->Kit.Coat!=(Host?1:2) || Remote->Kit.Coat!=(Host?2:1) ||
        Remote->Body.DisplayedFinish()!=Remote->Kit.Coat || R.OwnsFinish(3)) return;
    const TCHAR* Role=Host?TEXT("host"):TEXT("guest");
    if(Step==Equipped)
    {
        if(Host) Remote->Scoped=true;
        else if(!Local->Scoped) return;
        UE_LOG(LogTemp,Display,TEXT("VM FINISH PASS %s equipped host=1 guest=2"),Role);
        Step=Disconnect;
        if(!Host) FPlatformMisc::RequestExitWithStatus(false,0);
        return;
    }
    if(!Host && Returning && Step==Prepare)
    {
        if(R.Stage!=VM::Base) return;
        Local->Stance(false,true);
        Step=Wipe;
    }
    if(Host && Step==Rejoin && Remote->Scoped && Remote->Participant==Original)
    {
        S->Launch(0,false);
        if(R.Stage!=VM::Fight) return;
        Local->Kit.HP=Remote->Kit.HP=0;
        Step=Wipe;
    }
    if(Step!=Wipe || R.Stage!=VM::Lost || R.CanResume || S->History.Num()!=1) return;
    const auto& Entry=S->History[0];
    if(Entry.Loadouts.Num()!=2 || !Entry.Summary.Contains(TEXT("Lost")) ||
        !Entry.Loadouts[0].Suit.Contains(VM::Coats[1]) || !Entry.Loadouts[1].Suit.Contains(VM::Coats[2])) return;
    UE_LOG(LogTemp,Display,TEXT("VM FINISH PASS %s rejoined host=1 guest=2 wipe=2"),Role);
    Step=Done;
    if(!Host) FPlatformMisc::RequestExitWithStatus(false,0);
}
#endif
