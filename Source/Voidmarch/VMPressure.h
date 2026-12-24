#pragma once
#include "VMGame.h"
#include "VMVisit.h"

namespace VMPressure
{
    // Forced routes encode geometry. Use the same saved difficulty as rewards.
    inline int32 Difficulty(const FVMRun& R) {return R.Danger();}
    inline bool Hard(const FVMRun& R) {return Difficulty(R)==2;}

    inline int32 Progress(const FVMRun& R)
    {
        if(R.ShortVisit()) return 6*R.World+FMath::Max(0,R.Leg-1);
        return 9*R.World+FMath::Max(0,R.Depth()-1);
    }
    inline int32 EnemyCount(const FVMRun& R,int32 Allies)
    {
        if(R.Cache() && !R.VisitVersion) return 3+Allies;
        const int32 Sector=(R.Leg-1)/4;
        const int32 Rank=Difficulty(R);
        int32 Count;
        if(R.ShortVisit())
        {
            // The depot stays contested after the first boss. The finale
            // gets the longest fight, with the boss counted in the budget.
            constexpr int32 Budget[][6]={{6,6,8,7,8,12},{6,8,11,10,11,15},{6,11,14,14,15,20}};
            Count=Budget[Rank][FMath::Clamp(R.Leg-1,0,5)]+2*R.World+R.Threat()+Allies*3;
        }
        else
        {
            Count=4+2*R.Depth()/3+R.World+R.Threat()+Allies*3+Progress(R)/5;
            if(R.Cache()) Count+=Rank==2?4+Sector:Rank;
            else if(R.Boss()) Count+=(R.FinalBoss()?6:3)+(Rank==2?2+Sector:0);
            else Count+=Rank==2?(R.VisitVersion?6+Sector:5):2*Rank;
        }
        if(VMVisit::Patrol(R)!=VMVisit::EPatrol::None) Count+=VMVisit::Escorts;
        return Count;
    }
    inline int32 ActiveLimit(const FVMRun& R,int32 Allies)
    {
        if(R.ShortVisit())
        {
            constexpr int32 Start[]={3,4,6},Limit[]={6,8,9};
            const int32 Rank=Difficulty(R);
            return FMath::Min(Limit[Rank],Start[Rank]+Allies+Progress(R)/9);
        }
        const int32 Extra=R.VisitVersion?2*int32(Hard(R))+(12*R.World+R.Leg-1)/5:
            int32(R.Route==2)+Progress(R)/7;
        return FMath::Min(9,4+Extra+Allies);
    }

    // Each depot fight contributes half a room to endurance and cadence.
    // This also prevents a reset when the next planet's clock starts at zero.
    inline float PressureRooms(const FVMRun& R)
    {
        if(R.ShortVisit()) return float(Progress(R));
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
        float Risk=!Hard(R)?1.f:R.VisitVersion?1.28f+.02f*FMath::Min(6,3*R.World+R.Leg/4):1.15f;
        if(R.ShortVisit())
        {
            if(Difficulty(R)==0) Risk=.83f;
            if(Boss && R.FinalBoss()) Risk*=1.18f;
        }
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
        const float Leg=float(R.RoomCount()*R.World+R.Leg);
        const float Ramp=Leg/((R.ShortVisit()?14.f:20.f)+Leg);
        if(R.ShortVisit() && Difficulty(R)==0)
            return .80f*(1.f+.95f*Ramp+.03f*R.Threat()+.03f*Allies);
        return 1.f+.95f*Ramp+.03f*R.Threat()+.03f*Allies+(Hard(R)?.31f+.21f*Ramp:0.f);
    }
    inline int32 GunTier(const FVMRun& R)
    {
        // New caches grant their own difficulty bonus to a featured item.
        if(R.ShortVisit()) return 1+(Progress(R)+(R.Boss()?2:0))/6;
        // Hard rooms and bosses reach the next tier sooner without skipping
        // multiple tiers in a single boss cache.
        return 1+(Progress(R)+(R.Boss()?4:R.Route==2?2:0))/8;
    }
}
