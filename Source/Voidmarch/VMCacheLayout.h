#pragma once
#include "CoreMinimal.h"

// Positions are relative to the center of the 1440 x 810 design canvas.
// Use the same spaces for drawing, hit tests and the equipment turntable.
namespace VMCacheLayout
{
constexpr float Left=-660, Width=652, Height=142;
constexpr float Top(int Index){ return -202+159*Index; }
constexpr float PreviewX=348, PreviewY=-76;
constexpr float TabX=-104, TabY=-310, TabWidth=178, TabHeight=48;
inline int PageAt(double X,double Y)
{
    if(Y<TabY || Y>=TabY+TabHeight) return INDEX_NONE;
    for(int I=0;I<2;++I)
        if(X>=TabX+I*190 && X<TabX+I*190+TabWidth) return I;
    return INDEX_NONE;
}
inline int Hit(double X,double Y)
{
    if(X>=Left && X<Left+Width)
        for(int I=0;I<3;++I)
            if(Y>=Top(I) && Y<Top(I)+Height) return I;
    return INDEX_NONE;
}
}
