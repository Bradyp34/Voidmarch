#pragma once
#include "CoreMinimal.h"

class AVMPilot;
class AVMState;
struct FVMKit;

// A pilot chooses a branch at the second path rank. Follow-up IDs remain
// stable across all ranks. Zero means an unevolved (or historical) path.
namespace VMEvolution
{
struct FInfo
{
    const TCHAR* Name;
    const TCHAR* Effect;
    int32 Style;
    uint32 Color;
};
int32 Choice(const FVMKit& K);
bool Valid(const FVMKit& K);
const FInfo& Info(int32 Id,int32 Choice,int32 Rank);
void Apply(AVMPilot& P,int32 Id,FVector At,int32 Contact);
void Draw(AVMState& S,int32 Id,int32 Choice,int32 Rank,FVector At,bool Local=false);
#if !UE_BUILD_SHIPPING
bool TestChoices();
bool TestPower(AVMPilot& P);
bool TestArt(AVMState& S);
#endif
}
