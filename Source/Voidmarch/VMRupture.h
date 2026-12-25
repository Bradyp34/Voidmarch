#pragma once

#include "VMRuptureShape.h"

class AVMPilot;
class AVMState;
struct FVMFoe;

namespace VMRupture
{
constexpr float Stagger=2.4f;
constexpr float Bonus=1.35f;
bool Practice(const AVMState& S);
bool Second(const AVMState& S,const FVMFoe& F);
FZones Field(const AVMState& S,const FVMFoe& F);
bool Exposed(const AVMState& S,const FZone& Z,FVector Feet);
bool Threatens(const AVMState& S,const FVMFoe& F,const AVMPilot& P,float* Until=nullptr);
bool Tick(AVMState& S,FVMFoe& F,float Dt);
float Strike(AVMState& S,FVMFoe& F,AVMPilot* P,bool Eye,bool Periodic,float Amount);
#if !UE_BUILD_SHIPPING
bool Test(AVMPilot& P);
void NetCheck(AVMState& S,AVMPilot& Captain,AVMPilot& Guest);
#endif
}
