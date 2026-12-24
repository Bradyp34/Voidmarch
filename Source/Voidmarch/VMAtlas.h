#pragma once
#include "VMGame.h"

namespace VMAtlas
{
// Small orbital portraits. Keep the terminator and the rim clipped to a sphere
// while the coast, gas bands and craters differ between destinations.
template<class BoxFn,class LineFn>
void Globe(int32 Id,float X,float Y,const BoxFn& Rect,const LineFn& Line)
{
    const auto& Body=VMTravel::Place(Id);
    const bool Gas=Id==9 || Id==8;
    for(int I=-25;I<=25;++I)
    {
        const float Span=FMath::Sqrt(650.f-I*I);
        const float A=X-Span,B=X+Span;
        const float Wave=FMath::Sin(.21f*I+Id)*6+FMath::Sin(.56f*I+2*Id)*3.f;
        const float Ridge=FMath::Clamp(X+Wave-I*.3f,A,B);
        const float Edge=FMath::Clamp(Ridge+11+Wave*.5f,A,B);
        const bool Stripe=Gas && FMath::Sin(I*.65f+Id)>.25f;
        Rect(A,Y+I,2*Span,1.25f,Stripe?Body.Land:Body.Water);
        if(!Gas && Edge>Ridge) Rect(Ridge,Y+I,Edge-Ridge,1.25f,Body.Land);
        if(I<-20 || I>21) Rect(A,Y+I,2*Span,1.25f,VM::Paper,.35f);
        Rect(A,Y+I,(.8f+.018f*I)*Span,1.25f,0x100E25,.64f);
        Rect(B-2.1f,Y+I,2,1.25f,Body.Tint);
    }
    if(Id==1 || Id==4 || Id==7 || Id==9)
        for(int D=0;D<(Gas?1:5);++D)
        {
            const float Cx=X+FMath::Cos(D*2.4f)*13.f,Cy=Y+FMath::Sin(D*2.4f)*15.f;
            for(int I=-4;I<5;++I)
            {
                const float S=FMath::Sqrt(20.f-I*I);
                Rect(Cx-S,Cy+I,2*S,1.25f,Id==7?0xFF6326:0x101431,.74f);
                if(Id==7 && FMath::Abs(I)<2) Rect(Cx-2,Cy+I,4,1.5f,0xFFF29D);
            }
        }
    if(Id==4 || Id==8 || Id==5)
    {
        Line(X-32,Y+14,X+32,Y-10,Body.Tint,2.2f);
        Line(X-26,Y+16,X+22,Y-2,VM::Paper,1.f);
    }
    if(Id==6 || Id==3)
    {
        Line(X+3,Y-25,X-5,Y-3,VM::Paper,2.5f);
        Line(X-5,Y-3,X+7,Y+6,Body.Tint,3);
        Line(X+7,Y+6,X+3,Y+23,VM::Paper,2);
        Line(X+4,Y+5,X+21,Y-6,Body.Tint,2);
    }
    if(Id==5)
        for(int I=0;I<8;++I)
        {
            const float T=I*UE_PI*.25f;
            Rect(X+FMath::Cos(T)*31-1,Y+FMath::Sin(T)*31-1,3,3,VM::Gold);
        }
}

template<class Brush,class BoxFn,class LineFn,class LabelFn>
void Panel(const FVMRun& R,float W,float H,int Selected,const Brush& UI,const BoxFn& Rect,
    const LineFn& Line,const LabelFn& Label)
{
    using namespace VM;
    constexpr float Width=656;
    const float X=(W+694-Width)*.5f,Y=(H-700)*.5f;
    const bool Resume=Selected==VMTravel::Stops;
    const bool Linear=Resume && !R.Branched();
    const int Focus=Resume?R.SavedWorld:Selected;
    UI.Plate(X,Y,Width,700,0x312348,0x0C1024,20);
    for(int I=0;I<96;++I)
        Rect(X+15+(I*137)%621,Y+15+((I+17)*67)%664,I%3?1:2,I%3?1:2,Paper,.40f);
    Label(Resume?TEXT("SAVED EXPEDITION"):TEXT("DESTINATION ATLAS"),X+27,Y+22,18,Gold);
    int Seen=0;
    for(int Id=0;Id<VMTravel::Count;++Id) Seen+=(R.Visited>>Id)&1;
    Label(FString::Printf(TEXT("%d of %d visited"),Seen,VMTravel::Count),X+630,Y+22,18,Mint,1,220);
    Label(Resume?TEXT("Continue on the same route."):TEXT("One destination per stop, chosen at launch."),X+27,Y+51,21,Paper,0,598);
    Line(X+46,Y+137,X+46,Y+577,Muted,2,.37f);
    for(int I=0;I<VMTravel::Stops;++I)
    {
        const float Mid=Y+133+88*I;
        const bool Active=Focus==I;
        const bool Open=I<=R.Furthest;
        const bool Known=Linear || (Resume && I<=Focus);
        const bool Pair=!Known && VMTravel::Paired(I);
        const uint32 Cue=Active?Gold:Open?Ice:Muted;
        UI.Plate(X+22,Mid-19,48,38,Active?Gold:0x252844,Active?0xE37F3C:0x191C35,8);
        Label(FString::Printf(TEXT("%02d"),I+1),X+46,Mid-12,20,Active?Ink:Cue,.5f);
        for(int Slot=0;Slot<=int(Pair);++Slot)
        {
            const int Id=Known?R.DestinationAt(I):VMTravel::Pools[I][Slot];
            const auto& Body=VMTravel::Place(Id);
            const float L=X+84+279*Slot,Span=Pair?268:547;
            const bool Won=(R.Conquered&(1<<Id))!=0,Found=(R.Visited&(1<<Id))!=0;
            const uint32 Tint=Open?Body.Tint:Muted;
            UI.Plate(L,Mid-38,Span,76,Active?0x393052:0x24243E,Active?0x24243D:0x151729,10);
            if(Active) Rect(L,Mid-27,3,54,Gold);
            Globe(Id,L+41,Mid,Rect,Line);
            Label(Body.Name,L+83,Mid-26,22,Open?Paper:Muted,0,Span-104);
            Label(Open?FString(Elements[Body.Element]):TEXT("Locked"),L+83,Mid+5,16,Tint,0,92);
            Label(Won?TEXT("Cleared"):Found?TEXT("Visited"):Open?TEXT("New"):TEXT(""),L+Span-14,Mid+5,16,Won?Mint:Found?Ice:Muted,1,78);
            if(!Pair) Label(Body.Region,L+224,Mid-23,17,Muted,0,273);
        }
    }
    Line(X+27,Y+629,X+629,Y+629,Muted,1,.32f);
    Label(Focus>R.Furthest?FString::Printf(TEXT("Defeat the final boss at stop %d to go farther."),Focus):
        Resume?FString::Printf(TEXT("Resume at %s in room %d."),R.StopName(Focus),R.SavedLeg):
        FString(TEXT("Six rooms per stop. Fight a boss in rooms 3 and 6.")),X+27,Y+650,19,Focus>R.Furthest?Gold:Paper,0,596);
}
}
