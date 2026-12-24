#pragma once
#include "CoreMinimal.h"

class AVMPilot;
class AVMState;
class APlayerController;

namespace VMBlade
{
struct FPool;
struct FInfo
{
    const TCHAR* Name;
    const TCHAR* Effect;
    uint32 Color;
};
const FInfo& Info(int32 Blade);
bool Practice(const AVMState& S);
bool Enabled(const AVMPilot& P);
bool Incoming(const AVMPilot& P);
void Reset(AVMPilot& P);
void Tick(AVMPilot& P,float Dt);
void Begin(AVMPilot& P,FVector Aim);
void Contact(AVMPilot& P,int32 Primary);
bool Intercept(AVMState& S,int32 Index,int32 Shot,FVector Begin,FVector End,const TArray<AVMPilot*>& Party);
void Release(AVMPilot& P,int32 Blade,int32 Primary,FVector At,float Factor,TArray<FVector>& Targets);
void Flash(AVMState& S,int32 Blade,bool Parry,bool Art,FVector From,FVector At,const TArray<FVector>& Targets);
void Visuals(AVMState& S,float Dt);
#if !UE_BUILD_SHIPPING
bool TestPowers(AVMState& S,AVMPilot& P);
bool TestArt(AVMState& S);
bool Test(AVMState& S,AVMPilot& P);
void Review(AVMState& S,AVMPilot& P,APlayerController& PC,int Step,bool Snaps);
#endif
}
