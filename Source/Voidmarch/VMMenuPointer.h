#pragma once
#include "CoreMinimal.h"

// Coordinates are in the same 1440 x 810 space as the menu. A wheel
// detent often comes with a small physical nudge of the mouse.
struct FVMMenuPointer
{
    FVector2D Last=FVector2D(-1,-1);
    FVector2D Anchor=FVector2D(-1,-1);
    float QuietTime=0;

    bool Hover(FVector2D Position,float Dt,bool Navigated,bool Clicked)
    {
        const bool Moved=Last.X>=0 && !Position.Equals(Last,.2);
        Last=Position;
        if(Clicked) { Anchor.X=-1; QuietTime=0; return true; }
        if(Navigated)
        {
            Anchor=Position;
            QuietTime=.24f;
            return false;
        }
        QuietTime=FMath::Max(0.f,QuietTime-Dt);
        if(!Moved || QuietTime>0) return false;
        // Time alone never moves the highlight back under a resting hand.
        if(Anchor.X>=0 && FVector2D::DistSquared(Position,Anchor)<144.) return false;
        Anchor.X=-1;
        return true;
    }
};
