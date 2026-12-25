#pragma once
#include "CoreMinimal.h"

namespace VMRupture
{
    struct FZone
    {
        FVector At;
        float Radius;
        float Delay; // Seconds after the first impact.
    };
    using FZones=TArray<FZone,TInlineAllocator<24>>;

    // Destination uses VMTravel IDs. Lock both points for the entire cast.
    // The caller projects the horizontal pattern to the arena floor.
    FZones Zones(int32 Destination,bool Second,int32 Phase,FVector Source,FVector Target);
    const TCHAR* Name(int32 Destination,bool Second);
#if !UE_BUILD_SHIPPING
    bool TestShapes();
#endif
}
