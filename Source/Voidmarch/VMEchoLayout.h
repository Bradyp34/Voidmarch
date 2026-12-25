#pragma once
#include "CoreMinimal.h"

namespace VMEchoLayout
{
struct FArea
{
    float X,Y,W,H;
    bool Contains(FVector2D At) const
    {
        return At.X>=X && At.X<X+W && At.Y>=Y && At.Y<Y+H;
    }
};

inline constexpr FArea Cards[]={{52,156,652,521},{736,156,652,521}};
inline constexpr FArea Back={52,706,208,62};
inline constexpr FArea Skip={688,706,269,62};
inline constexpr FArea Accept={985,706,403,62};

// The trial picker uses centered 1440 x 810 coordinates. The inventory is edge anchored.
inline int Hit(FVector2D At)
{
    for(int I=0;I<2;++I) if(Cards[I].Contains(At)) return I;
    if(Back.Contains(At)) return 2;
    if(Skip.Contains(At)) return 4;
    return Accept.Contains(At)?3:INDEX_NONE;
}

inline FArea Button(float Width){return {Width-659,627,560,56};}
inline bool Action(FVector2D At,float Width){return Button(Width).Contains(At);}
}
