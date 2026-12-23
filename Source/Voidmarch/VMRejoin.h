#pragma once
#include "CoreMinimal.h"

class AVMState;
namespace VMRejoin
{
// Slots are in live pawn order. Never send installation IDs to the HUD or log.
struct FReview
{
    TArray<int32> Slots;
    FString Problem;
    FString Advice;
    bool Smaller=false;
};
FReview Review(const AVMState& State);
bool Commit(AVMState& State,TArray<int32>& Slots);
}
