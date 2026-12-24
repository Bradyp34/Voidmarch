#include "VMGame.h"
#if !UE_BUILD_SHIPPING
#include "VMNav.h"
#include "VMObjective.h"
#include "VMReward.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

// Run regular combat on a disposable save. No teleporting, clock changes,
// spawned equipment, damage overrides or wave skips. Both local controllers
// have a real character, a separate wallet and independent cooldowns.
namespace VMCampaignInput { FVector Dodge(const AVMState*,FVector,FVector); }
namespace VMLedger
{
struct FDriver
{
    float Blocked=0;
    int32 BoughtAt=0;
    float Holding=0,Contested=0,Approaching=0;
    int32 OpeningShots=0,OpeningTaken=0,OpeningKill=0;
    int32 LastFight=INDEX_NONE,InitialPulses=0;
    void Enter(const AVMState& S,const AVMPilot& P)
    {
        if(LastFight==S.Run.Serial) return;
        LastFight=S.Run.Serial;
        OpeningShots=P.Kit.Shots;
        OpeningTaken=P.Kit.DamageTaken;
        OpeningKill=P.Kit.Frags;
        InitialPulses=P.TraitPulses;
        Holding=Contested=Approaching=0;
    }
    void Report(const AVMState& S,const AVMPilot& P)
    {
        if(LastFight!=S.Run.Serial) return;
        const auto& R=S.Run;
        const auto& K=P.Kit;
        UE_LOG(LogTemp,Display,TEXT("VM FIGHT world=%d stop=%d kill=%d shots=%d taken=%d hp=%.1f time=%.2f gear=%d level=%d pulses=%d trait=%d charge=%.3f steps=%d walk=%.2f hold=%.2f contested=%.2f down=%d"),
            R.World,R.Leg,K.Frags-OpeningKill,K.Shots-OpeningShots,K.DamageTaken-OpeningTaken,K.HP,S.FightAge,
            K.Gun,K.GunRoll.Level,P.TraitPulses-InitialPulses,K.Output.Trait,R.Charge,R.ObjectiveStep,
            Approaching,Holding,Contested,int(K.HP<=0));
        LastFight=INDEX_NONE;
    }
    void Walk(AVMState* S,AVMPilot* P,FVector Goal,float Dt)
    {
        const FVector Here=P->GetActorLocation();
        FVector Dir=(S->Waypoint(Here,Goal,57)-Here).GetSafeNormal2D();
        if(P->GetVelocity().Size2D()<30) Blocked+=Dt;
        else if(Blocked<.35f || Blocked>1.f) Blocked=0;
        else Blocked+=Dt;
        if(Blocked>.35f)
        {
            Dir=(Goal-Here).GetSafeNormal2D().RotateAngleAxis(72,FVector::UpVector);
            if(Blocked>1.f) Blocked=0;
        }
        P->AddMovementInput(Dir);
    }

    static void Aim(AVMPilot* P,FVector D,bool Scope,float Dt)
    {
        const auto Look=FMath::RInterpConstantTo(P->GetControlRotation(),D.Rotation(),Dt,540.f);
        P->GetController()->SetControlRotation(Look);
        P->WantsScope=Scope;
        P->Stance(false,Scope);
    }

    void Shoot(AVMPilot* P,FVector At,float Dt)
    {
        const FVector D=(At-P->Origin()).GetSafeNormal();
        Aim(P,D,true,Dt);
        if(P->Casting() || P->Reload>0 || P->Swing>0) return;
        if(!P->Kit.Ammo) P->Act(1,0,D);
        else if(P->FireTimer<=0 && P->Aim>=1 && (P->GetControlRotation().Vector()|D)>.99999)
            P->Act(0,0,P->GetControlRotation().Vector());
    }

