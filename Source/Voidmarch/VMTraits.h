#pragma once
#include "CoreMinimal.h"

class AVMState;
class AVMPilot;
struct FVMFoe;

namespace VMTraits
{
    const TCHAR* Description(int32 Op);
    float Hit(const AVMPilot& Pilot,const FVMFoe& Foe,float Damage,int32 Element,bool Critical);
    void Resolve(AVMPilot& Pilot,FVMFoe& Foe,int32 Element,bool Critical,bool BrokeShield);
    float Incoming(const AVMPilot& Pilot,float Damage);
    void Injured(AVMPilot& Pilot);
#if !UE_BUILD_SHIPPING
    bool Test(AVMState* State,AVMPilot* Pilot);
#endif
}
