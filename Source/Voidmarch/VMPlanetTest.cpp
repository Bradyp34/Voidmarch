#include "VMGame.h"
#if !UE_BUILD_SHIPPING
#include "Engine/Engine.h"
#include "VMArena.h"
#include "VMBuild.h"
#include "VMObjective.h"
#include "VMReward.h"

// Disposable worlds only (-VMPlanetTest -VMNetCheck). A guest acknowledges each
// observed milestone with one reliable ADS press. The host releases it before
// advancing, so a slow replica never misses a checkpoint or a short encounter.
// No test-only RPC or client permission is added to a normal game.
void VMPlanetTest(AVMState* S,float Dt)
{
    enum ECheck { Blocked, Restored, Wiped, Objective, CachePick, First, Depot, Hunt, Final, Extract };
    static const TCHAR* Names[]={TEXT("blocked"),TEXT("restored"),TEXT("wiped"),TEXT("objective"),
        TEXT("cache"),TEXT("boss3"),TEXT("depot4"),TEXT("hunt5"),TEXT("boss6"),TEXT("extracted")};
    static_assert(UE_ARRAY_COUNT(Names)==Extract+1);
    struct FProgress
    {
        TWeakObjectPtr<AVMState> State;
        int32 World=0,Step=Blocked,Room=0,Layout=0,LastSerial=INDEX_NONE;
        float Wait=0;
        bool Ready=false;
        bool Requested=false;
        FVMKit Expected,GuestKit;
    };
    static FProgress T;
    if(T.State.Get()!=S){ T=FProgress(); T.State=S; }
    static const bool Solo=FParse::Param(FCommandLine::Get(),TEXT("VMPlanetSolo"));
    const bool Host=S->HasAuthority();
    const TCHAR* Role=Solo?TEXT("solo"):Host?TEXT("host"):TEXT("guest");
    T.Wait+=Dt;
    if(T.World==6)
    {
        if(T.Wait>(Host && !Solo?4.f:1.f)) FPlatformMisc::RequestExitWithStatus(false,0);
        return;
    }
    auto& R=S->Run;
    // This replay can load dozens of arenas before UE's first timed
    // collection. Retire discarded rooms on both peers between loads.
    if(T.LastSerial!=R.Serial)
    {
        T.LastSerial=R.Serial;
        GEngine->ForceGarbageCollection(true);
    }
    auto Fail=[&](const TCHAR* Why){
        UE_LOG(LogTemp,Error,TEXT("VM PLANET FAIL %s %s world=%d check=%s leg=%d stage=%d remaining=%d charge=%.2f"),
            Role,Why,T.World,Names[T.Step],R.Leg,R.Stage,R.Remaining,R.Charge);
        FPlatformMisc::RequestExitWithStatus(false,1);
    };
    auto Crew=S->Team();
    AVMPilot* Local=nullptr;
    AVMPilot* Remote=nullptr;
    for(auto* P:Crew)
    {
        if(Host) P->Guard=60;
        if(P->IsLocallyControlled() && P->GetController()){Local=P; P->Auto=true;}
        else Remote=P;
    }
    if(!Local || !Local->State || Crew.Num()!=(Solo?1:2) || (!Solo && !Remote) ||
        (Host && !Solo && (Remote->Participant.IsEmpty() || !Remote->State)))
    {
        // Initial guest startup has a separate process timeout in TestPlanets.ps1.
        if(T.World==0 && R.Stage==VM::Base) T.Wait=0;
        else if(T.Wait>30) Fail(TEXT("missing pilot"));
        return;
    }
    if(T.Wait>30){Fail(TEXT("timeout"));return;}

    // Use a real Earth launch, then isolate one planet's Easy objective.
    // The full campaign fixture covers the intervening ship decisions.
    auto Launch=[&](){
        if(R.Stage!=VM::Base) S->EnterBase();
        S->Launch(0,false);
        if(R.Stage!=VM::Fight || R.World!=0 || R.Leg!=1 || R.Furthest<T.World){Fail(TEXT("launch"));return;}
        R.World=T.World;
        R.ChoiceBits=1<<2; // Easy at the first exit, carried through room 4.
        S->SetRoom(2,0);
    };
    if(Host && R.Stage==VM::Base && T.Step==Blocked){Launch();return;}
    if(R.World!=T.World) return;
    if(!R.Branched() || R.Itinerary!=VMTravel::Roll(R.Seed) || !VMTravel::Valid(R.Itinerary))
    { Fail(TEXT("route differs from host seed")); return; }
    const bool WaitingBoss=(T.Step==First && R.Leg==3) || (T.Step==Final && R.Leg==6);
    if(Host && R.Stage==VM::Fight && T.Step!=Restored && T.Step!=Wiped)
    {
        // Keep real spawning, damage, wave accounting and grants. Skip downtime
        // and ordinary gunplay. Keep each boss alive until both peers see its cast.
        R.Countdown=0;
        R.WaveBand=3;
        if(S->Pending>0) S->WaveClock=0;
        for(int32 I=0;I<S->Foes.Num();++I)
        {
            if(WaitingBoss && S->Foes[I].Boss) S->Foes[I].Arrival=1;
            else S->DamageFoe(I,100000,VM::Kinetic,nullptr);
        }
        if(T.Step==Objective && R.Leg==2 && R.Remaining==0)
            VMObjective::DriveTest(S,Local);
    }
    if(Host && T.Step==Blocked && (R.Stage!=VM::Fight || !R.Hold() || R.Charge>=1))
    {Fail(TEXT("premature objective clear"));return;}

    // The previous milestone confirms a real objective clear to both peers.
    // Alternate which pilot opens the bonus page. Both take the same index
    // so ignoring the page or applying both requests changes the expected kit.
    if(T.Step==CachePick && !T.Requested)
    {
        if(!R.BonusCache() || R.BonusTime!=0) return Fail(TEXT("missing earned bonus"));
        const int Slot=T.World%3;
        const bool Extra=bool(T.World%2)==Host;
        if(Host)
        {
            for(int I=0;I<Crew.Num();++I)
            {
                auto* P=Crew[I];
                P->SetActorLocation(S->Level.Stations[0]+FVector(-115,I*96,94),false,nullptr,ETeleportType::TeleportPhysics);
                if(!P->Near(0) || P->Kit.Claimed) return Fail(TEXT("cache staging"));
            }
        }
        else if(!Remote->Kit.Claimed) return; // Wait for the host's independent pick.
        auto Predict=[&](AVMPilot* P,bool Bonus,FVMKit& Out)
        {
            const auto View=P->ViewRun();
            Out=P->Kit;
            const auto Base=VMReward::Deal(View,Out);
            const auto Other=VMReward::BonusHand(View,Out);
            if(Out.Claimed || Base[Slot]==Other[Slot] || !VMReward::Apply(Bonus?Other[Slot]:Base[Slot],Out))
                return false;
            int Seen=INDEX_NONE;
            for(const auto& Card:Base) if(Card.Kind==VMReward::EKind::Surge) Seen=Card.Id;
            VMBuild::Earn(View,Out,Seen);
            Out.Claimed=true;
            Out.Ammo=Out.MaxAmmo();
            return Out.Insights==P->Kit.Insights+R.InsightPay();
        };
        if(!Predict(Local,Extra,T.Expected) || (Host && Remote && !Predict(Remote,!Extra,T.GuestKit)))
            return Fail(TEXT("invalid cache hand"));
        auto Request=[&](bool Bonus){
            Local->Act(Bonus?97:10+VM::Loot,Bonus?4*R.Serial+Slot:Slot,FVector::ForwardVector);
        };
        Local->Act(97,4*(R.Serial-1)+(Slot+1)%3,FVector::ForwardVector);
        Request(Extra);
        Request(!Extra);
        T.Requested=true;
        if(Host && (!Local->Kit.Claimed || (Remote && Remote->Kit.Claimed)))
            return Fail(TEXT("personal claim leaked"));
        return;
    }

    // After a confirmed clear, take a real card and gather at the middle gate.
    // Wait for both peers to observe the depot and hunt before claiming.
    const bool WaitingReward=(T.Step==Depot && R.Leg==4) || (T.Step==Hunt && R.Leg==5);
    if(Host && T.Step>=First && !WaitingReward && (R.Stage==VM::Reward || R.Stage==VM::Gate))
    {
        const bool Reward=R.Stage==VM::Reward;
        for(int32 I=0;I<Crew.Num();++I)
        {
            auto* P=Crew[I];
            P->SetActorLocation(S->Level.Stations[Reward?0:2]+FVector(-115,I*96,94),false,nullptr,ETeleportType::TeleportPhysics);
            if(Reward && !P->Kit.Claimed) P->Act(10+VM::Loot,0,FVector::ForwardVector);
        }
        if(!Reward)
        {
            // The middle exit commits to Medium for room 5 and its final boss.
            const bool Ship=R.Leg==6;
            Local->Act(6,2,FVector::ForwardVector);
            if(Ship)
            {
                if(Local->Screen!=VM::Departure || R.Stage!=VM::Gate){Fail(TEXT("ship decision"));return;}
                Local->Choose(0);
            }
        }
        return;
    }

    bool Reached=false;
    switch(T.Step)
    {
    case Blocked:
        Reached=R.Leg==2 && R.Hold() && R.Stage==VM::Fight && R.Remaining==0 && R.Charge<1;
        if(Reached){T.Room=R.Serial;T.Layout=R.Layout();}
        break;
    case Restored:
        Reached=R.Serial!=T.Room && R.Layout()==T.Layout && R.Leg==2 && R.Stage==VM::Fight &&
            R.CanResume && R.SavedCount==Crew.Num() && R.Remaining>0 && R.Kills==0 &&
            R.ObjectiveStep==0 && R.ObjectiveMask==0 && R.ObjectiveTime==0 && R.Charge==0 &&
            R.ObjectiveBonus==FVMRun::Waiting && R.BonusTime==0;
        break;
    case Wiped:
        Reached=R.Stage==VM::Lost && !R.CanResume && R.Leg==2;
        break;
    case Objective:
        Reached=R.Leg==2 && R.Stage==VM::Reward && R.Charge>=1 && R.Remaining==0;
        T.Requested=false;
        break;
    case CachePick:
        Reached=R.Leg==2 && R.Stage==VM::Gate && Local->Kit.Claimed && (!Remote || Remote->Kit.Claimed);
        if(Reached && (R.BonusCache() || !FVMKit::StaticStruct()->CompareScriptStruct(&T.Expected,&Local->Kit,0) ||
            (Host && Remote && !FVMKit::StaticStruct()->CompareScriptStruct(&T.GuestKit,&Remote->Kit,0))))
            return Fail(TEXT("wrong page, stale request or duplicate claim"));
        break;
    case Depot:
        Reached=WaitingReward && R.Cache() && R.Danger()==0 && R.Stage==VM::Reward && R.Remaining==0;
        break;
    case Hunt:
        Reached=WaitingReward && !R.Cache() && !R.Hold() && !R.Boss() && R.Danger()==1 &&
            R.Stage==VM::Reward && R.Remaining==0;
        break;
    case First: case Final:
        Reached=WaitingBoss && R.Boss() && R.Danger()==int(T.Step==Final) &&
            R.Stage==VM::Fight && R.ArenaTime>0 && R.ArenaCycle>0 && R.ArenaPhase==0 &&
            !R.ArenaPoint.ContainsNaN() && VMArena::WarningVisible(S) && !VMArena::Hint(S,Local).IsEmpty();
        break;
    case Extract:
        Reached=R.Leg==6 && R.Stage==VM::Extracted && R.Victories==T.World+1 &&
            R.NextWorld==0 && !R.CanResume && R.Furthest==FMath::Clamp(T.World+1,2,5) &&
            (R.Conquered&(1<<R.Destination())) && R.ClearMask==(1<<(T.World+1))-1 && R.Stake==0 && R.Settled==3 && R.Forfeit==0;
        break;
    }
    if(!T.Ready)
    {
        if(!Reached) return;
        T.Ready=true;
        if(Host){S->ForceNetUpdate();return;} // Require another simulation tick before continuing.
        Local->Stance(false,true);
    }
    if(Host && Remote && !Remote->Scoped) return;
    if(Host && Remote) Remote->Scoped=false;
    if(T.Step==CachePick)
        UE_LOG(LogTemp,Display,TEXT("VM PLANET CACHE %s world=%d bonus=%d slot=%d claims=1 insight=%d"),
            Role,T.World,int(bool(T.World%2)==Host),T.World%3,R.InsightPay());
    UE_LOG(LogTemp,Display,TEXT("VM PLANET CHECK %s world=%d check=%s layout=%d"),
        Role,T.World,Names[T.Step],R.Layout());
    if(Host)
    {
        if(T.Step==Blocked){S->EnterBase();S->Launch(0,true);}
        if(T.Step==Restored) for(auto* P:Crew) P->Kit.HP=0;
        if(T.Step==Wiped) Launch();
        if(T.Step==Extract && T.World<5) S->EnterBase();
        S->ForceNetUpdate();
    }
    T.Ready=false;
    T.Wait=0;
    if(++T.Step>Extract)
    {
        T.Step=Blocked;
        if(++T.World==6) UE_LOG(LogTemp,Display,TEXT("VM PLANET PASS %s worlds=6 checks=%d"),Role,6*int(UE_ARRAY_COUNT(Names)));
    }
}
#endif // !UE_BUILD_SHIPPING
