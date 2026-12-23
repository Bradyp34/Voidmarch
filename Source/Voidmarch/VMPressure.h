#pragma once
#include "VMGame.h"

namespace VMPressure
{
    // A depot is a breather. Advancing the planet carries nine combat rooms
    // of pressure, even though the local threat clock starts over.
    inline int32 Progress(const FVMRun& R)
    {
        return 9*R.World+FMath::Max(0,R.Depth()-1);
    }
    inline float HealthScale(const FVMRun& R,int32 Allies,bool Boss)
    {
        const float Rooms=float(Progress(R));
        const float Level=Boss ? 2.2f+.125f*Rooms+.0016f*Rooms*Rooms : 1.15f+.072f*Rooms;
        const float TimeBonus=R.Threat()*(Boss?.09f:.052f);
        const float Push=1.f+.01f*R.Pushes*FVMRun::PushHealthPercent;
        // Fully ranked paths, relics and compounded fire rates were melting
        // late waves. Scale by rooms cleared, never time spent at the ship.
        const float Endurance=R.VisitVersion?1.f+Rooms*(Boss?.011f:.008f):1.f;
        return (Level+TimeBonus)*(R.Route==2?1.15f:1.f)*(1.f+Allies*(Boss?.70f:.36f))*Push*Endurance;
    }
    inline float Pace(const FVMRun& R,int32 Allies)
    {
        return (1.f+.023f*Progress(R)+.06f*Allies+.025f*R.Threat())*(1.f+.01f*R.Pushes*FVMRun::PushPacePercent);
    }
    inline int32 GunTier(const FVMRun& R)
    {
        // Hard rooms and bosses reach the next tier sooner without skipping
        // multiple tiers in a single boss cache.
        return 1+(Progress(R)+(R.Boss()?4:R.Route==2?2:0))/8;
    }
}
