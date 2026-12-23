#pragma once
#include "VMGame.h"

namespace VMRelic
{
constexpr int32 Count=UE_ARRAY_COUNT(VM::Artifacts);
static_assert(Count<32);
constexpr int32 FullMask=int32((1u<<Count)-1);
constexpr int32 ShardHP=4;

inline bool Complete(const FVMKit& K){return (K.Relics&FullMask)==FullMask;}
inline int32 Active(const FVMKit& K){return FMath::CountBits(uint64(K.Relics&FullMask));}

// The same shared crate can offer a different reward to each squad member.
inline FString Label(const FVMDrop& D,const FVMKit& K)
{
    if(D.Cost>0 && Complete(K)) return FString::Printf(TEXT("Vital shard   /   %d salvage"),D.Cost);
    return D.Label();
}

bool Test(AVMState* State,AVMPilot* Pilot);
}
