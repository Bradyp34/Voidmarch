#include "VMEncounter.h"

#if !UE_BUILD_SHIPPING
bool VMEncounterTest(AVMState* S,AVMPilot* P)
{
    if(!S || !P || S->Level.Stations.Num()<3) return false;
    FVMRun& R=S->Run;
    TGuardValue<FVMRun> Restore(R,R);
    TGuardValue<FRandomStream> Dice(S->Dice,S->Dice);
    TGuardValue<int32> Budget(S->OpeningBudget,6),Pending(S->Pending,6),Index(S->SpawnIndex,0);
    TGuardValue<float> Wave(S->WaveClock,0);
    TGuardValue<TArray<FVMFoe>> Enemies(S->Foes,{});
    TGuardValue<FVector> Seat(P->DeploymentPoint,P->GetActorLocation()+FVector(0,0,220));
    const TArray<AVMPilot*> Crew={P};
    for(int Leg=1;Leg<=12;++Leg)
    {
        R.Leg=Leg;
        R.VisitVersion=5;
        if(VMEncounter::Commitment(R)!=(Leg%4==2?3:Leg%4==3?2:1)) return false;
        if(Leg<=6)
        {
            R.VisitVersion=FVMRun::CurrentVisit;
            constexpr int Span[]={1,3,2,1,2,1};
            if(VMEncounter::Commitment(R)!=Span[Leg-1]) return false;
        }
        R.VisitVersion=0;
        if(VMEncounter::Commitment(R)!=1) return false;
    }
    R.VisitVersion=FVMRun::CurrentVisit;
    R.Leg=1; R.WaveBand=0; R.Remaining=6;
    VMEncounter::Advance(R,S->Level,Crew);
    if(R.WaveBand) return false;
    P->DeploymentPoint.X-=200;
    auto Cycle=[&]()
    {
        S->WaveClock=0;
        S->Simulate(.01f);
        for(auto& F:S->Foes) if(F.HP>0){F.HP=0; --R.Remaining;}
    };
    // Move the test boundaries under a stationary pilot, leaving real
    // collision, seat and control rotation untouched.
    FVMLevel Track=S->Level;
    for(int Band=1;Band<=3;++Band)
    {
        Track.Start.X=P->GetActorLocation().X-1000.*(Band-1);
        Track.Stations[2].X=Track.Start.X+3100;
        VMEncounter::Advance(R,Track,Crew);
        VMEncounter::Advance(R,S->Level,Crew);
        if(R.WaveBand!=Band) return false;
        for(int I=0;I<10;++I) Cycle();
        if(S->SpawnIndex!=Band*2 || S->Pending!=6-2*Band || R.Remaining!=S->Pending) return false;
    }
    R.Leg=2; R.WaveBand=0; R.Charge=0;
    P->DeploymentPoint=P->GetActorLocation()+FVector(0,46,0);
    VMEncounter::Advance(R,S->Level,Crew);
    if(R.WaveBand!=3) return false;
    for(int I=1;I<=20;++I)
    {
        Cycle();
        if(S->Foes.Num()!=6 || S->Foes[0].Reinforcement!=I || R.Remaining || S->Pending) return false;
    }
    S->WaveClock=0;
    S->Simulate(.01f);
    if(R.Remaining!=1) return false;
    R.Charge=1; S->Pending=3; R.Remaining+=3;
    VMEncounter::Secure(*S);
    Cycle();
    Cycle();
    return S->SpawnIndex==27 && !R.Remaining && !S->Pending;
}
#endif
