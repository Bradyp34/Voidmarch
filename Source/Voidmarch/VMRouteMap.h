#pragma once
#include "VMVisit.h"
#include "VMJunction.h"

namespace VMRouteMap
{
    inline int32 Count(const FVMRun& R)
    {
        if(R.Stage!=VM::Gate || R.Leg<1 || R.Leg>=R.RoomCount()) return 0;
        return R.Path(1)<3?3:1;
    }

    // Used by the forecast and the authoritative gate. No generation, loot
    // or encounter RNG on the live state until the squad commits to the trip.
    inline FVMRun Next(FVMRun R,int32 Slot)
    {
        const int32 Route=R.Path(Slot);
        if(R.Boss() && !R.Departure()) R.Points+=R.FinalBoss()?2:1;
        if(Route<=2) R.ChoiceBits|=(Route+1)<<(2*R.Leg);
        R.Route=Route;
        ++R.Leg;
        ++R.Serial;
        R.Stage=VM::Fight;
        R.ResetEncounter();
        return R;
    }

    inline void Preview(const FVMRun& R,FVMLevel& L)
    {
        L.Leg=R.Leg;
        L.Route=R.Route;
        L.VisitPlan=VMVisit::Plan(R);
        L.LongRoute=R.VisitVersion>=3;
        L.JunctionPath=VMJunction::Eligible(R);
        L.Generate(R.Layout(),R.Destination(),nullptr);
    }
    // Positions in a centred 1440x810 canvas.
    inline float Center(int Slot,int CountNow){return CountNow==1?365.f:215.f+150.f*Slot;}
    inline int32 Hit(FVector2D At,int32 CountNow)
    {
        if(At.X>=325 && At.X<=822)
            for(int I=0;I<CountNow;++I)
                if(FMath::Abs(At.Y-Center(I,CountNow))<=59) return I;
        return INDEX_NONE;
    }
    inline bool Travel(FVector2D At){return At.X>=936 && At.X<1376 && At.Y>=609 && At.Y<671;}
}
