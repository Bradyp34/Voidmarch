#include "VMGame.h"
#include "VMArchive.h"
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
        R.Points=VM::Price(4,0)+VM::Price(0,0)+VM::Price(1,0);
        R.Mastery=R.Tactics=1;
        R.TraitMastery=R.Passives=1;
        Local->SetActorLocation(S->Level.Stations[2]+FVector(-147,0,92));
        Local->Act(10+VM::Archive,0,FVector::ForwardVector);
        Local->Act(10+VM::Archive,100,FVector::ForwardVector);
        Local->Act(10+VM::Archive,400,FVector::ForwardVector);
        // A remote pilot cannot use the host's owned operator, gun, active
        // or passive, even with a request constructed outside the menu.
        auto Move=[&](int Station)
        {
            Remote->SetActorLocation(S->Level.Stations[Station]+FVector(-147,0,92),false,nullptr,ETeleportType::TeleportPhysics);
        };
        Move(0);
        Remote->Act(10+VM::Roster,2,FVector::ForwardVector);
        Remote->Act(10+VM::Roster,105,FVector::ForwardVector);
        Move(1);
        Remote->Act(10+VM::Bench,1,FVector::ForwardVector);
        Remote->Act(10+VM::Bench,301,FVector::ForwardVector);
        Remote->Act(10+VM::Bench,401,FVector::ForwardVector);
        if(Remote->Kit.Op || Remote->Kit.Gun || Remote->Kit.Alt || Remote->Kit.Trait || Remote->Kit.Coat)
        {
            UE_LOG(LogTemp,Error,TEXT("VM PERSONAL FAIL shared loadout"));
            return;
        }
        Remote->Progress().Points=VM::Price(4,1)+VM::Price(1,1)+VM::Price(0,1);
        Remote->SyncArchive();
        Move(2);
        Step=Equipped;
    }
    auto& Access=Local->Progress();
    if(!Host && !Returning && Step==Prepare && Access.Points>0 && Local->Near(2))
    {
        Local->Menu(VM::Archive);
        Local->Panel=0; Local->Choose(1);
        Local->Panel=1; Local->Choose(1);
        Local->Panel=4; Local->Choose(1);
        Step=Equipped;
    }
    if(!Host && (!Access.OwnsFinish(2) || !Access.GunAllowed(2) || !Access.HasUnlock(0,1))) return;
    if(Access.OwnsFinish(Host?2:1) || Access.GunAllowed(Host?2:1) || Access.HasUnlock(0,Host?1:0) ||
       (!Host && (Access.Passives || Access.Tactics)) || Access.Points) return;
    if(Local->Kit.Coat!=(Host?1:2) || Remote->Kit.Coat!=(Host?2:1) ||
        Remote->Body.DisplayedFinish()!=Remote->Kit.Coat || R.OwnsFinish(3)) return;
    const TCHAR* Role=Host?TEXT("host"):TEXT("guest");
    if(Step==Equipped)
    {
        if(Host)
        {
            // Model a guest completing both Mender feats at a Hard boss
            // with no new secret, reward claim or checkpoint before leaving.
            TGuardValue<FVMRun> Fight(R,FVMRun(R));
            TGuardValue<FVMKit> Mender(Remote->Kit,FVMKit(Remote->Kit));
            R.Stage=VM::Fight; R.World=0; R.Leg=6; R.Route=3;
            R.VisitVersion=FVMRun::CurrentVisit; R.Itinerary=VMTravel::Roll(R.Seed); R.ChoiceBits=3<<8;
            Remote->Kit.Op=1;
            Remote->Kit.Frags=Remote->Kit.TraitFeats=20;
            Remote->Kit.SkillFeats=7;
            VMArchive::OnClear(*S);
            Remote->Scoped=true;
        }
        else if(!Local->Scoped || Access.Mastery!=2 || Access.TraitMastery!=2 || Access.Secrets) return;
        UE_LOG(LogTemp,Display,TEXT("VM FINISH PASS %s equipped host=1 guest=2"),Role);
        Step=Disconnect;
        if(!Host) FPlatformMisc::RequestExitWithStatus(false,0);
        return;
    }
    if(!Host && Returning && Step==Prepare)
    {
        if(R.Stage!=VM::Base) return;
        if(!Local->LocalArchive || Local->LocalArchive->Account.CanResume) return;
        if(Access.Mastery!=2 || Access.TraitMastery!=2 || Access.Secrets) return;
        UE_LOG(LogTemp,Display,TEXT("VM PERSONAL PASS guest reloaded operator, gun, finish and both Mender proofs before cache claim"));
        Local->Stance(false,true);
        Step=Wipe;
    }
    if(Host && Step==Rejoin && Remote->Scoped && Remote->Participant==Original)
    {
        const auto& Guest=Remote->Progress();
        if(!Guest.HasUnlock(0,1) || !Guest.GunAllowed(2) || Guest.GunAllowed(1) ||
           Guest.Tactics || Guest.Passives || Guest.Points || R.Points ||
           Guest.Mastery!=2 || Guest.TraitMastery!=2 || R.Mastery!=1 || R.TraitMastery!=1) return;
        UE_LOG(LogTemp,Display,TEXT("VM PERSONAL PASS host rejected shared equipment and retained separate balances"));
        S->Launch(0,false);
        if(R.Stage!=VM::Fight) return;
        // Exercise the same damage attribution, overkill clamp and down path
        // as a live fight. Reinforcements award no gear or salvage.
        auto Kill=[&](AVMPilot& Pilot,EVMSource Source,int32 HP)
        {
            TGuardValue<EVMSource> Credit(Pilot.DamageSource,Source);
            auto& Target=S->Foes.AddDefaulted_GetRef();
            Target.Pos=Pilot.GetActorLocation();
            Target.HP=Target.MaxHP=HP;
            Target.Reinforcement=1;
            ++R.Remaining;
            S->DamageFoe(S->Foes.Num()-1,1000,VM::Kinetic,&Pilot);
            S->Foes.Pop(EAllowShrinking::No);
        };
        Kill(*Local,EVMSource::Gun,41);
        Kill(*Remote,EVMSource::Melee,29);
        Kill(*Remote,EVMSource::Melee,44);
        Local->Guard=Remote->Guard=0;
        Local->Kit.HP=43;
        Remote->Kit.HP=67;
        Local->Wound(1000,FVMThreat::Junction());
        Remote->Wound(1000,FVMThreat::Enemy(R,FVMFoe{}));
        Step=Wipe;
    }
    if(Step!=Wipe || R.Stage!=VM::Lost || R.CanResume || S->History.Num()!=1) return;
    const auto& Entry=S->History[0];
    if(Entry.Loadouts.Num()!=2 || !Entry.Summary.Contains(TEXT("Lost")) ||
        !Entry.Loadouts[0].Suit.Contains(VM::Coats[1]) || !Entry.Loadouts[1].Suit.Contains(VM::Coats[2])) return;
    // History and the two pawns arrive on separate actor channels. First
    // observe both downed kits, so an unseen host cannot pass the privacy check.
    const AVMPilot& Captain=Host?*Local:*Remote;
    const AVMPilot& Guest=Host?*Remote:*Local;
    if(Captain.Kit.Downs!=1 || Guest.Kit.Downs!=1 || Local->LastStand.IsEmpty()) return;
    const FVMThreat HostHit=FVMThreat::Junction(),GuestHit=FVMThreat::Enemy(R,FVMFoe{});
    auto Matches=[](const AVMPilot& Pilot,const FVMThreat& Expected,int32 HP)
    {
        if(Pilot.LastStand.Num()!=1) return false;
        const auto& Hit=Pilot.LastStand[0];
        return Hit.Down && !Hit.Saved && Hit.Damage==HP && Hit.Source==Expected.Source &&
            Hit.Move==Expected.Move && Hit.Advice==Expected.Advice && !Hit.Advice.IsEmpty();
    };
    const auto& A=Captain.Kit;
    const auto& B=Guest.Kit;
    const bool Stats=R.Kills==3 && A.HP==0 && B.HP==0 && A.Frags==1 && B.Frags==2 &&
        A.DamageDone==41 && A.Output.Gun==41 && B.DamageDone==73 && B.Output.Melee==73 &&
        A.DamageTaken==43 && B.DamageTaken==67 && Entry.CrewTaken==110;
    const bool Shared=Entry.Loadouts[0].Highlight.Contains(A.Output.Highlight(A.DamageDone)) &&
        Entry.Loadouts[1].Highlight.Contains(B.Output.Highlight(B.DamageDone)) &&
        Entry.Loadouts[0].Highlight.Contains(HostHit.Source) && Entry.Loadouts[1].Highlight.Contains(GuestHit.Source);
    // The authority retains both reports. The guest receives only its own.
    const bool Private=Matches(Guest,GuestHit,67) &&
        (Host?Matches(Captain,HostHit,43):Captain.LastStand.IsEmpty());
    if(!Stats || !Shared || !Private)
    {
        UE_LOG(LogTemp,Error,TEXT("VM FINISH FAIL %s report stats=%d history=%d privacy=%d captainHits=%d guestHits=%d"),
            Role,int(Stats),int(Shared),int(Private),Captain.LastStand.Num(),Guest.LastStand.Num());
        FPlatformMisc::RequestExitWithStatus(false,3);
        return;
    }
    UE_LOG(LogTemp,Display,TEXT("VM FINISH PASS %s personal damage and owner-only down report"),Role);
    UE_LOG(LogTemp,Display,TEXT("VM FINISH PASS %s rejoined host=1 guest=2 wipe=2"),Role);
    Step=Done;
    if(!Host) FPlatformMisc::RequestExitWithStatus(false,0);
}
#endif