    void Fight(AVMState* S,AVMPilot* P,int I,float Dt)
    {
        auto& R=S->Run;
        if(P->Kit.HP<=0 || R.Countdown>0) return;
        if(!R.WaveBand){P->AddMovementInput(FVector::ForwardVector);return;}
        auto& K=P->Kit;
        if(!P->Casting() && K.MaxHP()-K.HP>=40)
        {
            if(P->Grenade<=0) P->Act(3,0,FVector::ForwardVector);
            else if(P->Skill<=0) P->Act(4,0,FVector::ForwardVector);
        }
        const FVector Eye=P->Origin(),Here=P->GetActorLocation();
        // Keep the old behavior available for matched-seed diagnosis.
        // A solo player can look and shoot independently of movement.
        static const bool Legacy=FParse::Param(FCommandLine::Get(),TEXT("VMOriginalHolds"));
        const bool Earth=R.Hold() && R.Destination()==0 && R.Charge<1 && I==0;
        const auto Capture=Earth?VMObjective::Nodes(S):TArray<VMObjective::FNode>();
        const auto* Pad=Capture.FindByPredicate([](const VMObjective::FNode& N){return N.Active;});
        if(Pad)
        {
            if(FVector::Dist2D(Here,Pad->Pos)>Pad->Radius) Approaching+=Dt;
            else if(Pad->Tint==VM::Red) Contested+=Dt;
            else Holding+=Dt;
        }
        const FVMFoe* Nearest=nullptr;
        FVector Best=FVector::ZeroVector;
        double Value=DBL_MAX;
        for(int J=0;J<S->Foes.Num();++J)
        {
            const auto& F=S->Foes[J];
            if(F.HP<=0 || F.Arrival<1 || !S->Puppets.IsValidIndex(J) || !S->Puppets[J].Actor.IsValid()) continue;
            if(!Nearest || FVector::Dist2D(F.Pos,Here)<FVector::Dist2D(Nearest->Pos,Here)) Nearest=&F;
            const auto& Mesh=S->Puppets[J].Model;
            FVector Point=Mesh.WeakSpot();
            if(!S->Clear(Eye,Point)) Point=Mesh.Core();
            if(!S->Clear(Eye,Point)) continue;
            const bool Blocks=!Legacy && Pad && VMObjective::Contests(S,F,*Pad);
            const double Score=FVector::Dist2D(F.Pos,Here)-(F.Attack>0?5000:0)-(F.Type==2?750:0)-(Blocks?6500:0);
            if(Score<Value){Value=Score;Best=Point;}
        }
        if(!Legacy && Pad)
        {
            const FVector Evasion=VMCampaignInput::Dodge(S,Here,P->GetVelocity());
            if(!Evasion.IsNearlyZero()) P->AddMovementInput(Evasion);
            else if(FVector::Dist2D(Here,Pad->Pos)>Pad->Radius*.64) Walk(S,P,Pad->Pos,Dt);
            if(Value<DBL_MAX) Shoot(P,Best,Dt);
            else if(K.Ammo<K.MaxAmmo() && !P->Casting() && P->Reload<=0 && P->Swing<=0)
                P->Act(1,0,P->GetControlRotation().Vector());
            return;
        }
        if(!Nearest && R.WaveBand<3){Walk(S,P,S->Level.Stations[2],Dt);return;}
        if(R.Remaining>0 && (!R.Hold() || R.Charge>=1 || S->Pending>0 || I>0))
        {
            const FVector Move=VMCampaignInput::Dodge(S,Here,P->GetVelocity());
            if(!Move.IsNearlyZero()) P->AddMovementInput(Move);
            else if(Nearest && Value==DBL_MAX) Walk(S,P,Nearest->Pos,Dt);
            if(Value<DBL_MAX) Shoot(P,Best,Dt);
            return;
        }
        if(!R.Hold() || I>0) return;
        const auto Points=VMObjective::Nodes(S);
        for(const auto& N:Points)
        {
            if(!N.Active || !VMObjective::Relevant(P,N)) continue;
            const FVector C=VMObjective::Center(R,N);
            const double Distance=FVector::Dist2D(N.Pos,Here);
            if(VMObjective::Shootable(R) && VMObjective::InRange(P,N) && S->Clear(Eye,C))
                Shoot(P,C,Dt);
            else if(R.Destination()==3 && Distance<174 && S->Clear(Eye,C))
            {
                const FVector D=(C-Eye).GetSafeNormal();
                Aim(P,D,false,Dt);
                if((P->GetControlRotation().Vector()|D)>.99) P->Act(2,0,D);
            }
            else if(R.Destination()==7 && R.ObjectiveStep%2)
                Walk(S,P,S->Level.Stations[0],Dt);
            else
            {
                Aim(P,N.Pos-Here,false,Dt);
                if(R.Destination()==6 && Distance<155) P->Jump();
                else
                {
                    if(R.Destination()==6) P->StopJumping();
                    if(Distance>55) Walk(S,P,N.Pos,Dt);
                }
                if(R.Destination()>=6 && Value<DBL_MAX) Shoot(P,Best,Dt);
            }
            break;
        }
    }

