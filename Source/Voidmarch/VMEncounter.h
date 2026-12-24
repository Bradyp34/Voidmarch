#pragma once
#include "VMGame.h"

namespace VMEncounter
{
    // World X always points from the deployment apron toward the gate.
    // Keep the final trigger on the near side of the depot/cache and pull
    // it closer in arenas so a boss cannot hold the squad behind its adds.
    inline double Boundary(const FVMRun& R,const FVMLevel& Level,int32 Band)
    {
        const double Portion=Band==1?(R.Boss()?.15:.28):(R.Boss()?.36:.59);
        return FMath::Lerp(Level.Start.X,Level.Stations[2].X,Portion);
    }

    inline void Advance(FVMRun& R,const FVMLevel& Level,const TArray<AVMPilot*>& Crew)
    {
        if(R.WaveBand>=3 || Level.Stations.Num()<3) return;
        for(const auto* Pilot:Crew)
        {
            if(Pilot->Kit.HP<=0) continue;
            const auto Pos=Pilot->GetActorLocation();
            if(!R.WaveBand)
            {
                // Compare against the actual seat. A wide squad or a jump
                // in place must not activate an encounter at deployment.
                if(FVector::Dist2D(Pos,Pilot->DeploymentPoint)<(R.Hold()?45.:190.)) continue;
                R.WaveBand=R.Hold()?3:1;
            }
            while(R.WaveBand<3 && Pos.X>=Boundary(R,Level,R.WaveBand)) ++R.WaveBand;
        }
    }

    inline int32 Released(int32 Budget,int32 Band)
    {
        if(Band==0) return 0;
        if(Band==1) return FMath::Clamp((Budget+2)/3,1,4);
        if(Band==2) return FMath::Max(1,FMath::Min(Budget-1,(2*Budget+2)/3));
        return Budget;
    }

    inline int32 Commitment(const FVMRun& Destination)
    {
        if(!Destination.VisitVersion) return 1;
        if(Destination.ShortVisit()) return Destination.Leg==2?3:Destination.Leg==3 || Destination.Leg==5?2:1;
        return Destination.Hold()?3:Destination.Boss()?2:1;
    }

    inline void Secure(AVMState& S)
    {
        // Once the last objective completes, only living enemies remain.
        if(!S.Run.Hold() || S.Run.Charge<1) return;
        S.Run.Remaining=FMath::Max(0,S.Run.Remaining-S.Pending);
        S.Pending=0;
    }
}
