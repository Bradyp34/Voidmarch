#pragma once

#include "CoreMinimal.h"

struct FVMesh;

enum class EVMPlan : uint8
{
    Dock, Canyon, Divide, Foundry, Crescent, Redoubt, Pit, Colonnade, Depot
};

// World space, in cm. All gameplay anchors sit on the walk surface.
struct FVMLevel
{
    // The room director supplies these two inputs before generation.
    int32 Leg=1, Route=1;
    EVMPlan Plan=EVMPlan::Dock;
    TArray<FBox> Solids;
    FVector Start;
    TArray<FVector> Spawns;
    // Parallel to Spawns. Bits 0,1,2 select skitters, bulwarks and casters.
    TArray<int32> SpawnMasks;
    TArray<FVector> Stations;
    FBox Bounds;

    // A null art sink runs exactly the same layout pass for previews and tests.
    void Generate(int32 Seed, int32 WorldIndex, FVMesh* Art);
};
