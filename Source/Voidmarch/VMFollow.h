#pragma once
#include "CoreMinimal.h"

class AVMState;
class AVMPilot;
struct FVMKit;

namespace VMFollow
{
enum EAction:int32 { Shot,Eye,Melee,Dash,Ordnance,Reload };
enum EStyle:int32 { Impact,Wave,Chain,Vortex,Frost,Flame,Heal,Shield };
struct FInfo
{
    EAction Action;
    EStyle Style;
    const TCHAR* Effect;
    uint32 Color;
};
constexpr int32 Count=28;
constexpr float Window=6.f;
const FInfo& Info(int32 Id);
void Apply(AVMPilot& P,int32 Id,FVector At,int32 Contact);
// Hit-triggered shields, movement and the radial slash originate at the pilot.
// Keep the original hit point for the gameplay part of Shared Roots.
inline bool AtContact(int32 Id)
{
    const auto Action=Info(Id).Action;
    return (Action==Shot || Action==Eye || Action==Melee) &&
        Id!=3 && Id!=4 && Id!=18 && Id!=19 && Id!=20;
}
void Draw(AVMState& S,int32 Id,FVector At);
int32 IdFor(const FVMKit& K);
bool Practice(const AVMState& S);
float Remaining(const AVMPilot& P);
void Arm(AVMPilot& P);
void Try(AVMPilot& P,EAction Action,int32 Contact=INDEX_NONE);
FString Start(const AVMPilot& P);
FString Step(const AVMPilot& P,int32 Id);
#if !UE_BUILD_SHIPPING
bool TestPower(AVMPilot& P);
bool TestArt(AVMState& S);
bool Test(AVMPilot& P);
void NetCheck(AVMState& S,AVMPilot& Captain,AVMPilot& Guest);
#endif
}
