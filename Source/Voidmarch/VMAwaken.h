#pragma once
#include "CoreMinimal.h"

class APlayerController;
class AVMState;
class AVMPilot;
struct FVMKit;

namespace VMAwaken
{
struct FInfo
{
    const TCHAR* Name;
    const TCHAR* Trigger;
    const TCHAR* Effect;
    float Cooldown;
};
const FInfo& Info(int32 Id);
int32 Active(const FVMKit& K);
bool Valid(const FVMKit& K);
bool Practice(const AVMState& S);
bool Choose(AVMPilot& P,int32 Id);
enum ECast : uint8 { Ordnance=2, Reload=3, Dash=4, Heart=5, Wound=8, Tactical=11 };
void Fire(AVMPilot& P,ECast Event,FVector Dir=FVector::ZeroVector);
void Hit(AVMPilot& P,int32 Index,bool Eye,bool Full,bool Killed);
#if !UE_BUILD_SHIPPING
bool Test(AVMPilot& P);
void NetCheck(AVMState& S,AVMPilot& Captain,AVMPilot& Guest);
void Review(AVMState& S,AVMPilot& P,APlayerController& PC,int Step,bool Snaps);
#endif
}
