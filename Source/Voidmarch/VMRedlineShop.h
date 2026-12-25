#pragma once
#include "VMGame.h"

namespace VMRedlineShop
{
constexpr int Panel=3, Toggle=2, Action=98;
constexpr float FirstY=232, Pitch=142, Height=129;
constexpr float ButtonY=620, ButtonHeight=58, ButtonWidth=572;

inline int Hit(const FVector2D& Point)
{
    if(Point.X<48 || Point.X>643) return INDEX_NONE;
    for(int I=0;I<=Toggle;++I)
        if(Point.Y>=FirstY+Pitch*I && Point.Y<FirstY+Pitch*I+Height) return I;
    return INDEX_NONE;
}
inline float ButtonX(float Width){return (Width+694-ButtonWidth)*.5f;}
inline bool Confirm(const FVector2D& Point,float Width)
{
    return Point.X>=ButtonX(Width) && Point.X<ButtonX(Width)+ButtonWidth &&
           Point.Y>=ButtonY && Point.Y<ButtonY+ButtonHeight;
}

int Offer(const FVMRun& R,const FVMKit& K,int Slot);
int Code(const FVMRun& R,const FVMKit& K,int Slot);
bool TryBuy(const FVMRun& R,FVMKit& K,int Value);
void Purchase(AVMPilot& P,int Value);
#if !UE_BUILD_SHIPPING
bool Test();
#endif
}
