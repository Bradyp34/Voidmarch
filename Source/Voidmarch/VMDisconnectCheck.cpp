#include "VMGame.h"
#if !UE_BUILD_SHIPPING
#include "VMCheckpoint.h"
#include "VMEconomy.h"
#include "VMReward.h"
#include "GameFramework/PlayerController.h"

namespace VMDeparture
{
// One case per trio of processes. The survivor stays up across map travel.
struct FCheck
{
    FString Case;
    bool Leaving=false,Ready=false,Sent=false,Done=false;
    TWeakObjectPtr<AVMPilot> Guest,Survivor;
    int32 FieldCount=0,HostCash=0,PeerCash=0,Price=0;
    FCheck()
    {
        FString UserDir,Suffix;
        FGuid Token;
        if(!FParse::Value(FCommandLine::Get(),TEXT("UserDir="),UserDir) || UserDir.IsEmpty() ||
            !FParse::Value(FCommandLine::Get(),TEXT("saveddirsuffix="),Suffix) ||
            !FGuid::ParseExact(Suffix,EGuidFormats::Digits,Token) || !Token.IsValid())
            Fail(TEXT("use TestDisconnects.ps1 for isolated saves"));
        FParse::Value(FCommandLine::Get(),TEXT("VMCase="),Case);
        Leaving=FParse::Param(FCommandLine::Get(),TEXT("VMDeparting"));
    }
    void Fail(const TCHAR* Reason)
    {
        UE_LOG(LogTemp,Error,TEXT("VM DISCONNECT FAIL %s %s"),*Case,Reason);
        Done=true;
        FPlatformMisc::RequestExitWithStatus(false,1);
    }
    static int Card(AVMPilot* P,bool Gun)
    {
        const auto Hand=VMReward::Deal(P->State->Run,P->Kit);
        for(int I=0;I<3;++I)
        {
            const auto Kind=Hand[I].Kind;
            if(Gun?Kind==VMReward::EKind::Gun:Kind==VMReward::EKind::Upgrade || Kind==VMReward::EKind::Artifact || Kind==VMReward::EKind::Surge)
                return I;
        }
        return -1;
    }
    static void MoveTo(AVMPilot* P,int Index)
    {
        P->SetActorLocation(P->State->Level.Stations[Index]+FVector(-155,0,92),false,nullptr,ETeleportType::TeleportPhysics);
        P->ForceNetUpdate();
    }
    static void Claim(AVMPilot* P)
    {
        MoveTo(P,0);
        P->Act(10+VM::Loot,Card(P,false),FVector::ForwardVector);
    }
    void GuestTick(AVMState* S,AVMPilot* Local)
    {
        const auto& R=S->Run;
        // Pilot tick clears previous menus when a new room arrives.
        if(Local->LastRoom!=R.Serial || Local->LastStage!=R.Stage) return;
        if(R.Stage==VM::Base)
        {
            if(!Ready)
            {
                // Use normal reliable stance requests to label both roles
                // independently of connection order. Deployment resets both.
                Local->Stance(Leaving,!Leaving);
                Ready=true;
            }
            return;
        }
        if(!Leaving)
        {
            const int Next=Case==TEXT("Shop")?5:2;
            FVMRun Previous=R;
            Previous.Leg=Next-1;
            if(!Sent && R.Leg==Next && R.Stage==VM::Fight && R.SavedCount==2 && S->Team().Num()==2 &&
                Local->Revive==0 && Local->Kit.Money==170+VMEconomy::ClearPay(Previous))
            {
                UE_LOG(LogTemp,Display,TEXT("VM DISCONNECT PASS survivor leg=%d cash=%d"),R.Leg,Local->Kit.Money);
                Local->Stance(false,true);
                Sent=true;
            }
            return;
        }
        if(Case==TEXT("Down"))
        {
            if(Local->Kit.HP>0) return;
            // Let the guest finish generating this room before the timed revive.
            if(!Sent){Local->Stance(false,true); Sent=true;}
            if(!S->Team().ContainsByPredicate([](AVMPilot* P){return P->Revive>0;})) return;
        }
        else if(Case==TEXT("Open") || Case==TEXT("Claim"))
        {
            if(!Sent)
            {
                if(R.Stage!=VM::Reward || Local->Kit.Gun!=1 || !Local->Near(0)) return;
                Local->Menu(VM::Loot);
                if(Case==TEXT("Claim"))
                {
                    const int Slot=Card(Local,true);
                    Local->Choose(Slot);
                    Local->Choose(Slot); // two reliable requests before confirmation
                }
                Sent=true;
            }
            if(Case==TEXT("Claim") && (!Local->Kit.Claimed || Local->Kit.Gun==1)) return;
            if(Case==TEXT("Open") && (Local->Kit.Claimed || Local->Screen!=VM::Loot)) return;
        }
        else if(Case==TEXT("Shop"))
        {
            if(!Sent)
            {
                if(R.Stage!=VM::Gate || !Local->Near(0) || !Local->Scoped) return;
                Local->Menu(VM::Shop);
                Local->Choose(1);
                Sent=true;
            }
            if(Local->Screen!=VM::Shop || Local->Kit.Purchases!=1 || Local->Kit.ShopSpent!=VM::Prices[1] ||
                Local->Kit.Money!=230+VMEconomy::ClearPay(R)-VM::Prices[1]) return;
        }
        else if(Case!=TEXT("Gate") || R.Stage!=VM::Gate || !Local->Scoped) return;
        UE_LOG(LogTemp,Display,TEXT("VM DISCONNECT PASS departing %s"),*Case);
        Done=true;
        FPlatformMisc::RequestExitWithStatus(false,0);
    }
    void MenuTick(AVMPilot* Local)
    {
        if(!Sent || Leaving) return;
        const auto* PC=Cast<APlayerController>(Local->GetController());
        if(!PC || !PC->bShowMouseCursor || Local->Screen!=VM::Title || Local->MessageTime<=0 ||
            Local->Notice!=TEXT("Lost connection to the LAN host")) return Fail(TEXT("missing host loss notice or title"));
        Local->Choose(2);
        if(Local->Screen!=VM::JoinLan) return Fail(TEXT("join unavailable"));
        Local->Choose(1);
        if(Local->Screen!=VM::Title) return Fail(TEXT("back unavailable"));
        Local->Choose(0);
        if(Local->Screen!=VM::None || PC->bShowMouseCursor) return Fail(TEXT("play unavailable"));
        UE_LOG(LogTemp,Display,TEXT("VM DISCONNECT PASS host lost, title notice, join, back and play"));
        Done=true;
        FPlatformMisc::RequestExitWithStatus(false,0);
    }
    bool Saved(AVMState* S,AVMPilot* Host,AVMPilot* Peer)
    {
        FString Notice;
        const auto* Profile=VMCheckpoint::Load(Notice);
        if(!Profile || !Notice.IsEmpty() || Profile->Crew.Num()!=2 || Profile->Kits.Num()!=2 ||
            Profile->Timers.Num()!=2 || Profile->Account.SavedCount!=2 || !Profile->Account.CanResume ||
            Profile->Checkpoint.Leg!=S->Run.Leg || Profile->Checkpoint.Stage!=VM::Fight ||
            Profile->Checkpoint.SavedCount!=2 || Profile->Checkpoint.Seed!=S->Run.Seed) return false;
        for(auto* P:{Host,Peer})
        {
            const int Index=Profile->Crew.IndexOfByKey(P->Participant);
            if(Index<0) return false;
            const auto& K=Profile->Kits[Index];
            const int Cash=P==Host?HostCash:PeerCash,Spent=P==Host?Price:0;
            if(K.Money!=Cash || K.Earned!=Cash+Spent || K.FieldSpent || K.ShopSpent!=Spent ||
                K.Claimed || K.Rescues || K.Money!=P->Kit.Money || K.Gun!=P->Kit.Gun) return false;
        }
        return true;
    }
    void HostTick(AVMState* S,AVMPilot* Host)
    {
        auto& R=S->Run;
        const auto Squad=S->Team();
        if(R.Stage==VM::Base)
        {
            if(Squad.Num()!=3) return;
            for(auto* P:Squad)
            {
                if(!P->State || P->Participant.IsEmpty()) return;
                if(P==Host) continue;
                if(P->Sprinting) Guest=P;
                if(P->Scoped) Survivor=P;
            }
            if(!Guest.IsValid() || !Survivor.IsValid()) return;
            Guest->Kit.Gun=1;
            S->Launch(0,false);
            if(R.Stage!=VM::Fight) return Fail(TEXT("launch"));
            if(Case==TEXT("Shop")) S->SetRoom(4,4);
            FieldCount=S->Drops.Num();
            Host->Kit.Credit(200);
            Guest->Kit.Credit(230);
            Survivor->Kit.Credit(170);
            HostCash=200+VMEconomy::ClearPay(R);
            PeerCash=170+VMEconomy::ClearPay(R);
            if(Case==TEXT("Down"))
            {
                R.Countdown=120;
                Guest->Guard=0;
                Guest->Wound(1000);
                return;
            }
            R.Countdown=S->Pending=R.Remaining=0;
            S->Grant();
            Claim(Host);
            MoveTo(Guest.Get(),0);
            if(Case!=TEXT("Claim")) Claim(Survivor.Get());
            if(Case==TEXT("Shop") || Case==TEXT("Gate")) Claim(Guest.Get());
            return;
        }
        auto* Peer=Survivor.Get();
        if(!Peer) return Fail(TEXT("missing survivor"));
        if(Sent)
        {
            if(!Peer->Scoped) return;
            UE_LOG(LogTemp,Display,TEXT("VM DISCONNECT PASS host %s leg=%d cash=%d peer=%d spent=%d"),
                *Case,R.Leg,HostCash,PeerCash,Price);
            Done=true;
            Host->Menu(VM::Pause);
            Host->Choose(VM::QuitToDesktop);
            return;
        }
        if(Guest.IsValid())
        {
            if(!Ready && Case==TEXT("Down") && Guest->Scoped)
            {
                Host->Act(7,0,FVector::ForwardVector);
                if(Host->Rescue.Get()!=Guest.Get()) return Fail(TEXT("revive did not start"));
                Ready=true;
            }
            if(Ready || R.Stage!=VM::Gate) return;
            if(Case==TEXT("Shop"))
            {
                Price=Host->Kit.Price(0);
                Host->Act(10+VM::Shop,0,FVector::ForwardVector);
                HostCash-=Price;
                if(Host->Kit.ShopSpent!=Price) return Fail(TEXT("host purchase"));
            }
            else if(Case==TEXT("Gate"))
            {
                MoveTo(Host,2);
                MoveTo(Peer,2);
                Guest->SetActorLocation(S->Level.Start+FVector(0,0,92));
                Host->GateVote(R.Serial,1,INDEX_NONE);
                if(R.Stage!=VM::Gate || S->GateCloses>0 || !Host->GateBallot) return Fail(TEXT("one of three started travel"));
            }
            Guest->Scoped=true;
            Guest->ForceNetUpdate();
            Ready=true;
            return;
        }
        if(Squad.Num()!=2 || S->PlayerArray.Num()!=2 || Host->Revive>0 || !Host->Rescue.IsExplicitlyNull() ||
            Host->Kit.Rescues || Peer->Revive>0 || Peer->Kit.Rescues) return Fail(TEXT("roster or revive"));
        if(R.Stage==VM::Fight && Case==TEXT("Down"))
        {
            R.Countdown=S->Pending=R.Remaining=0;
            S->Grant();
            Claim(Host);
            Claim(Peer);
            return;
        }
        if(R.Stage==VM::Reward && Case==TEXT("Claim") && !Peer->Kit.Claimed)
        {
            if(S->Drops.Num()!=FieldCount+1 || S->Drops.Last().Gun!=1) return Fail(TEXT("duplicate trade"));
            const FVMDrop Drop=S->Drops.Last();
            Host->SetActorLocation(Drop.Pos+FVector(0,0,92));
            Host->Act(9,Drop.ID,FVector::ForwardVector);
            Host->Act(9,Drop.ID,FVector::ForwardVector);
            if(Host->Kit.Gun!=1 || S->Drops.Num()!=FieldCount+1 || S->Drops.Last().Gun!=0 ||
                S->Drops.Last().ID==Drop.ID) return Fail(TEXT("trade pickup"));
            ++FieldCount;
            Claim(Peer);
            return;
        }
        if(R.Stage!=VM::Gate) return;
        if(S->Drops.Num()!=FieldCount || !Host->Kit.Claimed || !Peer->Kit.Claimed) return Fail(TEXT("reward count"));
        MoveTo(Host,2);
        MoveTo(Peer,2);
        const int Next=R.Leg+1;
        if(!Host->GateBallot) Host->GateVote(R.Serial,1,INDEX_NONE);
        Peer->GateVote(R.Serial,1,INDEX_NONE);
        if(R.Stage!=VM::Fight || R.Leg!=Next || R.SavedCount!=2 || !Saved(S,Host,Peer))
            return Fail(TEXT("next checkpoint or currency"));
        R.Countdown=120;
        Sent=true;
    }
};
}

void VMDisconnectCheck(AVMState* S)
{
    static VMDeparture::FCheck Check;
    if(Check.Done) return;
    for(auto* P:S->Team()) if(P->IsLocallyControlled() && P->State && P->SawTitle && P->GetController())
    {
        P->Auto=true;
        if(S->GetNetMode()==NM_Standalone)
        {
            if(S->Run.Stage==VM::Base) Check.MenuTick(P);
        }
        else if(S->HasAuthority()) Check.HostTick(S,P);
        else Check.GuestTick(S,P);
        return;
    }
}
#endif
