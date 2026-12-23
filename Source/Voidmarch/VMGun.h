#pragma once
#include "CoreMinimal.h"

class USceneComponent;
class UProceduralMeshComponent;
struct FVMesh;

// Model coordinates shared by the viewmodel and the external character rig.
// All handheld tools have their grip at the origin, with +X along the handle.
namespace VMArmory
{
    void BladeModel(FVMesh& M,int32 Index);
    void PowerModel(FVMesh& M,int32 Index);
    void RankPreview(FVMesh& M,uint32 Paint,int32 OperatorId,int32 Insignia);
    FVector WorldGun(FVMesh& M,int32 Index,FVMesh* LooseCell=nullptr,FVMesh* LooseBolt=nullptr);
    void GripModel(FVMesh& M,bool Left,uint32 Paint,int32 OperatorId=INDEX_NONE);
    // Reconcile a local animation clock against replicated action samples.
    float AnimateProgress(float Phase,float& Clock,float Dt,float Duration);
}

// Gun-space origin is the optical center. +X is the sight line, +Y is right.
// Meshes belong to the pawn. Build replaces the entire rig on equipment changes.
class FVMGun
{
public:
    static void Ground(FVMesh& M,int32 Gun);
    void Build(USceneComponent* Camera, int32 Gun, int32 Blade, int32 Power, int32 Coat=0, int32 OperatorId=0, int32 Insignia=0);
    void Animate(float Dt, float Aim, float Move01, float StrafeSigned, float Sprint01,
                 float LookYaw, float LookPitch, float Kick01, float Reload01,
                 float Melee01, float LandSigned, float Cast01=0, float MotionScale=1,
                 float ReloadSeconds=0, float GaitPhase=0, int32 OperatorId=0, float Tactical01=0);
    FVector Muzzle() const;
    double ContactError() const;
    bool SightVisible() const;
    FVector Sight() const;
    FVector SightFront() const;

private:
    using FPart = TWeakObjectPtr<UProceduralMeshComponent>;
    FPart Receiver, Cell, LeftHand, Fingers, LeftSleeve, RightSleeve, Flash, Echo, Dot, Bolt, Tool, Payload, Bracer;
    FVector BarrelEnd = FVector::ZeroVector;
    FTransform Support=FTransform::Identity;
    bool HoldingCell=false;
    FVector2D LookLag = FVector2D::ZeroVector, LookVelocity = FVector2D::ZeroVector;
    float Time = 0, PreviousKick = 0, Flare = 0;
    float CastClock = 0, SwingClock = 0, ReloadClock = 0, TacticalClock = 0;
    int32 Frame = 0, BladeId = 0, PowerId = 0, RuneOp = -1;
};
