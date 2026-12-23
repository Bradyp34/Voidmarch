#pragma once
#include "CoreMinimal.h"

class AVMState;
class AVMPilot;
struct FVMRun;

namespace VMEconomy
{
    int32 Crate(const FVMRun& R);
    int32 ClearPay(const FVMRun& R);
    void Payout(AVMState* S,AVMPilot* Killer,bool Boss);
    void Record(AVMState* S,bool Win);
}
