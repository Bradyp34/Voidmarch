#pragma once
#include "CoreMinimal.h"

// Coordinates are in the same 1440 x 810 space as the menu. A wheel
// detent often comes with a small physical nudge of the mouse.
struct FVMMenuPointer
{
    FVector2D Last=FVector2D(-1,-1);
    FVector2D Anchor=FVector2D(-1,-1);
    float QuietTime=0;
    bool Scrolling=false;

    // The wheel pans the nine visible rows only. Keyboard and stick move
    // focus and bring it back into view, including after a detached scroll.
    static void Navigate(int Count,int Step,int Wheel,int& First,int& Selected)
    {
        if(Count<=0){First=Selected=0;return;}
        Selected=FMath::Clamp(Selected,0,Count-1);
        First=FMath::Clamp(First,0,FMath::Max(0,Count-9));
        if(!Step)
        {
            First=FMath::Clamp(First+Wheel,0,FMath::Max(0,Count-9));
            return;
        }
        if(Selected<First || Selected>=First+9) Selected=Step>0?First:First+8;
        else Selected=(Selected+Step+Count)%Count;
        First=FMath::Clamp(First,FMath::Max(0,Selected-8),Selected);
    }

    bool Hover(FVector2D Position,float Dt,bool Navigated,bool Clicked,bool Wheel=false)
    {
        const bool Moved=Last.X>=0 && !Position.Equals(Last,.2);
        Last=Position;
        if(Clicked) { Anchor.X=-1; QuietTime=0; Scrolling=false; return true; }
        if(Navigated || Wheel)
        {
            Scrolling=Wheel;
            Anchor=Position;
            QuietTime=.24f;
            return false;
        }
        QuietTime=FMath::Max(0.f,QuietTime-Dt);
        if(Scrolling && QuietTime>0) Anchor=Position;
        if(!Moved || QuietTime>0) return false;
        // Time alone never moves the highlight back under a resting hand.
        if(Anchor.X>=0 && FVector2D::DistSquared(Position,Anchor)<(Scrolling?576.:144.)) return false;
        Scrolling=false;
        Anchor.X=-1;
        return true;
    }
};
