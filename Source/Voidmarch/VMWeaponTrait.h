#pragma once
#include "CoreMinimal.h"
#include "VMWeaponTrait.generated.h"

class AVMPilot;
class AVMState;

// Only the owner receives charge. Target tracking is server-only, and none
// of these short-lived values belong on a saved or discarded weapon.
USTRUCT()
struct FVMWeaponProgress
{
    GENERATED_BODY()
    UPROPERTY() int32 Room=INDEX_NONE;
    UPROPERTY() int32 Gun=INDEX_NONE;
    UPROPERTY() int32 Hits=0;
};

namespace VMWeaponTrait
{
    enum class EEffect { Burst, Chain, Pin, Pull, Shove, Supply, Strike, Freeze };
    enum class ETrigger { Any, Eye, Close, Far, Aimed, Hip, Focus, Switch, Moving, Air };
    struct FInfo
    {
        const TCHAR *Name,*Rule;
        int32 Need;
        uint32 Color;
        EEffect Effect;
        ETrigger Trigger;
        int32 Element;
        float Damage,Radius;
        int32 Limit;
        float Control;
    };
    const FInfo& Info(int32 Gun);
    bool Enabled(const AVMPilot& P);
    bool Practice(const AVMPilot& P);
    int32 Hits(const AVMPilot& P);
    float Flash(const AVMPilot& P);
    void Reset(AVMPilot& P);
    void Tick(AVMPilot& P,float Dt);
    void Record(AVMPilot& P,int32 Target,bool Eye);
#if !UE_BUILD_SHIPPING
    bool Test(AVMState& S,AVMPilot& P);
    void NetCheck(AVMState& S,AVMPilot& Captain,AVMPilot& Guest);
#endif
}
