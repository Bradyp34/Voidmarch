#pragma once
#include "CoreMinimal.h"

class AVMPilot;
class UProceduralMeshComponent;

namespace VMSuit
{
    // Hidden entries deliberately share a stand across IDs, finishes and menus.
    constexpr int32 HiddenPilotKey=2560,HiddenItemKey=3072;
    constexpr int32 ArmoryKey(int32 Op,int32 Finish,int32 Gun){return 4096+512*Gun+64*Finish+Op;}
}

// Third-person body, built on demand for each remote player.
struct FVMBody
{
    void Update(AVMPilot* Pilot,float Dt);
    FVector Muzzle() const;
    int32 DisplayedFinish() const {return LastCoat;}
    // Largest mismatch in centimetres between weapon, gloves and forearms.
    float ContactError() const;
private:
    using FPart=TWeakObjectPtr<UProceduralMeshComponent>;
    FPart Torso, Helmet, Eyes, Rifle, Cell, Bolt, Tool, Payload, Bracer;
    struct FLimb { FPart Thigh, Shin, Boot, Upper, Lower, Glove, Mantle; };
    FLimb Side[2];
    int32 LastOp=-1, LastCoat=-1, LastGun=-1, LastBlade=-1, LastPower=-1, LastTactical=-1;
    int32 LastInsignia=0;
    FVector BarrelEnd=FVector::ZeroVector;
    FTransform Support=FTransform::Identity;
    bool HoldingCell=false;
    int32 LastShots=0;
    float SwingClock=0,CastClock=0,TacticalClock=0,ReloadClock=0,Kick=0;
    float Gait=0, Stance=0, Pace=0, Aim=0, Fall=0, Sprint=0;
    void Refresh(AVMPilot* Pilot);
};
