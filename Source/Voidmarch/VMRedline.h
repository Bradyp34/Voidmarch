#pragma once
#include "CoreMinimal.h"
#include "VMRedline.generated.h"

class AVMPilot;
class AVMState;
struct FVMKit;

// Only the owner needs progress. Damage and activations are server-side.
USTRUCT()
struct FVMRedlineState
{
    GENERATED_BODY()
    UPROPERTY() int32 Room=INDEX_NONE;
    UPROPERTY() int32 Count=0;
    UPROPERTY() float Until=0;
};

namespace VMRedline
{
enum EModule : int32 { None, Deadeye, Splitstream, Faultbreaker, LastEmber, Rimeburst, SkyVolley };
constexpr int Count=6,Price=90,Capacity=25;
const TCHAR* Name(int Id);
const TCHAR* Trigger(int Id);
const TCHAR* Benefit(int Id);
uint32 Color(int Id);
bool Valid(const FVMKit& K);
void Reset(AVMPilot& P);
void Tick(AVMPilot& P,float Dt);
void Arm(AVMPilot& P,int Module);
void Melee(AVMPilot& P,int Target);
void Shot(AVMPilot& P,int Target,bool Eye,bool Last);
FString Status(const AVMPilot& P);
#if !UE_BUILD_SHIPPING
bool Test(AVMState& S,AVMPilot& P);
void NetCheck(AVMState& S,AVMPilot& Captain,AVMPilot& Guest);
#endif
}
