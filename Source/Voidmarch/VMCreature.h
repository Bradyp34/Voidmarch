#pragma once

#include "CoreMinimal.h"

class USceneComponent;
class UProceduralMeshComponent;

// Owner supplies a feet-rooted scene component and moves that root. The actor
// owns the meshes. These weak handles can safely outlive a destroyed actor.
class FVMCreature
{
public:
    void Build(USceneComponent* Root, int32 Type, int32 WorldIndex, int32 Variant, bool bBoss, uint8 Breed=0, int32 Slot=0, uint8 Family=0);
    void Animate(float Dt, float Move01, float Attack01, float Flinch01, float Time);
    // Overlay on Animate. The eye and body centers are also used by hit tests.
    void Rupture(float Charge, float Broken, float Time, float Motion);
    FVector Core() const;
    FVector WeakSpot() const;

private:
    int32 Kind = 0;
    uint8 Species=0;
    float Phase = 0, Stride = 0, Pace = 0;
    float SizeFactor = 1;
    TWeakObjectPtr<UProceduralMeshComponent> Body, Iris, Aperture;
    TWeakObjectPtr<UProceduralMeshComponent> Limb[8], Crest[2];
    uint8 Origin=0;
    FVector Pivots[8]{};
};