    void Reward(AVMState* S,AVMPilot* P,int I,int Policy,float Dt)
    {
        if(P->Kit.Claimed) return;
        auto& K=P->Kit;
        if(Policy==1 && I==S->Run.Leg%S->Team().Num())
        {
            const auto* Box=S->Drops.FindByPredicate([](const FVMDrop& D){return D.Cost>0;});
            if(Box && K.Money>=Box->Cost)
            {
                if(FVector::Dist2D(P->GetActorLocation(),Box->Pos)<190 && S->Clear(P->Origin(),Box->Pos+FVector(0,0,52)))
                    P->Act(9,Box->ID,FVector::ForwardVector);
                else Walk(S,P,Box->Pos,Dt);
                return;
            }
        }
        if(!P->Near(0)){Walk(S,P,S->Level.Stations[0],Dt);return;}
        const auto Hand=VMReward::Deal(S->Run,K);
        int Slot=0,Value=-1;
        for(int J=0;J<3;++J)
        {
            using namespace VMReward;
            const auto& Card=Hand[J];
            int Weight=Card.Kind==EKind::Path?8:Card.Kind==EKind::Artifact?5:
                Card.Kind==EKind::Upgrade?(Card.Id==4 || Card.Id==3?6:3):0;
            // Use the guaranteed gun in room one for a paired Hard replay.
            if(Card.Kind==EKind::Gun && FParse::Param(FCommandLine::Get(),TEXT("VMTraitPilot")))
                Weight=S->Run.Leg==1?10:-1;
            if(Weight>Value){Slot=J;Value=Weight;}
        }
        P->Act(10+VM::Loot,Slot,FVector::ForwardVector);
    }

    void Gate(AVMState* S,AVMPilot* P,int Door,int Policy,float Dt)
    {
        if(S->Run.Cache() && BoughtAt!=S->Run.Serial)
        {
            if(!P->Near(0)){Walk(S,P,S->Level.Stations[0],Dt);return;}
            if(Policy!=2 || S->Run.World>=3)
            {
                for(int J=0;J<4;++J)
                {
                    const int Slot=P->Kit.Purchases%2?3:4;
                    if(P->Kit.Money<P->Kit.Price(Slot)) break;
                    P->Act(10+VM::Shop,Slot,FVector::ForwardVector);
                }
            }
            BoughtAt=S->Run.Serial;
        }
        if(!P->Near(Door)) Walk(S,P,S->Level.Stations[Door],Dt);
    }
};
}

