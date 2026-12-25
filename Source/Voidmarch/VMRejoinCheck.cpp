#include "VMGame.h"
#if !UE_BUILD_SHIPPING
#include "VMRejoin.h"

namespace VMRejoinTest
{
FVMKit Fixture(int32 Role)
{
    FVMKit K;
    K.Op=Role;
    K.Gun=VM::Ops[Role].Gun;
    K.Power=VM::Ops[Role].Power;
    K.Blade=VM::Ops[Role].Blade;
    K.Ammo=1+Role;
    K.Mod=K.Tier=1+Role;
    K.HP=58+7*Role;
    K.Money=80+15*Role;
    K.Relics=1<<Role;
    K.Awakened=Role+1;
    K.Path=Role%2;
    K.Rank=Role<2?2:3;
    K.Evolution=1+(Role%2);
    K.Claimed=true;
    return K;
}

bool Matches(const AVMPilot& P,int32 Role,bool Exact)
{
    const auto Kit=Fixture(Role);
    const float Elapsed=14+2*Role-P.Skill;
    // The game keeps ticking between the host check and client replication.
    // Check both offsets to distinguish coincidentally similar cooldowns.
    return FVMKit::StaticStruct()->CompareScriptStruct(&Kit,&P.Kit,0) &&
        Elapsed>=0 && Elapsed<=(Exact?0.f:4.f) &&
        FMath::IsNearlyEqual(P.Grenade,11.f+Role-Elapsed,.01f) &&
        FMath::IsNearlyEqual(P.Buff,8.f+3*Role-Elapsed,.01f);
}

bool Gate(const AVMState& S)
{
    const auto& R=S.Run;
    if(R.Stage!=VM::Gate || R.Leg!=4 || R.Route!=4 || R.World!=0 || R.Seed!=481537 || S.Drops.Num()!=1) return false;
    const auto& D=S.Drops[0];
    return D.ID==71 && D.Gun==3 && D.Mod==2 && D.Tier==2 && D.Ammo==7;
}

void Fail(const FString& Phase,const TCHAR* Why)
{
    UE_LOG(LogTemp,Error,TEXT("VM REJOIN FAIL %s %s"),*Phase,Why);
    FPlatformMisc::RequestExitWithStatus(false,2);
}
}

