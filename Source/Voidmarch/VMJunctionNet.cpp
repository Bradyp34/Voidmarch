#include "VMJunction.h"
#include "VMConversion.h"
#include "VMReward.h"

#if !UE_BUILD_SHIPPING
// Follow the Echo check on the same two loopback peers. The reliable stance
// changes acknowledge each client's observations on the existing actor channel.
// Wait for those acknowledgements before replacing a room, even in bypass.
void VMJunction::NetCheck(AVMState& S)
{
    enum EStep { Echo,Prepare,Relay,Committed,Fight,Done,Failed };
    struct FProgress
    {
        TWeakObjectPtr<AVMState> State;
        EStep Phase=Echo;
        int Route=Bypass;
    };
    static FProgress T;
    if(T.State.Get()!=&S){T=FProgress();T.State=&S;}
    if(T.Phase==Done){VMConversion::NetCheck(S);return;}
    if(T.Phase==Failed) return;
    const auto Crew=S.Team();
    if(Crew.Num()!=2) return;
    auto* Local=Crew[0]->IsLocallyControlled()?Crew[0]:Crew[1];
    auto* Other=Local==Crew[0]?Crew[1]:Crew[0];
    if(!Local->IsLocallyControlled() || !Local->State || !Other->State) return;
    const bool Host=S.HasAuthority();
    auto* Guest=Host?Other:Local;
    auto& R=S.Run;
    const TCHAR* Peer=Host?TEXT("host"):TEXT("guest");
    auto Fail=[&](const TCHAR* Reason){
        UE_LOG(LogTemp,Error,TEXT("VM JUNCTION FAIL %s %s phase=%d leg=%d route=%d actual=%d"),
            Peer,Reason,int(T.Phase),R.Leg,T.Route,R.Junction);
        T.Phase=Failed;
    };

    if(T.Phase==Echo)
    {
        // Last Echo acknowledgement left the guest aiming down sights.
        if(!Host) Guest->Stance(false,false);
        else if(Guest->Scoped) return;
        T.Phase=Prepare;
    }
    if(T.Phase==Prepare)
    {
        if(Host)
        {
            R.World=0;
            R.VisitVersion=FVMRun::CurrentVisit;
            R.ChoiceBits=2<<2;
            R.Junction=Bypass;
            S.SetRoom(2,1,false);
            R.Stage=VM::Gate;
            S.Pending=R.Remaining=0;
            for(auto* Pilot:Crew)
            {
                Pilot->Kit.Claimed=true;
                Pilot->SetActorLocation(Location(S)+FVector(110,Pilot==Guest?-75:75,92));
                Pilot->ForceNetUpdate();
            }
            S.ForceNetUpdate();
        }
        T.Phase=Relay;
        return;
    }
    if(Local->LastRoom!=R.Serial || S.Seen!=R.Serial) return;
    if(T.Phase==Relay)
    {
        if(R.Leg!=2 || R.Stage!=VM::Gate || !Near(*Guest)) return;
        if(!Host)
        {
            Guest->Menu(VM::Junction);
            Guest->Choose(1);
            if(Guest->Screen!=VM::None) return Fail(TEXT("guest commit menu"));
            // In range, live and sending the opposite choice to the host.
            Guest->Act(94,T.Route==Overload?Shelter:Overload,FVector::ForwardVector);
            Guest->Stance(false,true);
        }
        else
        {
            if(!Guest->Scoped) return;
            if(R.Junction!=Bypass || !Near(*Local)) return Fail(TEXT("guest changed route or host unreachable"));
            Local->Menu(VM::Junction);
            if(T.Route==Bypass) Local->Menu(VM::None);
            else Local->Choose(T.Route-1);
            if(R.Junction!=T.Route || Local->Screen!=VM::None) return Fail(TEXT("host choice"));
        }
        T.Phase=Committed;
        return;
    }
    if(T.Phase==Committed)
    {
        if(!Host)
        {
            if(T.Route!=Bypass)
            {
                if(R.Junction!=T.Route) return;
                Guest->Stance(false,false);
            }
        }
        else
        {
            if(T.Route!=Bypass && Guest->Scoped) return;
            // Isolate one real boss, advancing only its portal animation.
            S.SetRoom(3,3,true);
            R.WaveBand=3;
            S.SpawnFoe(true);
            if(S.Foes.Num()!=1 || !S.Foes[0].Boss || !S.Profile ||
                S.Profile->Checkpoint.Junction!=T.Route) return Fail(TEXT("boss checkpoint"));
            S.Pending=0;
            R.Remaining=1;
            S.Foes[0].Arrival=1;
            Step(S,.016f);
            S.ForceNetUpdate();
        }
        T.Phase=Fight;
        return;
    }
    if(T.Phase!=Fight || R.Leg!=3 || R.Stage!=VM::Fight || S.Foes.Num()!=1 || (Host && !Guest->Scoped)) return;
    if(!S.Foes[0].Boss || R.Junction!=T.Route || Boss(R)!=(T.Route!=Bypass))
        return Fail(TEXT("boss route"));
    if(T.Route==Bypass && R.GridTime>=0) return Fail(TEXT("bypass activated a hazard"));
    if(T.Route!=Bypass && (R.GridTime<=0 || R.GridTime>(T.Route==Shelter?Duration:Warning) ||
        R.GridPoint.IsNearlyZero())) return Fail(TEXT("missing boss field or warning"));
    const auto Hand=VMReward::Deal(R,Guest->Kit);
    const int Slot=VMReward::ChargedSlot(R,Hand);
    if((Slot>=0)!=(T.Route==Overload) || (Slot>=0 && Hand[Slot].Roll.Level!=3))
        return Fail(TEXT("bonus equipment"));
    UE_LOG(LogTemp,Display,TEXT("VM JUNCTION PASS %s route=%d seed=%d layout=%d boss=%d slot=%d kind=%d item=%d level=%d"),
        Peer,T.Route,R.Seed,R.Layout(),S.Foes[0].Type+3*S.Foes[0].Variant,Slot,Slot<0?-1:int(Hand[Slot].Kind),
        Slot<0?-1:Hand[Slot].Id,Slot<0?0:Hand[Slot].Roll.Level);
    if(!Host) Guest->Stance(false,true);
    if(T.Route==Overload)
    {
        T.Phase=Done;
        if(Host){R.Stage=VM::Gate; R.Remaining=0; S.Foes.Reset();}
    }
    else {++T.Route;T.Phase=Prepare;}
}
#endif
