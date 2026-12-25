#include "VMGate.h"
#include "VMGame.h"
#include "VMObjective.h"
#include "VMRouteMap.h"
#include "VMEcho.h"

namespace VMGate
{
namespace
{
int Options(const AVMState& S)
{
    const auto& R=S.Run;
    if(R.Stage!=VM::Gate) return 0;
    if(!R.Departure()) return VMRouteMap::Count(R);
    return R.World<5 && R.World<R.Furthest && !VMObjective::Tour(&S)?2:1;
}
int Ballot(int Serial,int Slot){return int32(uint32(Serial)*4u+uint32(Slot+1));}
int Choice(const AVMPilot& P,int Room,int Count)
{
    for(int I=0;I<Count;++I) if(P.GateBallot==Ballot(Room,I)) return I;
    return INDEX_NONE;
}
void Summarize(FView& V)
{
    V.Needed=(V.Total+1)/2;
    // Lower risk, including extraction, wins equal scores. No host privilege.
    for(int I=0;I<3;++I)
        if(V.Votes[I]>0 && (V.Leader<0 || V.Votes[I]>V.Votes[V.Leader])) V.Leader=I;
}
FView Tally(const AVMState& S,const AVMPilot* Viewer)
{
    FView V;
    const int Count=Options(S);
    if(!Count) return V;
    for(auto* P:S.Team())
    {
        if(P->Kit.HP<=0) continue;
        ++V.Total;
        const int Vote=Choice(*P,S.Run.Serial,Count);
        if(Vote<0) continue;
        ++V.Ready;
        ++V.Votes[Vote];
        if(P==Viewer) V.Choice=Vote;
    }
    Summarize(V);
    if(S.GateCloses>0 && V.Ready>=V.Needed && V.Ready<V.Total)
        V.Seconds=FMath::Clamp(int32(FMath::CeilToInt(S.GateCloses-S.GetServerWorldTimeSeconds())),1,Duration);
    return V;
}
enum class EDecision {Wait,Start,Travel};
EDecision Decide(const FView& V,double End,double Now)
{
    if(!V.Ready || V.Ready<V.Needed) return EDecision::Wait;
    if(V.Ready==V.Total || (End>0 && Now>=End)) return EDecision::Travel;
    return End>0?EDecision::Wait:EDecision::Start;
}
}

FView View(const AVMPilot& P){return P.State?Tally(*P.State,&P):FView();}
bool Invited(const AVMPilot& P){return P.State && P.State->Run.Stage==VM::Gate && View(P).Ready>0;}

void Tick(AVMState& S)
{
    if(!S.HasAuthority()) return;
    auto& R=S.Run;
    const auto V=Tally(S,nullptr);
    const double Now=S.GetServerWorldTimeSeconds();
    const auto Decision=Decide(V,S.GateCloses,Now);
    if(Decision!=EDecision::Travel)
    {
        const double Deadline=Decision==EDecision::Start?Now+Duration:
            V.Ready<V.Needed || !V.Ready?0.:S.GateCloses;
        if(Deadline!=S.GateCloses){S.GateCloses=Deadline;S.ForceNetUpdate();}
        return;
    }
    S.GateCloses=0;
    const auto Party=S.Team();
    for(auto* P:Party)
    {
        // Votes are ephemeral. Only committed trials enter the next checkpoint.
        if(P->GateEcho!=INDEX_NONE && Choice(*P,R.Serial,Options(S))>=0)
            VMEcho::Accept(*P,P->GateEcho);
        P->GateBallot=0;
        P->GateEcho=INDEX_NONE;
        P->ForceNetUpdate();
        if(P->IsLocallyControlled()) P->Menu(VM::None);
    }
    if(R.Departure()){S.Finish(true,V.Leader==1);return;}
    const auto Next=VMRouteMap::Next(R,V.Leader);
    for(auto* P:Party)
        if(!P->IsLocallyControlled()) P->Progress().Points+=Next.Points-R.Points;
    R.Points=Next.Points;
    R.ChoiceBits=Next.ChoiceBits;
    S.SetRoom(Next.Leg,Next.Route);
}

#if !UE_BUILD_SHIPPING
bool Test()
{
    for(int Size=1;Size<=4;++Size)
        for(int Ready=0;Ready<=Size;++Ready)
        {
            FView V;
            V.Total=Size;
            V.Ready=Ready;
            V.Votes[0]=Ready/2;
            V.Votes[2]=Ready-V.Votes[0];
            Summarize(V);
            const bool Enough=Ready*2>=Size,All=Ready==Size;
            if(V.Leader!=(!Ready?INDEX_NONE:Ready%2?2:0) ||
                Decide(V,0,2)!=(All?EDecision::Travel:Enough?EDecision::Start:EDecision::Wait) ||
                Decide(V,14,13)!=(All?EDecision::Travel:EDecision::Wait) ||
                Decide(V,14,14)!=(Enough?EDecision::Travel:EDecision::Wait)) return false;
        }
    return true;
}
#endif

void Submit(AVMPilot& P,int Serial,int Route,int Trial)
{
    if(!P.HasAuthority() || !P.State || !P.GetController() || P.Kit.HP<=0) return;
    auto& S=*P.State;
    const auto& R=S.Run;
    if(R.Stage!=VM::Gate || Serial!=R.Serial) return;
    const auto V=Tally(S,&P);
    if(S.GateCloses>0 && S.GetServerWorldTimeSeconds()>=S.GateCloses){Tick(S);return;}
    if(Route==INDEX_NONE)
    {
        if(V.Choice<0 || Trial!=INDEX_NONE) return;
        P.GateBallot=0;
        P.GateEcho=INDEX_NONE;
    }
    else
    {
        if(V.Choice>=0 || Route<0 || Route>=Options(S)) return;
        if(!P.Near(2) && !V.Ready){P.Tell(TEXT("Start the vote at the exit"),6);return;}
        if(Trial!=INDEX_NONE && (!VMEcho::Site(R) || P.Kit.EchoTrial>=0 ||
            (Trial!=VMEcho::Offer(R,P.Kit,0) && Trial!=VMEcho::Offer(R,P.Kit,1)))) return;
        P.GateBallot=Ballot(Serial,Route);
        P.GateEcho=Trial;
    }
    P.ForceNetUpdate();
    Tick(S);
}
}

void AVMPilot::GateVote_Implementation(int32 Serial,int32 Route,int32 Trial)
{
    VMGate::Submit(*this,Serial,Route,Trial);
}
