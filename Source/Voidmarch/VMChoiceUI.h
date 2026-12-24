#pragma once
#include "VMData.h"

// Shared framing for run decisions. Coordinates come from each screen's
// existing hit rectangles, including the offset on ultrawide displays.
namespace VMChoiceUI
{
constexpr uint32 Panel=0x1A1D36, Deep=0x0B0D1D, Edge=0x44445F, Well=0x242842;
template<class R,class L,class T>
struct TPaint
{
    const R& Rect;
    const L& Pen;
    const T& Label;
    const float Time;
    TPaint(const R& InRect,const L& InLine,const T& InLabel,float Clock)
        :Rect(InRect),Pen(InLine),Label(InLabel),Time(Clock){}

    // Cut opposing corners. Solid bands avoid translucent triangle seams.
    void Tile(float X,float Y,float W,float H,uint32 C,int Cut=8,float Alpha=1) const
    {
        Rect(X,Y+Cut,W,H-2*Cut,C,Alpha);
        for(int I=0;I<Cut;++I)
        {
            Rect(X,Y+I,W-Cut+I,1,C,Alpha);
            Rect(X+Cut-I,Y+H-I-1,W-Cut+I,1,C,Alpha);
        }
    }

    void Spark(float X,float Y,float Size,uint32 C) const
    {
        Pen(X-Size*.72f,Y,X+Size*.72f,Y,C,1.5f);
        Pen(X,Y-Size,X,Y+Size,C,1.8f);
        for(int I:{-1,1}) for(int J:{-1,1})
            Pen(X+I*Size*.4f,Y,X,Y+J*Size*.6f,C,1.6f);
    }

    // The frame, pointer and keycap all signal focus without relying on hue.
    void Frame(float X,float Y,float W,float H,uint32 C,bool On,bool Pointer=false) const
    {
        Tile(X+4,Y+6,W,H,Deep,15,.76f);
        Tile(X,Y,W,H,On?C:Edge,15);
        const float Inset=On?3.f:1.5f;
        Tile(X+Inset,Y+Inset,W-2*Inset,H-2*Inset,On?Well:Panel,14);
        if(!On) return;
        Tile(X+4,Y+4,W-8,H-8,C,12,.055f);
        const float Glow=FMath::Sin(Time*3);
        Pen(X+W-26,Y+2,X+W-2,Y+26,C,3);
        Pen(X+2,Y+H-26,X+26,Y+H-2,C,3);
        if(Pointer)
        {
            const float A=X-15-Glow*2.5f,B=Y+H*.5f;
            Pen(A-7,B-12,A+5,B,C,5);
            Pen(A+5,B,A-7,B+12,C,5);
            Rect(X-1,B-25,6,50,C);
        }
        else
        {
            const float Mid=X+.5f*W;
            Rect(Mid-48,Y-2,96,6,C);
            Spark(Mid,Y+1,10+Glow*2,VM::Paper);
        }
    }

    void Cap(const FString& Text,float X,float Y,float W,uint32 C=VM::Paper,bool Lit=false) const
    {
        Tile(X,Y+2,W,30,Lit?Deep:Edge,5);
        Tile(X,Y,W,30,Lit?C:0x30334E,5);
        Label(Text,X+W*.5f,Y+4,17,Lit?VM::Ink:C,.5f,W-9);
    }

    void Key(const FString& Button,const FString& Action,float X,float Y,float W,float Span) const
    {
        Cap(Button,X,Y,W);
        Label(Action,X+W+11,Y+3,19,VM::Paper,0,Span-W-11);
    }

    void Button(const FString& KeyName,const FString& Verb,float X,float Y,float W,float H,uint32 C,bool Primary) const
    {
        Tile(X+2,Y+4,W,H,Deep,10);
        Tile(X,Y,W,H,Primary?C:Well,10);
        const float Span=KeyName.Len()>3?79:KeyName.Len()>1?58:34;
        const float Top=Y+(H-30)*.5f;
        Tile(X+17,Top,Span,30,Deep,5);
        Label(KeyName,X+17+Span*.5f,Top+4,17,Primary?C:VM::Paper,.5f,Span-10);
        Label(Verb,X+W*.5f+Span*.5f+5,Y+(H-30)*.5f,24,Primary?VM::Ink:VM::Paper,.5f,W-Span-55);
    }

    void Header(const FString& Eyebrow,const FString& Title,const FString& Body,float X,float Y) const
    {
        Label(Eyebrow,X+49,Y+24,18,VM::Gold,0,745);
        Label(Title,X-2,Y+54,48,VM::Paper,0,813);
        Label(Body,X+2,Y+110,20,VM::Paper,0,815);
    }

    // Radial accents on the icon face, kept clear of names and descriptions.
    void Sun(float X,float Y,float Radius,uint32 C,bool On) const
    {
        const float Turn=On?.07f*Time:0;
        for(int I=0;I<24;++I)
        {
            const float Angle=UE_TWO_PI*I/24+Turn;
            const float DX=FMath::Cos(Angle),DY=FMath::Sin(Angle);
            const float Size=I%6==0?1.19f:I%3==0?1.11f:1.035f;
            Pen(X+Radius*DX,Y+Radius*DY,X+Radius*DX*Size,Y+Radius*DY*Size,
                On && I%3==0?C:Edge,I%6==0?3:1.7f);
        }
    }
};
}