void VMEconomyTest(AVMState* S,float Dt)
{
    static const bool Trial=FParse::Param(FCommandLine::Get(),TEXT("VMTraitPilot"));
    static const bool Squad=FParse::Param(FCommandLine::Get(),TEXT("VMDuo"));
    static const bool Hard=FParse::Param(FCommandLine::Get(),TEXT("VMHard"));
    static int32 Policy=0,Serial=-1,Last=0;
    static float Wait=0;
    static VMLedger::FDriver Pilots[2];
    static bool Added=false;
    auto Crew=S->Team();
    auto& R=S->Run;
    auto Quit=[&](bool Good){
        if(Trial && Crew.Num()==1)
        {
            auto* P=Crew[0];
            const auto& K=P->Kit;
            UE_LOG(LogTemp,Display,TEXT("VM TRAIT PILOT seed=%d gun=%d mod=%d tier=%d pulses=%d kills=%d taken=%d shots=%d seconds=%d damage=%d room=%d clear=%d"),
                R.Seed,K.Gun,K.Mod,K.Tier,P->TraitPulses,R.Kills,K.DamageTaken,K.Shots,R.Elapsed,K.DamageDone,R.Leg,int(R.Stage==VM::Extracted));
        }
        UE_LOG(LogTemp,Display,TEXT("VM ECONOMY END success=%d worlds=%d victory=%d"),int(Good),R.World+1,int(R.Stage==VM::Extracted));
        S->Test=false;
        FPlatformMisc::RequestExitWithStatus(false,Good?0:3);
    };
    if(S->GetNetMode()!=NM_Standalone || !S->Test || Dt<=0) {Quit(false);return;}
    if(Squad && !Added && Crew.Num()==1)
    {
        Added=true;
        if(!UGameplayStatics::CreatePlayer(S,1,true)) Quit(false);
        return;
    }
    if(R.Serial!=Serial || R.Stage!=Last){Serial=R.Serial;Last=R.Stage;Wait=0;}
    Wait+=Dt;
    if(Wait>180.f)
    {
        for(auto* P:Crew)
            UE_LOG(LogTemp,Error,TEXT("VM ECONOMY TIMEOUT planet=%d leg=%d stage=%d objective=%d remaining=%d pos=%s claimed=%d hp=%.1f"),R.World,R.Leg,R.Stage,R.ObjectiveStep,R.Remaining,*P->GetActorLocation().ToString(),int(P->Kit.Claimed),P->Kit.HP);
        Quit(false);
        return;
    }
    if(Crew.Num()!=(Squad?2:1)) return;
    for(auto* P:Crew)
    {
        if(!P->State || !P->SawTitle) return;
        P->Auto=true;
        if(P->Screen!=VM::None) P->Menu(VM::None);
    }
    if(R.Stage==VM::Base)
    {
        // Hold just the test driver in the lobby to expose any dependence on world uptime.
        static int32 WaitFrames=[](){
            int32 Frames=0;
            FParse::Value(FCommandLine::Get(),TEXT("VMWaitFrames="),Frames);
            return FMath::Clamp(Frames,0,300);
        }();
        if(WaitFrames>0){--WaitFrames;return;}
        FParse::Value(FCommandLine::Get(),TEXT("VMPolicy="),Policy);
        for(int I=0;I<Crew.Num();++I)
        {
            auto* P=Crew[I];
            if(I==1) P->Participant=TEXT("Training partner");
            P->Kit.Op=1; P->Kit.Gun=2; P->Kit.Blade=1; P->Kit.Power=7;
            P->Kit.HP=P->Kit.MaxHP();
        }
        UE_LOG(LogTemp,Display,TEXT("VM ECONOMY START squad=%d hard=%d policy=%d"),int(Squad),int(Hard),Policy);
        S->Launch(0,false);
        return;
    }
    for(int I=0;I<Crew.Num();++I)
    {
        if(R.Stage==VM::Fight) Pilots[I].Enter(*S,*Crew[I]);
        else Pilots[I].Report(*S,*Crew[I]);
    }
    if(R.Stage==VM::Lost || R.Stage==VM::Extracted)
    {
        Quit(!R.CanResume && R.Stake==0 && (R.Stage==VM::Lost ||
            (Trial ? R.World==0 && R.Departure() : R.World==5 && R.Victories==1 && R.Settled==48 && R.ClearMask==63)));
        return;
    }
    const int Door=R.Path(1)>2?2:Hard?3:1;
    bool Gathered=true;
    for(int I=0;I<Crew.Num();++I)
    {
        auto* P=Crew[I];
        if(R.Stage==VM::Fight) Pilots[I].Fight(S,P,I,Dt);
        if(R.Stage==VM::Reward) Pilots[I].Reward(S,P,I,Policy,Dt);
        if(R.Stage==VM::Gate)
        {
            Pilots[I].Gate(S,P,2,Policy,Dt);
            if(!P->Near(2)) Gathered=false;
        }
    }
    if(R.Stage==VM::Gate && Gathered)
    {
        const int World=R.World;
        const bool Ship=R.Departure();
        Crew[0]->Act(6,Door,FVector::ForwardVector);
        if(!Ship) return;
        if(Crew[0]->Screen!=VM::Departure){Quit(false);return;}
        if(Trial)
        {
            Crew[0]->Choose(0);
            if(R.Stage!=VM::Extracted) Quit(false);
            return;
        }
        Crew[0]->Choose(World==5?0:1);
        if(World<5 && (R.World!=World+1 || R.Pushes!=World+1 || R.Stage!=VM::Fight ||
            R.Stake!=(World+1)*(World+3))) Quit(false);
        if(World==5 && R.Stage!=VM::Extracted) Quit(false);
    }
}
#endif
