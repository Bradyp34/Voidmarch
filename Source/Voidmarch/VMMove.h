#pragma once
#include "CoreMinimal.h"

struct FVMFoe;
struct FVMStrike;

namespace VMNav
{
    inline constexpr float LaunchTime=.20f;
    bool Shoots(int32 Pattern);
    FVector Orb(const FVMFoe& F,const FVMStrike& Shot,float Progress);
    enum EMove : int32
    {
        Bite, Slam, Dart, Leap, Rush, Quake, Volley, Gravity, Star, Trail, Lance, Scatter, Vault,
        Scissor, Erupt, Sting, WingCut, Drill, Undertow, Stampede, Furnace,
        Rail, Garden, Stitch, Pollinate,
        Briars, Moonfall, SunLanes, IceFan, RailCross, RuneSeal, RiftTide, Caldera, TarWave, StormFork,
        MoveCount
    };
}
