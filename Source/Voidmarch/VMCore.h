#pragma once
#include "CoreMinimal.h"
#include "VMCore.generated.h"

class APlayerController;
class AVMPilot;
class AVMState;
struct FVMRoll;
struct FVMCoreVisual;

// A shot can trigger one live core. The owner's pilot replicates the state
// to the whole squad. It never enters the saved kit.
USTRUCT()
struct FVMCore
{
    GENERATED_BODY()
    UPROPERTY() int32 Id=INDEX_NONE;
    UPROPERTY() int32 Serial=INDEX_NONE;
    UPROPERTY() FVector Point=FVector::ZeroVector;
    UPROPERTY() FVector At=FVector::ZeroVector;
    UPROPERTY() float Life=0;
    UPROPERTY() uint32 Token=0;
    float Factor=1;
};

namespace VMCore
{
constexpr float Lifetime=6.f;
constexpr float AimRadius=33.f;
struct FInfo
{
    const TCHAR* Name;
    const TCHAR* Effect;
    uint32 Color;
    float Radius;
};
const FInfo& Info(int32 Id);
bool Practice(const AVMState& S);
bool Live(const AVMPilot& P);
void Reset(AVMPilot& P);
void Tick(AVMPilot& P,float Dt);
void Create(AVMPilot& P,int32 Id,FVector At,float Factor,const FVMRoll& Roll);
AVMPilot* Aim(const AVMPilot& P,FVector Start,FVector Direction,float Limit);
void Shoot(AVMPilot& P,FVector Start,FVector Direction,float Limit);
void Release(AVMPilot& Owner,AVMPilot& Shooter,const FVMCore& Core,TArray<FVector>& Targets);
void Visuals(AVMState& S,float Dt);
void Flash(AVMState& S,int32 Id,FVector Crystal,FVector At,float Radius,const TArray<FVector>& Targets);
void ClearVisual(AVMPilot& P);
#if !UE_BUILD_SHIPPING
bool TestPowers(AVMState& S,AVMPilot& P);
bool Test(AVMState& S,AVMPilot& P);
void Review(AVMState& S,AVMPilot& P,APlayerController& PC,int Step,bool Snaps);
#endif
}
