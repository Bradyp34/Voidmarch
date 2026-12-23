#pragma once

#include "CoreMinimal.h"

struct FVMesh;

enum class EVMPlan : uint8
{
    Dock, Canyon, Divide, Foundry, Crescent, Redoubt, Pit, Colonnade, Depot
};

// Top edge centreline and full cross width describe a planar band of the
// terrain. Box is the matching collision slab before rotation about its centre.
struct FVMGrade
{
    FVector A,B;
    double Width;
    FBox Box;
    FRotator Rotation;

    bool operator==(const FVMGrade& Other) const
    {
        return A==Other.A && B==Other.B && Width==Other.Width &&
            Box==Other.Box && Rotation==Other.Rotation;
    }
};

// World space, in cm. All gameplay anchors sit on the walk surface.
struct FVMLevel
{
    // Dock leaves plan selection to the original generator.
    int32 Leg=1, Route=1;
    EVMPlan VisitPlan=EVMPlan::Dock;
    bool LongRoute=false;
    bool JunctionPath=false;
    FVector JunctionPoint=FVector::ZeroVector;
    EVMPlan Plan=EVMPlan::Dock;
    TArray<FBox> Solids;
    TArray<FBox> Roofs;
    TArray<FVMGrade> Grades;
    double Floor(FVector P) const;
    FVector FloorNormal(FVector P) const;
    double GroundTrace(FVector A,FVector UnitDir,double Limit,FVector* OutNormal=nullptr) const;
    FVector Start;
    TArray<FVector> Spawns;
    // Parallel to Spawns. Bits 0,1,2 select skitters, bulwarks and casters.
    TArray<int32> SpawnMasks;
    TArray<FVector> Stations;
    FBox Bounds;

    // A null art sink runs exactly the same layout pass for previews and tests.
    void Generate(int32 Seed, int32 WorldIndex, FVMesh* Art);
    void BuildArt(int32 Seed,int32 WorldIndex,FVMesh& Art) const;
};
