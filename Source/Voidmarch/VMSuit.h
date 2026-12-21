#pragma once
#include "CoreMinimal.h"

class AVMPilot;
class UProceduralMeshComponent;

// Third-person body, built on demand for each remote player.
struct FVMBody
{
    void Update(AVMPilot* Pilot,float Dt);
    FVector Muzzle() const;
private:
    using FPart=TWeakObjectPtr<UProceduralMeshComponent>;
    FPart Torso, Helmet, Rifle, Tool, Payload;
    struct FLimb { FPart Thigh, Shin, Boot, Upper, Lower, Glove; };
    FLimb Side[2];
    int32 LastOp=-1, LastCoat=-1, LastGun=-1, LastBlade=-1, LastPower=-1;
    FVector BarrelEnd=FVector::ZeroVector;
    float SwingClock=0,CastClock=0;
    float Gait=0, Stance=0, Pace=0, Aim=0, Fall=0;
    void Refresh(AVMPilot* Pilot);
};
