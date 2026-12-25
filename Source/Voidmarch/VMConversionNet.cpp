#include "VMConversion.h"

#if !UE_BUILD_SHIPPING
#include "VMPair.h"

// Run after the third junction replay. Stance and Act share a reliable actor
// channel, so the host can check each rejection before opening the next step.
void VMConversion::NetCheck(AVMState& S)
{
    enum EStep { Depot,Distance,Offers,Selection,Deploy,Shot,Done,Failed };
    struct FProgress
    {
        TWeakObjectPtr<AVMState> State;
        EStep Phase=Depot;
        int CaptainMode=Stock,GuestMode=Stock,Shots=0,Visibility=0;
    };
    static FProgress T;
    if(T.State.Get()!=&S){T=FProgress();T.State=&S;T.Visibility=S.Lobby.Mode;}
    if(T.Phase==Done){VMPair::NetCheck(S);return;}
    if(T.Phase==Failed) return;
    const auto Crew=S.Team();
    if(Crew.Num()!=2) return;
    auto* Local=Crew[0]->IsLocallyControlled()?Crew[0]:Crew[1];
    auto* Other=Local==Crew[0]?Crew[1]:Crew[0];
    if(!Local->IsLocallyControlled() || !Local->State || !Other->State) return;
    const bool Host=S.HasAuthority();
    auto* Captain=Host?Local:Other;
    auto* Guest=Host?Other:Local;
    auto& R=S.Run;
    const TCHAR* Peer=Host?TEXT("host"):TEXT("guest");
    const FVector Forward=FVector::ForwardVector;
    auto Fail=[&](const TCHAR* Why){
        UE_LOG(LogTemp,Error,TEXT("VM CONVERSION FAIL %s %s phase=%d leg=%d modes=%d/%d mask=%d"),
            Peer,Why,int(T.Phase),R.Leg,Captain->Kit.Conversion,Guest->Kit.Conversion,Guest->Progress().SeenConversions);
        T.Phase=Failed;
    };
    auto Move=[&](int Station){
        for(auto* P:Crew)
        {
            P->SetActorLocation(S.Level.Stations[Station]+FVector(-86,P==Guest?-72:72,92));
            P->ForceNetUpdate();
        }
    };
    auto Choose=[](AVMPilot* Pilot,int Row){
        Pilot->Menu(VM::Shop);
        Pilot->Panel=2;
        Pilot->Choose(Row);
        return Pilot->Screen==VM::Shop && Pilot->Panel==2;
    };

    if(T.Phase==Depot)
    {
        if(Host)
        {
            S.SetRoom(4,4,false);
            S.Pending=R.Remaining=0;
            R.Stage=VM::Gate;
            for(auto* P:Crew) P->Kit.Claimed=true;
            Move(2);
            S.Save(true);
            S.ForceNetUpdate();
        }
        T.Phase=Distance;
        return;
    }
    if(Local->LastRoom!=R.Serial || S.Seen!=R.Serial) return;
    if(T.Phase<=Selection && (R.Leg!=4 || R.Stage!=VM::Gate || !R.Cache())) return;
    if(T.Phase==Distance)
    {
        if(!Guest->Near(2) || Guest->Near(0)) return;
        T.CaptainMode=Option(R,0);
        T.GuestMode=Option(R,2);
        T.Shots=Guest->Kit.Shots;
        if(T.CaptainMode!=Bank || Option(R,1)!=Fork || T.GuestMode!=Delay || Option(R,3)!=Stock)
            return Fail(TEXT("invalid depot offers"));
        if(!Host)
        {
            Guest->Act(95,R.Serial*4+T.GuestMode,Forward);
            Guest->Stance(false,true);
        }
        else
        {
            if(!Guest->Scoped) return;
            if(Guest->Kit.Conversion!=Stock) return Fail(TEXT("distant request"));
            Guest->Scoped=false;
            Move(0);
        }
        T.Phase=Offers;
        return;
    }
    if(T.Phase==Offers)
    {
        if(!Guest->Near(0)) return;
        if(!Host)
        {
            Guest->Act(95,(R.Serial-1)*4+T.GuestMode,Forward);
            Guest->Act(95,(R.Serial+1)*4+T.GuestMode,Forward);
            Guest->Stance(false,true);
        }
        else
        {
            if(!Guest->Scoped) return;
            if(Guest->Kit.Conversion!=Stock) return Fail(TEXT("stale or future depot request"));
            Guest->Scoped=false;
            if(!Choose(Captain,0) || Captain->Kit.Conversion!=T.CaptainMode ||
                Guest->Kit.Conversion!=Stock) return Fail(TEXT("captain selection"));
            Captain->Menu(VM::None);
        }
        T.Phase=Selection;
        return;
    }
    if(T.Phase==Selection)
    {
        if(!Host)
        {
            if(Captain->Kit.Conversion!=T.CaptainMode) return;
            if(Guest->Kit.Conversion!=Stock || !Choose(Guest,2)) return Fail(TEXT("guest menu"));
            Guest->Stance(false,true);
        }
        else
        {
            if(!Guest->Scoped) return;
            if(Captain->Kit.Conversion!=T.CaptainMode || Guest->Kit.Conversion!=T.GuestMode ||
                Guest->Progress().SeenConversions) return Fail(TEXT("personal selections or early discovery"));
            Move(2);
            Captain->GateVote(R.Serial,1,INDEX_NONE);
            Guest->GateVote(R.Serial,1,INDEX_NONE);
            if(R.Leg!=5 || R.Danger()!=1 || !S.Profile || S.Profile->Checkpoint.Leg!=5 ||
                S.Profile->Checkpoint.ChoiceBits!=((2<<2)|(2<<8))) return Fail(TEXT("assault checkpoint"));
        }
        T.Phase=Deploy;
        return;
    }
    if(R.Leg!=5 || R.Stage!=VM::Fight) return;
    if(T.Phase==Deploy)
    {
        if(Captain->Kit.Conversion!=T.CaptainMode || Guest->Kit.Conversion!=T.GuestMode)
        {
            if(Host) Fail(TEXT("selection lost on deployment"));
            return;
        }
        if(!Host)
        {
            if(Guest->Progress().SeenConversions || Guest->Kit.Shots!=T.Shots) return Fail(TEXT("discovered before firing"));
            Guest->Act(0,0,Guest->GetControlRotation().Vector());
            Guest->Stance(false,true);
        }
        else if(!Guest->Scoped) return;
        T.Phase=Shot;
    }
    const int Mask=1<<T.GuestMode;
    if(Guest->Kit.Shots!=T.Shots+1 || Guest->Progress().SeenConversions!=Mask)
    {
        if(Host) Fail(TEXT("guest shot or archive"));
        return;
    }
    if(Host && (S.Profile->Account.SeenConversions || R.SeenConversions)) return Fail(TEXT("guest discovery leaked to host"));
    if(S.Lobby.Mode!=T.Visibility) return Fail(TEXT("lobby visibility changed"));
    UE_LOG(LogTemp,Display,TEXT("VM CONVERSION PASS %s modes=%d/%d shots=%d mask=%d"),
        Peer,T.CaptainMode,T.GuestMode,Guest->Kit.Shots,Guest->Progress().SeenConversions);
    T.Phase=Done;
}
#endif
