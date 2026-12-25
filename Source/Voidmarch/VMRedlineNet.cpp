#include "VMRedline.h"
#if !UE_BUILD_SHIPPING
#include "VMGame.h"
#include "VMRedlineShop.h"
#include "Engine/World.h"

// Continue only after both peers have seen the link hit. The guest sends
// stance changes on the same reliable channel as shop requests. Each change
// tells the host when it can check the preceding request, including replays.
void VMRedline::NetCheck(AVMState& S,AVMPilot& Captain,AVMPilot& Guest)
{
    enum EStep {Setup,Depot,Buy,Disable,Enable,Fight,Receipt,Done};
    struct FCheck
    {
        TWeakObjectPtr<AVMState> World;
        EStep Step=Setup;
        double Deadline=0;
        int First=0,Second=0,CaptainAbsorbed=0,GuestAbsorbed=0;
    };
    static FCheck T;
    if(T.World.Get()!=&S){T=FCheck();T.World=&S;}
    if(T.Step==Done) return;
    const bool Host=S.HasAuthority();
    const TCHAR* Peer=Host?TEXT("host"):TEXT("guest");
    auto& R=S.Run;
    auto& C=Captain.Kit;
    auto& G=Guest.Kit;
    auto& Local=Host?Captain:Guest;
    // Both pilots can afford a second purchase, so a stale request would cost
    // real salvage. Identical unarmored Striders take the same incoming hit.
    constexpr int Cash=Price*2+17;
    auto Fail=[&](const TCHAR* Why)
    {
        UE_LOG(LogTemp,Error,TEXT("VM REDLINE FAIL %s %s step=%d room=%d leg=%d modules=%d/%d revisions=%d/%d salvage=%d/%d shield=%.0f/%.0f hp=%.0f/%.0f"),
            Peer,Why,int(T.Step),R.Serial,R.Leg,C.Redline,G.Redline,C.RedlineRevision,G.RedlineRevision,
            C.Money,G.Money,C.Barrier,G.Barrier,C.HP,G.HP);
        T.Step=Done;
    };
    auto Purchased=[&](const FVMKit& K,int Id,int Revision)
    {
        return K.Redline==Id && K.RedlineStop==R.World+1 && !K.RedlinePrior &&
            K.RedlineRevision==Revision && K.Overclocked()==bool(Revision%2) &&
            K.Money==Cash-Price && K.ShopSpent==Price && !K.Purchases;
    };
    const double Now=S.GetWorld()->GetTimeSeconds();
    if(!T.Deadline) T.Deadline=Now+8.;
    if(Now>T.Deadline) return Fail(TEXT("missing replicated step"));
    if(T.Step==Setup)
    {
        if(!Host) Guest.Stance(true,false);
        else
        {
            if(!Guest.Sprinting) return;
            S.SetRoom(4,4,false);
            S.Pending=R.Remaining=0;
            R.Stage=VM::Gate;
            for(auto* Pilot:{&Captain,&Guest})
            {
                auto& K=Pilot->Kit;
                K=FVMKit();
                K.Op=2;
                K.HP=K.MaxHP();
                K.Credit(Cash);
                K.Claimed=true;
                Pilot->SetActorLocation(S.Level.Stations[0]+FVector(-86,Pilot==&Guest?-72:72,92));
                Pilot->ForceNetUpdate();
            }
            S.ForceNetUpdate();
        }
        T.Step=Depot;
        return;
    }
    if(Local.LastRoom!=R.Serial || S.Seen!=R.Serial) return;
    if(T.Step==Depot)
    {
        if(R.Leg!=4 || R.Stage!=VM::Gate || !Local.Near(0) || C.Op!=2 || G.Op!=2) return;
        T.First=VMRedlineShop::Offer(R,C,0);
        T.Second=VMRedlineShop::Offer(R,G,1);
        if(!T.First || !T.Second || T.First==T.Second) return Fail(TEXT("missing distinct offers"));
        Local.Menu(VM::Shop);
        Local.Panel=VMRedlineShop::Panel;
        if(Local.Count()!=2) return Fail(TEXT("initial shop page"));
        if(!Host)
        {
            const int Stale=VMRedlineShop::Code(R,G,0);
            Guest.Choose(1);
            Guest.Act(VMRedlineShop::Action,Stale,FVector::ForwardVector);
            Guest.Stance(false,true);
        }
        T.Step=Buy;
        return;
    }
    if(T.Step==Buy)
    {
        if(Host)
        {
            if(!Guest.Scoped) return;
            if(!Purchased(G,T.Second,1) || C.Redline || C.Money!=Cash) return Fail(TEXT("guest debit or stale offer"));
            Captain.Choose(0);
        }
        else if(C.RedlineRevision<1 || G.RedlineRevision<1) return;
        if(!Purchased(C,T.First,1) || !Purchased(G,T.Second,1) || Local.Count()!=3)
            return Fail(TEXT("personal purchase"));
        UE_LOG(LogTemp,Display,TEXT("VM REDLINE BUY %s room=%d modules=%d/%d spent=%d/%d stale=blocked"),
            Peer,R.Serial,T.First,T.Second,C.ShopSpent,G.ShopSpent);
        if(!Host)
        {
            const int Replay=VMRedlineShop::Code(R,G,VMRedlineShop::Toggle);
            Guest.Choose(VMRedlineShop::Toggle);
            Guest.Act(VMRedlineShop::Action,Replay,FVector::ForwardVector);
            Guest.Stance(false,false);
        }
        T.Step=Disable;
        return;
    }
    if(T.Step==Disable)
    {
        if(Host)
        {
            if(Guest.Scoped) return;
            if(!Purchased(G,T.Second,2) || !Purchased(C,T.First,1)) return Fail(TEXT("toggle replay or ownership"));
            Captain.Choose(VMRedlineShop::Toggle);
        }
        else if(C.RedlineRevision<2 || G.RedlineRevision<2) return;
        if(!Purchased(C,T.First,2) || !Purchased(G,T.Second,2) ||
            C.ShieldLimit()!=75 || G.ShieldLimit()!=75) return Fail(TEXT("disabled shield limit"));
        if(!Host)
        {
            Guest.Choose(VMRedlineShop::Toggle);
            Guest.Menu(VM::None);
            Guest.Stance(true,false);
        }
        T.Step=Host?Enable:Fight;
        return;
    }
    if(T.Step==Enable)
    {
        if(!Guest.Sprinting) return;
        if(!Purchased(C,T.First,2) || !Purchased(G,T.Second,3)) return Fail(TEXT("guest reactivation"));
        Captain.Menu(VM::None);
        // Commit both ordinary ballots and check the checkpoint by participant,
        // independent of actor enumeration order.
        Captain.SetActorLocation(S.Level.Stations[2]+FVector(-86,72,92));
        Captain.GateVote(R.Serial,1,INDEX_NONE);
        Guest.GateVote(R.Serial,1,INDEX_NONE);
        if(R.Leg!=5 || R.Stage!=VM::Fight || !S.Profile || S.Profile->Checkpoint.Serial!=R.Serial)
            return Fail(TEXT("depot vote"));
        const int HostIndex=S.Profile->Crew.IndexOfByKey(Captain.Participant);
        const int GuestIndex=S.Profile->Crew.IndexOfByKey(Guest.Participant);
        const auto& Kits=S.Profile->Kits;
        if(!Kits.IsValidIndex(HostIndex) || !Kits.IsValidIndex(GuestIndex) ||
            !Purchased(Kits[HostIndex],T.First,2) || !Purchased(Kits[GuestIndex],T.Second,3))
            return Fail(TEXT("personal checkpoint"));
        T.CaptainAbsorbed=Captain.RedlineAbsorbed;
        T.GuestAbsorbed=Guest.RedlineAbsorbed;
        for(auto* Pilot:{&Captain,&Guest})
        {
            Pilot->Kit.Shield(100);
            Pilot->ForceNetUpdate();
        }
        T.Step=Fight;
        return;
    }
    if(T.Step==Fight)
    {
        if(R.Leg!=5 || R.Stage!=VM::Fight || G.RedlineRevision<3 || !C.Barrier || !G.Barrier) return;
        if(!Purchased(C,T.First,2) || !Purchased(G,T.Second,3) || C.Barrier!=75 || G.Barrier!=25)
            return Fail(TEXT("independent shield caps"));
        if(!Host)
        {
            Guest.Act(VMRedlineShop::Action,VMRedlineShop::Code(R,G,VMRedlineShop::Toggle),FVector::ForwardVector);
            Guest.Stance(false,true);
        }
        else
        {
            if(!Guest.Scoped) return;
            for(auto* Pilot:{&Captain,&Guest})
            {
                Pilot->Guard=0;
                Pilot->Wound(50);
                Pilot->ForceNetUpdate();
            }
            if(Captain.RedlineAbsorbed-T.CaptainAbsorbed!=50 || Guest.RedlineAbsorbed-T.GuestAbsorbed!=25)
                return Fail(TEXT("absorbed damage"));
        }
        T.Step=Receipt;
        return;
    }
    // The guest takes 50 * 1.25 before shielding. HP retains the half point
    // while the expedition damage report records the nearest whole number.
    if(!G.DamageTaken || C.Barrier==75) return;
    if(!Purchased(C,T.First,2) || !Purchased(G,T.Second,3) || C.Barrier!=25 || G.Barrier ||
        C.DamageTaken || G.DamageTaken!=38 || C.HP!=100 || G.HP!=62.5f) return Fail(TEXT("combat toggle or injury"));
    UE_LOG(LogTemp,Display,TEXT("VM REDLINE PASS %s room=%d modules=%d/%d active=0/1 caps=75/25 hit=50 hp=100/62.5 combat=blocked"),
        Peer,R.Serial,C.Redline,G.Redline);
    T.Step=Done;
}
#endif
