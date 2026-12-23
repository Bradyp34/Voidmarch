#include "VMEcho.h"
#include "VMJunction.h"

#if !UE_BUILD_SHIPPING
// Runs after the two-person reconnect and inspection in -VMNetCheck. Stance
// is reliable on the same actor channel as Act, so each ADS press acknowledges
// all preceding requests without a network timing assumption or test-only RPC.
void VMEchoNetCheck(AVMState& S)
{
    enum EStep { Inspect,ExitGate,Shrine,Replication,Done };
    struct FProgress
    {
        TWeakObjectPtr<AVMState> State;
        EStep Step=Inspect;
        int CaptainId=INDEX_NONE,GuestId=INDEX_NONE;
    };
    static FProgress T;
    if(T.State.Get()!=&S){T=FProgress();T.State=&S;}
    if(T.Step==Done){VMJunction::NetCheck(S);return;}

    const auto Crew=S.Team();
    if(Crew.Num()!=2) return;
    AVMPilot* Local=Crew[0]->IsLocallyControlled()?Crew[0]:Crew[1];
    AVMPilot* Remote=Local==Crew[0]?Crew[1]:Crew[0];
    if(!Local->IsLocallyControlled() || !Local->State || !Remote->State) return;
    const bool Server=S.HasAuthority();
    AVMPilot* Captain=Server?Local:Remote;
    AVMPilot* Guest=Server?Remote:Local;
    auto Fail=[&](const TCHAR* Why){
        UE_LOG(LogTemp,Error,TEXT("VM ECHO FAIL %s %s step=%d leg=%d captain=%d guest=%d"),
            Server?TEXT("host"):TEXT("guest"),Why,int(T.Step),S.Run.Leg,Captain->Kit.EchoTrial,Guest->Kit.EchoTrial);
        T.Step=Done;
    };
    auto Move=[&](int Station){
        for(auto* P:Crew)
        {
            P->SetActorLocation(S.Level.Stations[Station]+FVector(-155,P==Captain?64:-64,92));
            P->ForceNetUpdate();
        }
    };
    constexpr int Owned=17,Mask=1<<Owned;
    const FVector Axis=FVector::ForwardVector;
    if(T.Step==Inspect)
    {
        if(!Server)
        {
            Guest->Menu(VM::None);
            Guest->Stance(false,true);
        }
        else
        {
            if(!Guest->Scoped) return;
            S.SetRoom(5,1,false);
            S.Run.Stage=VM::Gate;
            S.Pending=S.Run.Remaining=0;
            for(auto* P:Crew)
            {
                P->Kit.Claimed=true;
                P->Kit.EchoBank=P->Kit.Echoes=Mask;
            }
            Move(2);
            S.ForceNetUpdate();
        }
        T.Step=ExitGate;
        return;
    }
    if(S.Run.Leg!=5 || S.Run.Stage!=VM::Gate || Local->LastRoom!=S.Run.Serial) return;
    if(T.Step==ExitGate)
    {
        if(!Guest->Near(2) || Guest->Near(1) || Guest->Kit.EchoBank!=Mask || Captain->Kit.EchoBank!=Mask) return;
        if(!VMEcho::Site(S.Run)) return Fail(TEXT("missing site"));
        T.CaptainId=VMEcho::Offer(S.Run,Captain->Kit,0);
        const int First=VMEcho::Offer(S.Run,Guest->Kit,0);
        T.GuestId=First==T.CaptainId?VMEcho::Offer(S.Run,Guest->Kit,1):First;
        if(T.CaptainId<0 || T.GuestId<0 || T.CaptainId==T.GuestId) return Fail(TEXT("invalid choices"));
        if(!Server)
        {
            Guest->Act(6,2,Axis); // Both players are gathered. Only the captain can commit.
            Guest->Act(92,T.GuestId,Axis); // Valid ID, wrong station.
            Guest->Stance(false,true);
        }
        else
        {
            if(!Guest->Scoped) return;
            Guest->Scoped=false;
            if(Guest->Kit.EchoTrial!=INDEX_NONE) return Fail(TEXT("distant claim"));
            Move(1);
            const float Health=Captain->Kit.HP;
            Captain->Kit.HP=0;
            Captain->Act(92,T.CaptainId,Axis);
            Captain->Kit.HP=Health;
            if(Captain->Kit.EchoTrial!=INDEX_NONE) return Fail(TEXT("downed claim"));
            Captain->Act(92,T.CaptainId,Axis);
            if(Captain->Kit.EchoTrial!=T.CaptainId || Guest->Kit.EchoTrial!=INDEX_NONE)
                return Fail(TEXT("captain claim"));
        }
        T.Step=Shrine;
        return;
    }
    if(T.Step==Shrine)
    {
        if(!Server)
        {
            if(!Guest->Near(1) || Captain->Kit.EchoTrial!=T.CaptainId) return;
            const int Slot=VMEcho::Offer(S.Run,Guest->Kit,0)==T.GuestId?0:1;
            const int Other=VMEcho::Offer(S.Run,Guest->Kit,1-Slot);
            int Invalid=0;
            while(Invalid==Other || Invalid==T.GuestId) ++Invalid;
            Guest->Act(92,Invalid,Axis); // In range, outside the hand.
            Guest->Menu(VM::EchoVault);
            Guest->Choose(Slot);
            Guest->Act(92,Other,Axis); // Cannot overwrite a committed trial.
            Guest->Act(93,Invalid,Axis); // Cannot equip an unowned Echo.
            Guest->Act(93,32+Owned,Axis);
            Guest->Act(93,32+Owned,Axis); // Replayed removal must leave the socket empty.
            Guest->Stance(false,true);
        }
        else if(!Guest->Scoped) return;
        T.Step=Replication;
    }
    if(T.Step==Replication)
    {
        const bool Matches=Captain->Kit.EchoTrial==T.CaptainId && Guest->Kit.EchoTrial==T.GuestId &&
            Captain->Kit.EchoBank==Mask && Captain->Kit.Echoes==Mask &&
            Guest->Kit.EchoBank==Mask && Guest->Kit.Echoes==0;
        if(!Matches)
        {
            if(Server) Fail(TEXT("personal trials or socket replay"));
            return;
        }
        UE_LOG(LogTemp,Display,TEXT("VM ECHO PASS %s captain exit authority, distinct trials %d/%d, guest socket removed"),
            Server?TEXT("host"):TEXT("guest"),T.CaptainId,T.GuestId);
        T.Step=Done;
    }
}
#endif
