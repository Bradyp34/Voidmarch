#include "VMEcho.h"
#include "VMJunction.h"
#include "VMGate.h"

#if !UE_BUILD_SHIPPING
// Runs after the two-person reconnect and inspection in -VMNetCheck. Stance
// is reliable on the same actor channel as Act, so each ADS press acknowledges
// all preceding requests without a network timing assumption or test-only RPC.
void VMEchoNetCheck(AVMState& S)
{
    enum EStep { Inspect,ExitGate,Ready,Withdraw,Replication,Done };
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
    const auto& R=S.Run;
    if(T.Step!=Replication && (R.Leg!=5 || R.Stage!=VM::Gate || Local->LastRoom!=R.Serial)) return;
    if(T.Step==ExitGate)
    {
        if(!Guest->Near(2) || Guest->Kit.EchoBank!=Mask || Captain->Kit.EchoBank!=Mask) return;
        if(!VMEcho::Site(R)) return Fail(TEXT("missing site"));
        T.CaptainId=VMEcho::Offer(R,Captain->Kit,0);
        const int First=VMEcho::Offer(R,Guest->Kit,0);
        T.GuestId=First==T.CaptainId?VMEcho::Offer(R,Guest->Kit,1):First;
        if(T.CaptainId<0 || T.GuestId<0 || T.CaptainId==T.GuestId) return Fail(TEXT("invalid choices"));
        if(!Server)
        {
            int Invalid=0;
            while(Invalid==First || Invalid==VMEcho::Offer(R,Guest->Kit,1)) ++Invalid;
            Guest->GateVote(R.Serial-1,0,First);
            Guest->GateVote(R.Serial,0,Invalid);
            Guest->GateVote(R.Serial,1,First);
            Guest->Act(93,Invalid,Axis);
            Guest->Act(93,32+Owned,Axis);
            Guest->Act(93,32+Owned,Axis);
            Guest->Menu(VM::RouteMap);
            Guest->Choose(0);
            Guest->Choose(2);
            Guest->GateVote(R.Serial,0,T.GuestId); // Cannot rewrite a ready ballot.
        }
        T.Step=Ready;
        return;
    }
    if(T.Step==Ready)
    {
        const auto V=VMGate::View(*Local);
        if(!V.Ready || !V.Seconds) return;
        if(V.Ready!=1 || V.Total!=2 || V.Choice!=(Server?INDEX_NONE:0) ||
            Guest->GateEcho>=0 || Guest->Kit.EchoTrial>=0) return Fail(TEXT("skip and countdown"));
        if(!Server)
        {
            Guest->Choose(0);
            Guest->Stance(false,true);
        }
        T.Step=Withdraw;
        return;
    }
    if(T.Step==Withdraw)
    {
        if(Server)
        {
            if(!Guest->Scoped) return;
            if(S.GateCloses>0 || Guest->GateBallot) return Fail(TEXT("cancel countdown"));
            Guest->Scoped=false;
            const float Health=Captain->Kit.HP;
            Captain->Kit.HP=0;
            Captain->GateVote(R.Serial,0,T.CaptainId);
            Captain->Kit.HP=Health;
            if(Captain->GateBallot) return Fail(TEXT("downed ballot"));
            Captain->Menu(VM::RouteMap);
            Captain->Choose(0);
            Captain->Choose(0);
            if(Captain->GateEcho!=T.CaptainId || Captain->Kit.EchoTrial>=0 || S.GateCloses<=0)
                return Fail(TEXT("pending trial"));
        }
        else
        {
            if(!Captain->GateBallot || Guest->GateBallot) return;
            if(Captain->GateEcho>=0) return Fail(TEXT("private choice leaked"));
            Guest->Menu(VM::RouteMap);
            Guest->Choose(0);
            Guest->Choose(VMEcho::Offer(R,Guest->Kit,0)==T.GuestId?0:1);
            Guest->Stance(false,true);
        }
        T.Step=Replication;
        return;
    }
    if(T.Step==Replication)
    {
        if(R.Leg!=6 || R.Stage!=VM::Fight || (Server && !Guest->Scoped)) return;
        const bool Matches=!Guest->GateBallot && !Captain->GateBallot && S.GateCloses==0 &&
            Captain->Kit.EchoTrial==T.CaptainId && Guest->Kit.EchoTrial==T.GuestId &&
            Captain->Kit.EchoBank==Mask && Captain->Kit.Echoes==Mask &&
            Guest->Kit.EchoBank==Mask && Guest->Kit.Echoes==0;
        if(!Matches)
        {
            if(Server) Fail(TEXT("personal trials or socket replay"));
            return;
        }
        UE_LOG(LogTemp,Display,TEXT("VM ECHO PASS %s guest ready, cancel, unanimous travel, distinct trials %d/%d, guest socket removed"),
            Server?TEXT("host"):TEXT("guest"),T.CaptainId,T.GuestId);
        T.Step=Done;
    }
}
#endif