// Each process has one local player. Numbered roles identify isolated test
// directories only. The game still generates and matches its own profile IDs.
void VMRejoinCheck(AVMPilot* Local)
{
    using namespace VMRejoinTest;
    auto* S=Local->State.Get();
    const bool Host=Local->HasAuthority();
    if(S->GetNetMode()!=(Host?NM_ListenServer:NM_Client)) return;
    static FString Phase,Order;
    static int32 Role=INDEX_NONE;
    static bool Done=false;
    if(Role==INDEX_NONE)
    {
        const TCHAR* Args=FCommandLine::Get();
        FString Folder,Bind;
        if(!FParse::Value(Args,TEXT("VMPhase="),Phase) || !FParse::Value(Args,TEXT("VMOrder="),Order) ||
            !FParse::Value(Args,TEXT("UserDir="),Folder) || Folder.IsEmpty() ||
            !FParse::Value(Args,TEXT("multihome="),Bind) || Bind!=TEXT("127.0.0.1") ||
            !FParse::Value(Args,TEXT("VMRole="),Role) || Role<0 || Role>4 || Host!=(Role==0) ||
            Order.IsEmpty() || Order.Len()>3 || VM::NetCheck())
        {
            Fail(Phase,TEXT("expected isolated loopback profiles"));
            return;
        }
        Local->Auto=true;
        UE_LOG(LogTemp,Display,TEXT("VM REJOIN READY %s role=%d"),*Phase,Role);
    }
    if(Done)
    {
        if(Host && S->Team().Num()==1) FPlatformMisc::RequestExitWithStatus(false,0);
        return;
    }
    const bool Refuse=Phase==TEXT("new") || Phase==TEXT("excluded");
    const bool Cancel=Phase==TEXT("cancel");
    const bool Subset=Phase==TEXT("subset");
    const bool Seed=Phase==TEXT("seed");
    if(!Host)
    {
        if(Refuse || Cancel)
        {
            if(Local->Notice!=TEXT("Rejoin check complete") || S->Run.Stage!=VM::Base) return;
        }
        else if(Role>3 || !Gate(*S) || !Matches(*Local,Role,false)) return;
        UE_LOG(LogTemp,Display,TEXT("VM REJOIN PASS %s role=%d op=%d hp=%.0f relics=%d skill=%.2f"),
            *Phase,Role,Local->Kit.Op,Local->Kit.HP,Local->Kit.Relics,Local->Skill);
        Done=true;
        FPlatformMisc::RequestExitWithStatus(false,0);
        return;
    }
    static TArray<FString> Arrivals;
    const auto Players=S->Team();
    for(auto* P:Players)
    {
        if(P==Local || P->Participant.IsEmpty() || Arrivals.Contains(P->Participant)) continue;
        Arrivals.Add(P->Participant);
        UE_LOG(LogTemp,Display,TEXT("VM REJOIN ARRIVED %d"),Arrivals.Num());
    }
    if(Arrivals.Num()!=Order.Len() || Players.Num()!=Order.Len()+1 || Local->Participant.IsEmpty()) return;
    auto Expected=[&](const AVMPilot* P)
    {
        if(P==Local) return 0;
        const int32 Arrival=Arrivals.IndexOfByKey(P->Participant);
        return Arrival<0?INDEX_NONE:int32(Order[Arrival]-'0');
    };
    auto& R=S->Run;
    const int32 Saved=Phase==TEXT("excluded") || Phase==TEXT("survivors")?3:4;
    if(R.Stage!=VM::Base || (Seed?R.CanResume:(!R.CanResume || R.SavedCount!=Saved || S->Profile->Crew.Num()!=Saved)))
    {
        Fail(Phase,TEXT("wrong starting save"));
        return;
    }
    Local->SetActorLocation(S->Level.Stations[3]+FVector(-147,0,92),false,nullptr,ETeleportType::TeleportPhysics);
    Local->Menu(VM::Launch);
    if(!Local->Near(3)){Fail(Phase,TEXT("outside mission launch"));return;}
    const auto Before=S->Profile->Crew;
    Local->Choose(Seed?0:6);
    if(Seed)
    {
        if(R.Stage!=VM::Fight){Fail(Phase,TEXT("launch failed"));return;}
        S->SetRoom(4,4,false);
        R.Stage=VM::Gate;
        S->Pending=R.Remaining=0;
        R.Countdown=0;
        for(auto* P:Players)
        {
            const int32 I=Expected(P);
            if(I<0 || I>3){Fail(Phase,TEXT("unknown role"));return;}
            P->Kit=Fixture(I);
            P->Skill=14+2*I;
            P->Grenade=11+I;
            P->Buff=8+3*I;
        }
        FVMDrop D;
        D.Gun=3; D.Tier=2; D.Mod=2; D.Ammo=7;
        S->DropId=70;
        S->AddDrop(D,S->Level.Start);
        if(!S->Save(true)){Fail(Phase,TEXT("save failed"));return;}
    }
    if(Cancel || Subset)
    {
        if(Local->Screen!=VM::ReviewCrew || Local->Selected!=0 || R.Stage!=VM::Base ||
            S->Profile->Crew!=Before || Local->ReviewedSlots.Num()!=Players.Num())
        {
            Fail(Phase,TEXT("expected safe confirmation"));
            return;
        }
        Local->Choose(Cancel?0:1);
    }
    if(Cancel || Refuse)
    {
        if(R.Stage!=VM::Base || Local->Screen!=VM::Launch || S->Profile->Crew!=Before ||
            (Refuse && !Local->Notice.Contains(TEXT("profile ID changed"))))
        {
            Fail(Phase,TEXT("unexpected admission or missing refusal"));
            return;
        }
        for(auto* P:Players) if(P!=Local) P->Tell(TEXT("Rejoin check complete"),6);
    }
    else
    {
        if(!Gate(*S) || R.SavedCount!=Players.Num() || S->Profile->Crew.Num()!=Players.Num())
        {
            Fail(Phase,TEXT("gate, loot or roster mismatch"));
            return;
        }
        for(auto* P:Players)
        {
            const int32 I=Expected(P);
            if(I<0 || I>3 || !Matches(*P,I,true) || !S->Profile->Crew.Contains(P->Participant))
            {
                Fail(Phase,TEXT("identity, kit, HP, relics or cooldown mismatch"));
                return;
            }
            UE_LOG(LogTemp,Display,TEXT("VM REJOIN VERIFIED role=%d gun=%d hp=%.0f relics=%d timers=%.0f/%.0f/%.0f"),
                I,P->Kit.Gun,P->Kit.HP,P->Kit.Relics,P->Skill,P->Grenade,P->Buff);
            P->ForceNetUpdate();
        }
        S->ForceNetUpdate();
    }
    UE_LOG(LogTemp,Display,TEXT("VM REJOIN PASS %s role=0 saved=%d order=%s"),*Phase,R.SavedCount,*Order);
    Done=true;
}
#endif
