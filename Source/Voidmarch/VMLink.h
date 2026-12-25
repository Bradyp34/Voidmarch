#pragma once
#include "CoreMinimal.h"
#include "VMLink.generated.h"

class AVMState;
class AVMPilot;
struct FVMKit;

// This belongs to one pilot in a single fight. A weapon on the ground
// and a checkpoint at the gate never contain a pending shot.
USTRUCT()
struct FVMLinkCharge
{
    GENERATED_BODY()
    UPROPERTY() int32 Room=INDEX_NONE;
    UPROPERTY() int32 Gun=INDEX_NONE;
    UPROPERTY() int32 Slot=INDEX_NONE;
    UPROPERTY() int32 Partner=INDEX_NONE;
    UPROPERTY() float Rest=0;
};

namespace VMLink
{
    constexpr float Cooldown=5.f;
    int32 Mask(const FVMKit& K);
    int32 Element(const FVMKit& K);
    const TCHAR* Name(int32 Element);
    const TCHAR* Detail(int32 Element);
    bool Charged(const AVMPilot& P);
    float Rest(const AVMPilot& P);
    void Arm(AVMPilot& P,int32 Slot);
    void Hit(AVMPilot& P,int32 Index);
    void Tick(AVMPilot& P,float Dt);
    void Disarm(AVMPilot& P);
    bool Practice(const AVMState& S);
    void Equip(FVMKit& K,int32 Element);
#if !UE_BUILD_SHIPPING
    bool Test(AVMState& S,AVMPilot& P);
    void NetCheck(AVMState& S,AVMPilot& Captain,AVMPilot& Guest);
#endif
}
