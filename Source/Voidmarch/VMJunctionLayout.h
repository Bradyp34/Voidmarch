#pragma once
#include "CoreMinimal.h"

namespace VMJunctionLayout
{
struct FArea
{
    float X,Y,W,H;
    bool Contains(FVector2D At) const
    {
        return At.X>=X && At.Y>=Y && At.X<X+W && At.Y<Y+H;
    }
};

// Use the same coordinates as the drawings. Selecting a destination never
// commits the squad until the host activates the separate confirmation.
inline constexpr FArea Cards[]={{52,156,652,521},{736,156,652,521}};
inline constexpr FArea Back={52,706,208,62};
inline constexpr FArea Accept={985,706,403,62};
inline int Hit(FVector2D At)
{
    for(int I=0;I<2;++I) if(Cards[I].Contains(At)) return I;
    if(Back.Contains(At)) return 2;
    return Accept.Contains(At)?3:INDEX_NONE;
}
}
