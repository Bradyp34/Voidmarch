#pragma once
#include "CoreMinimal.h"
#include "VMArmory.h"
#include "VMEvolution.h"

class AVMPilot;
struct FVMKit;

namespace VMSquadView
{
    // Local player first. P1..P4 are shared across peers, even if more
    // than one squad member brings the same operator and finish.
    TArray<AVMPilot*> Roster(const AVMPilot& Viewer);
    int Number(const TArray<AVMPilot*>& Crew,const AVMPilot& Member);

    struct FSlot {FString Name,Detail;};
    struct FLoadout
    {
        FSlot Slots[VMArmory::Overview];
        FString Augment,Path,PathEffect;
        const VMEvolution::FInfo* Evolution=nullptr;
        int Bonus[6];
    };
    FLoadout Inspect(const FVMKit& Kit,const TCHAR* StockAction);

#if !UE_BUILD_SHIPPING
    bool Test(const AVMPilot& Viewer);
#endif
}
