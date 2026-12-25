#include "VMGame.h"
#if !UE_BUILD_SHIPPING
#include "VMCheckpoint.h"
#include "VMEconomy.h"

namespace VMExpeditionTest
{
// Enter at the depot exit. The route choice, two grants, gate interactions,
// wallet, save path and host/guest identities are the normal gameplay ones.
FVMKit Kit(bool Guest,int32 WorldsCleared)
{
    FVMKit K;
    K.Op=Guest?1:0;
    K.Gun=VM::Ops[K.Op].Gun;
    K.Power=VM::Ops[K.Op].Power;
    K.Blade=VM::Ops[K.Op].Blade;
    K.Mod=Guest?3:1;
    K.Tier=Guest?2:1;
    K.Path=Guest?1:0;
    K.Rank=1;
    K.Relics=Guest?4:32;
    K.Awakened=Guest?3:6;
    K.HP=K.MaxHP();
    K.Ammo=K.MaxAmmo();
    K.Money=Guest?73:101;
    for(int32 World=0;World<WorldsCleared;World++)
    {
        FVMRun Room;
        Room.World=World;
        Room.Seed=481537;
        Room.VisitVersion=FVMRun::CurrentVisit;
        Room.Itinerary=VMTravel::Roll(Room.Seed);
        Room.Leg=5;
        Room.Route=World%3;
        Room.ChoiceBits=(2<<2)|((Room.Route+1)<<8);
        K.Money+=VMEconomy::ClearPay(Room);
        Room.Leg=6;
        Room.Route=3;
        K.Money+=VMEconomy::ClearPay(Room);
    }
    return K;
}

bool Matches(const FVMKit& Actual,bool Guest,int32 World)
{
    const auto Expected=Kit(Guest,World);
    return FVMKit::StaticStruct()->CompareScriptStruct(&Expected,&Actual,0);
}

void Gather(AVMPilot* Pilot)
{
    const double Offset=Pilot->IsLocallyControlled()?-64:64;
    const auto Target=Pilot->State->Level.Stations[2]+FVector(-130,Offset,94);
    Pilot->SetActorLocation(Target,false,nullptr,ETeleportType::TeleportPhysics);
    Pilot->ForceNetUpdate();
}

struct FSession
{
    FString Phase;
    int32 Gate=-1,Acknowledged=-1,BeforeWipe=-1;
    bool Ready=false,Done=false;
    void Fail(const TCHAR* Why)
    {
        Done=true;
        UE_LOG(LogTemp,Error,TEXT("VM EXPEDITION FAIL %s %s"),*Phase,Why);
        FPlatformMisc::RequestExitWithStatus(false,2);
    }
    void Pass(const FVMRun& R,bool Host)
    {
        Done=true;
        UE_LOG(LogTemp,Display,TEXT("VM EXPEDITION PASS %s %s world=%d points=%d stake=%d banked=%d lost=%d"),
            *Phase,Host?TEXT("host"):TEXT("guest"),R.World,R.Points,R.Stake,R.Settled,R.Forfeit);
        if(!Host) FPlatformMisc::RequestExitWithStatus(false,0);
    }
    bool Initialize(bool Host)
    {
        FString Bind,UserDir,Suffix;
        FGuid Guid;
        const auto* Args=FCommandLine::Get();
        if(!FParse::Value(Args,TEXT("VMPhase="),Phase) ||
            (Phase!=TEXT("push") && Phase!=TEXT("wipe") && Phase!=TEXT("extract")) ||
            !FParse::Value(Args,TEXT("multihome="),Bind) || Bind!=TEXT("127.0.0.1") ||
            !FParse::Value(Args,TEXT("UserDir="),UserDir) || UserDir.IsEmpty() ||
            !FParse::Value(Args,TEXT("saveddirsuffix="),Suffix) ||
            !FGuid::ParseExact(Suffix,EGuidFormats::Digits,Guid) || !Guid.IsValid() ||
            VM::NetCheck() || FParse::Param(Args,TEXT("VMVerify")))
        {
            Fail(TEXT("use TestExpedition.ps1 with isolated saves"));
            return false;
        }
        UE_LOG(LogTemp,Display,TEXT("VM EXPEDITION READY %s %s"),*Phase,Host?TEXT("host"):TEXT("guest"));
        return true;
    }
    bool AtFourthStop(const FVMRun& R) const
    {
        return R.Stage==VM::Fight && R.World==3 && R.Leg==1 && R.Seed==481537 && R.Stake==15 &&
            R.Itinerary==VMTravel::Roll(481537) && R.Destination()==4 &&
            R.Pushes==3 && R.Furthest==3 && R.ClearMask==7 && R.CanResume && R.SavedCount==2;
    }
    void Client(AVMState* S,AVMPilot* Guest)
    {
        const auto& R=S->Run;
        if(Guest->LastRoom!=R.Serial || Guest->LastStage!=R.Stage) return;
        if(R.Stage==VM::Gate && R.Departure() && R.World!=Gate && Guest->Near(2))
        {
            Gate=R.World;
            Guest->Notice.Reset();
            Guest->Act(6,2,FVector::ForwardVector);
        }
        // Acknowledge only after the host rejects this specific request.
        if(R.Stage==VM::Gate && Gate==R.World && Acknowledged!=Gate &&
            Guest->Notice.Contains(TEXT("host chooses")))
        {
            Acknowledged=Gate;
            Guest->Stance(false,true);
            UE_LOG(LogTemp,Display,TEXT("VM EXPEDITION GUEST REQUEST world=%d"),R.World);
        }
        if(AtFourthStop(R) && Matches(Guest->Kit,true,3))
        {
            if(Phase==TEXT("push")) return Pass(R,false);
            if(Phase==TEXT("wipe") && BeforeWipe<0)
            {
                BeforeWipe=R.Points;
                Guest->Stance(false,true);
            }
        }
        if(R.CanResume || R.Stake || R.Furthest!=3 || R.ClearMask!=7) return;
        if(Phase==TEXT("wipe") && R.Stage==VM::Lost && BeforeWipe>=0 &&
            R.Points==BeforeWipe+7 && R.Settled==7 && R.Forfeit==8) Pass(R,false);
        if(Phase==TEXT("extract") && R.Stage==VM::Extracted && R.World==1 &&
            R.Settled==8 && R.Forfeit==0) Pass(R,false);
    }
    bool Disk(const FVMRun& R,bool Active) const
    {
        FString Notice;
        const auto* Save=VMCheckpoint::Load(Notice);
        if(!Save || !Notice.IsEmpty()) return false;
        const auto& A=Save->Account;
        if(A.CanResume!=Active || A.Furthest!=3 || A.ClearMask!=7 || A.Points!=R.Points || A.Stake!=R.Stake)
            return false;
        if(!Active) return true;
        if(Save->Crew.Num()!=2 || Save->Kits.Num()!=2 || !AtFourthStop(Save->Checkpoint)) return false;
        for(int32 I=0;I<2;I++)
            if(!Matches(Save->Kits[I],Save->Crew[I]!=TEXT("Captain"),3)) return false;
        return true;
    }
    void ClearRoom(AVMState* S,AVMPilot* Host,AVMPilot* Guest)
    {
        auto& R=S->Run;
        const int32 First=R.FinalBoss() && !(R.ClearMask&(1<<R.World))?FVMRun::FirstClearPoints:0;
        const int32 Was=R.Points;
        R.Countdown=0;
        S->Pending=R.Remaining=0;
        S->Grant();
        if(R.Stage!=VM::Reward || R.Points!=Was+First ||
            (R.FinalBoss() && (!(R.ClearMask&(1<<R.World)) || R.Furthest<=R.World)))
            return Fail(TEXT("first-clear points or immediate world unlock"));
        // Keep fixture loadouts deterministic across varying cache cards.
        Host->Kit.Claimed=Guest->Kit.Claimed=true;
    }
    void Server(AVMState* S,AVMPilot* Host,AVMPilot* Guest)
    {
        auto& R=S->Run;
        if(!Ready)
        {
            const bool New=Phase==TEXT("push");
            const bool Resume=Phase==TEXT("wipe");
            if(R.Stage!=VM::Base || R.Furthest!=(New?2:3) || R.ClearMask!=(New?0:7) ||
                R.CanResume!=Resume || (!New && !Disk(R,Resume)))
                return Fail(TEXT("initial account or resumed save"));
            S->Launch(0,Resume);
            if(R.Stage!=VM::Fight || R.World!=(Resume?3:0) || R.Leg!=1 || R.Seed!=481537 || R.Itinerary!=VMTravel::Roll(481537))
                return Fail(TEXT("launch destination"));
            if(!Resume)
            {
                if(R.Pushes || R.Stake || Guest->Kit.Relics || Host->Kit.Relics) return Fail(TEXT("fresh kit"));
                Host->Kit=Kit(false,0);
                Guest->Kit=Kit(true,0);
            }
            Ready=true;
        }
        if(Phase==TEXT("wipe"))
        {
            if(BeforeWipe<0)
            {
                if(!AtFourthStop(R) || !Matches(Host->Kit,false,3) || !Matches(Guest->Kit,true,3))
                    return Fail(TEXT("resumed profiles or stake"));
                R.Countdown=90;
                if(!Guest->Scoped) return;
                BeforeWipe=R.Points;
                Host->Kit.HP=Guest->Kit.HP=0;
                return;
            }
            if(R.Stage!=VM::Lost || R.Stake || R.Points!=BeforeWipe+7 ||
                R.Settled!=7 || R.Forfeit!=8 || !Disk(R,false))
                return Fail(TEXT("wipe settlement"));
            return Pass(R,true);
        }
        if(R.Stage==VM::Fight && R.Leg==1)
        {
            if(!R.ShortVisit()) return Fail(TEXT("expected six-room visit"));
            R.ChoiceBits=2<<2;
            S->SetRoom(4,4,false);
            S->Pending=R.Remaining=0;
            R.Stage=VM::Gate;
            Gather(Host);
            Gather(Guest);
            Host->Menu(VM::RouteMap);
            if(Host->Count()!=3 || Host->RoutePreviews.Num()!=3) return Fail(TEXT("depot exit choices"));
            Host->Choose(R.World%3);
            if(R.Leg!=5 || R.Stage!=VM::Fight || R.Route!=R.World%3)
                return Fail(TEXT("missing assault choice"));
            return ClearRoom(S,Host,Guest);
        }
        if(R.Stage!=VM::Gate) return Fail(TEXT("expected gate"));
        if(R.Leg==5)
        {
            Gather(Host);
            Gather(Guest);
            Host->Menu(VM::RouteMap);
            if(Host->Count()!=1 || Host->RoutePreviews.Num()!=1) return Fail(TEXT("locked final boss chart"));
            Guest->Act(6,2,FVector::ForwardVector);
            if(R.Leg!=5 || R.Stage!=VM::Gate) return Fail(TEXT("guest advanced the chart"));
            Host->Choose(0);
            if(R.Leg!=6 || R.Stage!=VM::Fight || !R.FinalBoss() || R.Route!=3 || R.Danger()!=R.World%3)
                return Fail(TEXT("final boss difficulty changed"));
            UE_LOG(LogTemp,Display,TEXT("VM EXPEDITION FINAL world=%d leg=%d danger=%d"),R.World,R.Leg,R.Danger());
            return ClearRoom(S,Host,Guest);
        }
        if(!R.Departure()) return Fail(TEXT("wrong gate"));
        if(Gate!=R.World)
        {
            Gate=R.World;
            Gather(Host);
            Guest->SetActorLocation(S->Level.Start+FVector(0,0,94));
            Host->Act(6,2,FVector::ForwardVector);
            if(R.Stage!=VM::Gate || Host->Screen==VM::Departure || !Host->Notice.Contains(TEXT("Gather")))
                return Fail(TEXT("host bypassed gathering"));
            Gather(Guest);
            S->ForceNetUpdate();
            return;
        }
        if(!Guest->Scoped) return;
        if(!Host->Near(2) || !Guest->Near(2) || Host->Screen==VM::Departure)
            return Fail(TEXT("guest request changed the host choice"));
        Host->Act(6,2,FVector::ForwardVector);
        if(Host->Screen!=VM::Departure || Host->Selected!=0 || Host->Count()!=2)
            return Fail(TEXT("departure options"));
        // A guest stepping away during review must prevent committing the choice.
        Guest->SetActorLocation(S->Level.Start+FVector(0,0,94));
        Host->Choose(1);
        if(R.Stage!=VM::Gate || R.World!=Gate || Host->Screen==VM::Departure)
            return Fail(TEXT("gathering not rechecked"));
        Gather(Guest);
        Host->Act(6,2,FVector::ForwardVector);
        if(Host->Screen!=VM::Departure) return Fail(TEXT("reopen departure"));
        const int32 Points=R.Points;
        if(Phase==TEXT("extract") && R.World==1)
        {
            Host->Choose(0);
            if(R.Stage!=VM::Extracted || R.CanResume || R.Stake || R.Points!=Points+8 ||
                R.Settled!=8 || R.Forfeit || !Disk(R,false))
                return Fail(TEXT("extraction settlement"));
            return Pass(R,true);
        }
        Host->Choose(1);
        const int32 World=Gate+1;
        if(R.Stage!=VM::Fight || R.World!=World || R.Leg!=1 || R.Pushes!=World ||
            R.Stake!=World*(World+2) || R.Points!=Points || !R.CanResume ||
            !Matches(Host->Kit,false,World) || !Matches(Guest->Kit,true,World))
            return Fail(TEXT("push kit or stake"));
        UE_LOG(LogTemp,Display,TEXT("VM EXPEDITION PUSH world=%d stake=%d host=%d guest=%d"),
            R.World,R.Stake,Host->Kit.Money,Guest->Kit.Money);
        if(World==3)
        {
            R.Countdown=90;
            if(!AtFourthStop(R) || !Disk(R,true)) return Fail(TEXT("saved push"));
            Pass(R,true);
        }
    }
};
}

void VMExpeditionCheck(AVMState* S)
{
    static VMExpeditionTest::FSession Check;
    if(S->GetNetMode()!=NM_ListenServer && S->GetNetMode()!=NM_Client) return;
    const bool Host=S->HasAuthority();
    const auto Players=S->Team();
    if(Check.Done)
    {
        if(Host && Players.Num()==1) FPlatformMisc::RequestExitWithStatus(false,0);
        return;
    }
    for(auto* P:Players) if(P->IsLocallyControlled() && P->State && P->SawTitle && P->GetController())
    {
        P->Auto=true;
        if(Check.Phase.IsEmpty() && !Check.Initialize(Host)) return;
        if(!Host) Check.Client(S,P);
        else if(Players.Num()==2)
        {
            auto* Guest=Players[0]==P?Players[1]:Players[0];
            if(Guest->State && !Guest->Participant.IsEmpty() && !P->Participant.IsEmpty()) Check.Server(S,P,Guest);
        }
        return;
    }
}
#endif
