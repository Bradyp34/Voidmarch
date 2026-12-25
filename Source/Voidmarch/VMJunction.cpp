#include "VMJunction.h"
#include "VMPressure.h"

namespace VMJunction
{
FVector Location(const AVMState& S)
{
    return S.Level.JunctionPoint;
}

bool Near(const AVMPilot& P)
{
    if(!P.State || !Site(P.State->Run) || !P.State->Level.JunctionPath || P.Kit.HP<=0) return false;
    const FVector Point=Location(*P.State)+FVector(0,0,106);
    return FVector::DistSquared(P.GetActorLocation(),Point)<290.*290 && P.State->Clear(P.Origin(),Point);
}

bool Protected(const AVMPilot& P)
{
    if(!P.State) return false;
    const auto& R=P.State->Run;
    return Boss(R) && R.Junction==Shelter && R.GridTime>0 &&
        FVector::DistSquared2D(P.GetActorLocation(),R.GridPoint)<=ShelterRadius*ShelterRadius;
}

bool Danger(const AVMPilot& P)
{
    if(!P.State) return false;
    const auto& R=P.State->Run;
    return Boss(R) && R.Junction==Overload && R.GridTime>=0 && R.GridTime<=Warning &&
        FVector::DistSquared2D(P.GetActorLocation(),R.GridPoint)<=ShockRadius*ShockRadius;
}

int Choice(const AVMPilot& P)
{
    if(!P.State || P.JunctionBallot/4!=P.State->Run.Serial) return Bypass;
    return P.JunctionBallot%4;
}

FVotes CountVotes(const AVMState& S)
{
    FVotes Votes;
    // Include downed teammates. A brief knockdown must never give another
    // player the deciding vote while the squad can still revive them.
    for(const auto* Member:S.Team())
    {
        ++Votes.Crew;
        const int Circuit=Choice(*Member);
        if(Circuit==Shelter) ++Votes.Shield;
        if(Circuit==Overload) ++Votes.Storm;
    }
    return Votes;
}

void Commit(AVMPilot& P,int Ballot)
{
    if(!P.HasAuthority() || !P.GetController() || !Near(P) || Ballot<0) return;
    auto& S=*P.State;
    const int Circuit=Ballot%4;
    if(S.Run.Junction!=Bypass || Ballot/4!=S.Run.Serial ||
        (Circuit!=Shelter && Circuit!=Overload) || Ballot==P.JunctionBallot) return;
    P.JunctionBallot=Ballot;
    P.ForceNetUpdate();
    Recount(S);
}

void Recount(AVMState& S)
{
    auto& R=S.Run;
    if(!S.HasAuthority() || !Site(R) || R.Junction!=Bypass) return;
    const FVotes Votes=CountVotes(S);
    const int Route=Votes.Result();
    if(Route==Bypass)
    {
        // A split stays open for changes until departure. Gathering at the
        // exit without choosing a majority leaves the default fight intact.
        if(Votes.Shield+Votes.Storm)
        {
            const FString Notice=FString::Printf(TEXT("Shelter %d    /    Overload %d    /    %d votes needed"),
                Votes.Shield,Votes.Storm,Votes.Needed());
            for(auto* Pilot:S.Team()) Pilot->Tell(Notice,13);
        }
        return;
    }
    R.Junction=Route;
    // Carry just the decision into the room-start snapshot. Taking a fresh
    // snapshot while the wave is live would let players duplicate field loot.
    if(R.Stage!=VM::Gate && S.Profile && R.CanResume)
    {
        auto& C=S.Profile->Checkpoint;
        if(Eligible(C) && C.Layout()==R.Layout() && C.Stage==VM::Fight && C.Seed==R.Seed)
            C.Junction=Route;
    }
    for(auto* Pilot:S.Team())
    {
        Pilot->Tell(Route==Shelter?TEXT("Shelter linked   /   18s field at the boss"):
            TEXT("Overload linked. Dodge strikes for a stronger cache."),13);
    }
    S.ForceNetUpdate();
    S.Save(R.Stage==VM::Gate);
}

void Step(AVMState& S,float Dt)
{
    auto& R=S.Run;
    if(!S.HasAuthority() || !Boss(R) || !R.WaveBand || R.Countdown>0) return;
    const bool Active=S.Foes.ContainsByPredicate([](const FVMFoe& F){
        return F.Boss && F.HP>0 && F.Arrival>=1;
    });
    if(!Active)
    {
        R.GridTime=-1;
        return;
    }
    if(R.Junction==Shelter)
    {
        if(R.GridTime<0)
        {
            // Always on the walkable approach. Place the field ahead of the
            // first living pilot so the squad can advance into its cover.
            const auto Crew=S.Team();
            FVector At=S.Level.Start;
            for(const auto* Pilot:Crew) if(Pilot->Kit.HP>0){At=Pilot->GetActorLocation();break;}
            const FVector Axis=(S.Level.Spawns[0]-S.Level.Start).GetSafeNormal2D();
            const double Reach=FVector::Dist2D(S.Level.Start,S.Level.Spawns[0]);
            const double Along=FMath::Clamp(((At-S.Level.Start)|Axis)+210.,500.,Reach-560.);
            R.GridPoint=S.Level.Start+Along*Axis;
            R.GridPoint.Z=S.Level.Floor(R.GridPoint);
            R.GridTime=Duration;
            S.ForceNetUpdate();
        }
        else R.GridTime=FMath::Max(0.f,R.GridTime-Dt);
        return;
    }

    // The circle locks to one player's feet at the beginning of the warning.
    // It never follows a dodge. Rotate targets, even if someone goes down.
    const float Before=R.GridTime;
    if(Before<0 || (Before>Warning && Before-Dt<=Warning))
    {
        auto Crew=S.Team();
        Crew.RemoveAll([](const AVMPilot* P){return P->Kit.HP<=0;});
        if(Crew.IsEmpty()) return;
        const auto& Target=*Crew[R.GridStrike%Crew.Num()];
        R.GridPoint=Target.GetActorLocation();
        R.GridPoint.Z=S.Level.Floor(R.GridPoint);
        R.GridTime=Warning;
        S.ForceNetUpdate();
        return;
    }
    R.GridTime=FMath::Max(0.f,Before-Dt);
    if(R.GridTime>0) return;
    const auto Crew=S.Team();
    bool Clean=true;
    for(auto* Pilot:Crew)
    {
        if(Pilot->Kit.HP<=0) continue;
        if(!Danger(*Pilot))
        {
            if(VMEvade::Armed(*Pilot) && FVector::DistSquared2D(Pilot->Evade.Start,R.GridPoint)<=ShockRadius*ShockRadius)
                VMEvade::Escaped(*Pilot,INDEX_NONE,R.GridPoint);
            continue;
        }
        Clean=false;
        Pilot->Wound(VMPressure::Hard(R)?34.f:26.f,FVMThreat::Junction());
    }
    // Lure enemies under the lightning, then get everyone out. Respect the
    // same control immunity as rolled gear. Airborne foes still land safely.
    int Stunned=0;
    if(Clean) for(auto& F:S.Foes)
    {
        if(F.HP<=0 || F.Arrival<1 || F.ControlLock>0 ||
           FVector::DistSquared2D(F.Pos,R.GridPoint)>ShockRadius*ShockRadius) continue;
        const float Time=F.Boss?.38f:1.6f;
        F.Interrupt();
        F.Freeze=FMath::Max(F.Freeze,Time);
        F.Wait=FMath::Max(F.Wait,Time+.25f);
        F.ControlLock=Time+(F.Boss?6.f:2.5f);
        F.Flinch=1;
        ++Stunned;
    }
    if(Stunned>0)
    {
        const FString Message=FString::Printf(TEXT("Clean dodge   /   Lightning stunned %d"),Stunned);
        for(auto* Pilot:Crew) Pilot->Tell(Message,13);
    }
    ++R.GridStrike;
    R.GridTime=Warning+(VMPressure::Hard(R)?3.2f:4.4f);
    S.ForceNetUpdate();
}
}
