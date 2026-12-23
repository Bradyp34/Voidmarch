#pragma once
#include "VMGame.h"
#include "VMVisit.h"

namespace VMPressure
{
    // Boss and depot gates use their route number for geometry. Carry the
    // difficulty selected for that objective through both mandatory fights.
    // The choice is saved on departure and resets when leaving the planet.
    inline int32 Difficulty(const FVMRun& R)
    {
        if(R.Route<=2) return R.Route;
        if(!R.VisitVersion || R.Leg<3 || R.Leg>12) return 1;
        const int32 Departure=1+4*((R.Leg-1)/4);
        const int32 Choice=(R.ChoiceBits>>(2*Departure))&3;
        return Choice?Choice-1:1;
    }
    inline bool Hard(const FVMRun& R) {return Difficulty(R)==2;}

    // Preserve the original progression for loot tiers and wave budgets.
    inline int32 Progress(const FVMRun& R)
    {
        return 9*R.World+FMath::Max(0,R.Depth()-1);
    }
    inline int32 EnemyCount(const FVMRun& R,int32 Allies)
    {
        if(R.Cache() && !R.VisitVersion) return 3+Allies;
        const int32 Sector=(R.Leg-1)/4;
        const int32 Rank=Difficulty(R);
        int32 Count=4+2*R.Depth()/3+R.World+R.Threat()+Allies*3+Progress(R)/5;
        if(R.Cache()) Count+=Rank==2?4+Sector:Rank;
        else if(R.Boss()) Count+=(R.Leg==11?6:3)+(Rank==2?2+Sector:0);
        else Count+=Rank==2?(R.VisitVersion?6+Sector:5):2*Rank;
        if(VMVisit::Patrol(R)!=VMVisit::EPatrol::None) Count+=VMVisit::Escorts;
        return Count;
    }
    inline int32 ActiveLimit(const FVMRun& R,int32 Allies)
    {
        const int32 Extra=R.VisitVersion?2*int32(Hard(R))+(12*R.World+R.Leg-1)/5:
            int32(R.Route==2)+Progress(R)/7;
        return FMath::Min(9,4+Extra+Allies);
    }

    // Each depot fight contributes half a room to endurance and cadence.
    // This also prevents a reset when the next planet's clock starts at zero.
    inline float PressureRooms(const FVMRun& R)
    {
        return Progress(R)+(R.VisitVersion?.5f*(3*R.World+R.Leg/4):0.f);
    }
    inline float HealthScale(const FVMRun& R,int32 Allies,bool Boss)
    {
        const float Rooms=PressureRooms(R);
        const float Level=Boss ? 2.2f+.125f*Rooms+.0016f*Rooms*Rooms : 1.15f+.072f*Rooms;
        const float TimeBonus=R.Threat()*(Boss?.09f:.052f);
        const float Push=1.f+.01f*R.Pushes*FVMRun::PushHealthPercent;
        // Fully ranked paths, relics and compounded fire rates were melting
        // late waves. Scale by rooms cleared, never time spent at the ship.
        const float Endurance=R.VisitVersion?1.f+Rooms*(Boss?.011f:.008f):1.f;
        const float Risk=!Hard(R)?1.f:R.VisitVersion?1.28f+.02f*FMath::Min(6,3*R.World+R.Leg/4):1.15f;
        return (Level+TimeBonus)*Risk*(1.f+Allies*(Boss?.70f:.36f))*Push*Endurance;
    }
    inline float Pace(const FVMRun& R,int32 Allies)
    {
        return (1.f+.023f*PressureRooms(R)+.06f*Allies+.025f*R.Threat())*(1.f+.01f*R.Pushes*FVMRun::PushPacePercent);
    }
    inline float DamageScale(const FVMRun& R,int32 Allies)
    {
        if(!R.VisitVersion)
            return 1+.035f*R.Depth()+.04f*R.Threat()+.05f*R.World+.03f*Allies+(Hard(R)?.09f:0.f);
        // Early hits must matter before the squad has accumulated relics.
        // Taper later growth so one hit cannot erase a healthy light pilot.
        const float Leg=float(12*R.World+R.Leg);
        const float Ramp=Leg/(20.f+Leg);
        return 1.f+.95f*Ramp+.03f*R.Threat()+.03f*Allies+(Hard(R)?.31f+.21f*Ramp:0.f);
    }
    inline int32 GunTier(const FVMRun& R)
    {
        // Hard rooms and bosses reach the next tier sooner without skipping
        // multiple tiers in a single boss cache.
        return 1+(Progress(R)+(R.Boss()?4:R.Route==2?2:0))/8;
    }
}
