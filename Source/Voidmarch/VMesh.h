#pragma once
#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"

// Centimetres. Colors are sRGB 0xRRGGBB, 0xFFRRGGBB for luminous surfaces.
// Triangles use outward right-hand cross product. Box size and Oval radii are full, half respectively.
struct FVMesh
{
    void Tri(FVector A,FVector B,FVector C,uint32 Color);
    void Quad(FVector A,FVector B,FVector C,FVector D,uint32 Color);
    void Box(FVector Center,FVector Size,uint32 Color,FRotator Rot=FRotator::ZeroRotator);
    void Tube(FVector A,FVector B,float RadiusA,float RadiusB,uint32 Color,int32 Sides=10);
    void Oval(FVector Center,FVector Radii,uint32 Color,FRotator Rot=FRotator::ZeroRotator,int32 Sides=12,int32 Rings=7);
    // Creates and attaches a new non-colliding mesh component. Does not consume geometry.
    UProceduralMeshComponent* Attach(USceneComponent* Parent,bool bShadow=true) const;
    void Apply(UProceduralMeshComponent* Mesh) const;
    void Append(const FVMesh& Other,const FTransform& Transform=FTransform::Identity);
    // Terrain faces are independent. Never split a primitive across uploads.
    void BatchInto(TArray<FVMesh>& Parts) { Batches=&Parts; }
    void FlushBatch();
private:
    friend struct FVMInk;
#if !UE_BUILD_SHIPPING
    friend struct FVMMapMeshCheck;
#endif
    TArray<FVMesh>* Batches=nullptr;
    TArray<FVector> Vertices,Normals;
    TArray<int32> Indices;
    TArray<FLinearColor> Colors;
};
