#pragma once
#include "VMConversion.h"
#include "VMChoiceUI.h"
#include "Camera/CameraComponent.h"

namespace VMConversionPanel
{
template<class TLine>
void Glyph(int Id,float X,float Y,uint32 Tint,TLine& Line)
{
    if(Id==VMConversion::Bank)
    {
        Line(X-12,Y-5,X,Y+5,Tint);
        Line(X,Y+5,X+12,Y-5,Tint);
        Line(X-6,Y+8,X+6,Y+8,Tint);
    }
    else
    {
        Line(X-12,Y,X,Y,Tint);
        if(Id==VMConversion::Fork)
            for(int I:{-1,1}) Line(X,Y,X+12,Y+7*I,Tint);
        else if(Id==VMConversion::Delay)
            for(int I:{0,6}) for(int J:{-1,1}) Line(X+I,Y+7*J,X+I+6,Y,Tint);
        else Line(X,Y,X+12,Y,Tint);
    }
}

template<class TPoint,class TRect,class TLabel,class TLine,class TDiamond>
void Guidance(const AVMPilot& P,float W,float H,TPoint& Point,TRect& Rect,TLabel& Label,TLine& Line,TDiamond& Diamond)
{
    const int Id=P.Kit.Conversion;
    if(Id==VMConversion::Bank && P.Aim>.82f && P.Reload<=0)
    {
        FVector Start,End;
        bool Hit=false,Weak=false;
        if(!VMConversion::Preview(P,Start,End,Hit,&Weak)) return;
        // A steep reflection can end behind the player. Project only its
        // forward segment and bound the number of dots even at grazing angles.
        const FVector Forward=P.Eye->GetForwardVector();
        const double A=(Start-P.Origin())|Forward;
        const double B=(End-P.Origin())|Forward;
        if(A<12) return;
        if(B<12)
        {
            End=FMath::Lerp(Start,End,(A-12)/(A-B));
            Hit=false;
        }
        FVector2D From,To;
        if(!Point(Start,From) || !Point(End,To)) return;
        const double Length=(To-From).Size();
        const FVector2D Step=(To-From).GetSafeNormal();
        const uint32 Tint=Weak?VM::Gold:Hit?VM::Mint:VMConversion::Color(Id);
        for(double D=17;D<FMath::Min(Length-6,360.);D+=12)
        {
            const FVector2D At=From+Step*D;
            if(At.X<5 || At.Y<5 || At.X>W-5 || At.Y>H-5) break;
            const float Alpha=1.f-float(D)/435.f;
            Rect(At.X-2,At.Y-2,4,4,VM::Ink,.75f*Alpha);
            Rect(At.X-1,At.Y-1,2,2,Tint,Alpha);
        }
        if(Hit && Length>15 && To.X>10 && To.Y>10 && To.X<W-10 && To.Y<H-10)
        {
            Diamond(To.X,To.Y,7,VM::Ink);
            Diamond(To.X,To.Y,6,Tint);
        }
    }
    if(Id!=VMConversion::Delay || P.PrimeTime<=0 || !P.State->Foes.IsValidIndex(P.PrimeFoe) ||
        P.State->Foes[P.PrimeFoe].HP<=0) return;
    const uint32 Tint=VMConversion::Color(Id);
    const float X=W*.5f,Y=H*.5f+46;
    const VMChoiceUI::TPaint HUD(Rect,Line,Label,0.f);
    HUD.Tile(X-92,Y,184,27,VMChoiceUI::Deep,5,.93f);
    Label(P.PrimeWeak?TEXT("Repeat weak hit"):TEXT("Repeat body hit"),X-83,Y+3,16,Tint,0,119);
    Label(FString::Printf(TEXT("%.1fs"),FMath::Max(.1f,P.PrimeTime)),X+83,Y+3,16,VM::Paper,1,37);
    Rect(X-87,Y+25,179*FMath::Clamp(P.PrimeTime/VMConversion::PairTime,0.f,1.f),2,Tint);

    // Mark the actual animated zone without covering its center or leaking
    // an enemy's movement once it gets behind solid cover.
    if(!P.State->Puppets.IsValidIndex(P.PrimeFoe)) return;
    const auto& Puppet=P.State->Puppets[P.PrimeFoe];
    if(!Puppet.Actor.IsValid()) return;
    const FVector Spot=P.PrimeWeak?Puppet.Model.WeakSpot():Puppet.Model.Core();
    FVector2D Q;
    if(!Point(Spot,Q) || !P.State->Clear(P.Origin(),Spot)) return;
    for(int I:{-1,1})
    {
        const double Edge=Q.X+I*19;
        for(int J:{-1,1})
        {
            Line(Edge,Q.Y,Edge+I*6,Q.Y+J*7,VM::Ink,4);
            Line(Edge,Q.Y,Edge+I*6,Q.Y+J*7,Tint,2);
        }
    }
}

// Local coordinates are shared by all four firing diagrams. A held frame
// still shows the complete trajectory when motion has been disabled.
template<class TRect,class TLine,class TLabel,class TDiamond>
void Diagram(int Id,float X,float Y,float Time,TRect& Rect,TLine& Line,TLabel& Label,TDiamond& Diamond)
{
    using namespace VM;
    const bool Banked=Id==VMConversion::Bank;
    const bool Split=Id==VMConversion::Fork;
    const bool Timed=Id==VMConversion::Delay;
    const uint32 Tint=VMConversion::Color(Id);
    const float Phase=Time<0?.69f:FMath::Fmod(Time,2.4f)/2.4f;
    const float Axis=Banked?72.f:125.f;
    auto Pen=[&](float A,float B,float C,float D,uint32 Tone,float Width=2.f,float Opacity=1.f)
    {
        Line(X+A,Y+B,X+C,Y+D,Tone,Width,Opacity);
    };
    auto Shot=[&](float A,float B,float C,float D,float T)
    {
        Pen(A,B,C,D,VMChoiceUI::Well,8);
        Pen(A,B,C,D,Tint,2,.67f);
        if(T<0 || T>1) return;
        const float Trail=FMath::Max(0.f,T-.19f);
        const float F=FMath::Lerp(A,C,T),G=FMath::Lerp(B,D,T);
        Pen(FMath::Lerp(A,C,Trail),FMath::Lerp(B,D,Trail),F,G,Tint,5);
        Pen(FMath::Lerp(A,C,Trail),FMath::Lerp(B,D,Trail),F,G,Paper,2);
        Diamond(X+F,Y+G,4,Paper);
    };
    auto Drone=[&](float A,float B,float Burst)
    {
        const float Flare=FMath::Clamp(1-Burst*4,0.f,1.f);
        const bool Impact=Burst>=0 && Burst<.25f;
        const uint32 Face=Impact?Tint:0xBBD1DF;
        // Split nacelles with a floating core, optic and ceramic brow.
        for(int I:{-1,1})
        {
            Pen(A+I*16,B+14,A+I*25,B-8,0x020A12,13);
            Pen(A+I*16,B+13,A+I*25,B-9,0x41617B,9);
            Pen(A+I*23,B-5,A+I*28,B-17,Face,5);
            Pen(A+I*15,B+19,A+I*13,B+24,Tint,3);
            Pen(A,B-19,A+I*14,B-12,Face,6);
            Pen(A,B+17,A+I*11,B+9,0x577894,5);
            Pen(A+I*7,B+7,A+I*14,B-8,Face,5);
        }
        Rect(X+A-14,Y+B-10,28,17,0x07101D);
        Pen(A-9,B,A+9,B,Impact?Paper:Red,4);
        if(Impact)
        {
            for(int I=0;I<8;++I)
            {
                const float U=FMath::Cos(I*PI/4.f),V=FMath::Sin(I*PI/4.f);
                Pen(A+U*29,B+V*29,A+U*(29+16*Flare),B+V*(29+16*Flare),Tint,2,Flare);
            }
        }
    };
    // The emitter follows the incoming vector, including on bank shots.
    const FVector2D Origin(112,Axis),AxisX=Banked?FVector2D(184,195-Axis).GetSafeNormal():FVector2D(1,0);
    const FVector2D AxisY(-AxisX.Y,AxisX.X);
    auto Part=[&](double A,double B,double C,double D,uint32 Tone,float Width)
    {
        const FVector2D E=Origin+AxisX*A+AxisY*B,F=Origin+AxisX*C+AxisY*D;
        Pen(E.X,E.Y,F.X,F.Y,Tone,Width);
    };
    Part(-46,7,-53,32,Ink,19);
    Part(-46,7,-53,32,0x456785,11);
    Part(-72,6,-83,28,Ink,16);
    Part(-83,-3,-23,-3,Ink,34);
    Part(-86,-8,-25,-8,0x8DAFC4,17);
    Part(-78,-11,-38,-11,Paper,6);
    Part(-74,4,-38,4,Tint,4);
    Part(-53,-15,-47,-23,0x6387A6,6);
    Part(-49,-22,-32,-22,Paper,6);
    Part(-30,0,0,0,0x2F4A62,16);
    Part(-27,-4,-3,-4,0xADC6D4,5);
    Part(-6,-10,-6,10,Tint,4);
    if(Banked)
    {
        for(int I=-5;I<=5;++I) Pen(290+I*13,210,298+I*13,201,Muted,3,.48f);
        Pen(215,196,377,196,Paper,4);
        Shot(112,Axis,296,195,Phase/.39f);
        Shot(296,195,480,Axis,(Phase-.39f)/.39f);
        Diamond(X+296,Y+195,7,Tint);
        Drone(480,Axis,Phase-.78f);
        Label(TEXT("180%"),X+480,Y+124,21,Tint,.5f);
    }
    else if(Split)
    {
        Shot(112,Axis,280,Axis,Phase/.4f);
        for(int I:{-1,1})
        {
            const float B=Axis+I*70;
            Shot(280,Axis,442,B,(Phase-.4f)/.38f);
            Drone(442,B,Phase-.78f);
            Label(TEXT("60%"),X+499,Y+B-12,20,Tint,0,55);
        }
        Drone(280,Axis,Phase-.4f);
        Label(TEXT("12 m"),X+357,Y+Axis-11,17,Paper,.5f);
    }
    else
    {
        Shot(112,Axis,444,Axis,Phase/(Timed?.26f:.72f));
        if(Timed)
        {
            Shot(112,Axis,444,Axis,(Phase-.38f)/.26f);
            Label(TEXT("2 hits"),X+239,Y+Axis-41,20,Tint,.5f);
            Label(TEXT("+125% after 0.35 s"),X+444,Y+188,20,Tint,.5f,220);
            const float Radius=42+12*FMath::Clamp((Phase-.64f)/.21f,0.f,1.f);
            Diamond(X+444,Y+Axis,Radius,Tint);
            Diamond(X+444,Y+Axis,Radius+5,Phase>=.85f?Paper:0x785487);
        }
        Drone(444,Axis,Phase-(Timed?(Phase<.64f?.26f:Phase<.85f?.64f:.85f):.72f));
    }
}

template<class TRect,class TLine,class TLabel,class TDiamond>
void Details(const AVMPilot& P,float W,float H,int Id,bool InArchive,float Time,
    TRect& Rect,TLine& Line,TLabel& Label,TDiamond& Diamond)
{
    using namespace VM;
    const auto R=P.ViewRun();
    const bool Hidden=InArchive && VMConversion::Hidden(R,Id);
    const bool Normal=Id==VMConversion::Stock;
    const int Active=P.Kit.Conversion;
    const uint32 Tone=Hidden?Muted:VMConversion::Color(Id);
    const float L=(W+694)*.5f-312,T=(H-670)*.5f;
    // Allow space below the extra conversion row on six-room routes.
    const float Offset=!InArchive && R.ShortVisit()?34.f:0.f;
    const VMChoiceUI::TPaint UI(Rect,Line,Label,P.Shake>0?Time:0.f);
    UI.Tile(48,399+Offset,595,91,VMChoiceUI::Panel,12);
    Rect(48,399+Offset,4,79,InArchive?Ice:VMConversion::Color(Active));
    if(InArchive)
    {
        int Seen=0;
        for(int I=1;I<=3;++I) if(!VMConversion::Hidden(R,I)) ++Seen;
        Label(TEXT("GUN CONVERSIONS"),68,411,16,Ice);
        Label(FString::Printf(TEXT("%d of 3 field tested"),Seen),68,446,24,Paper,0,345);
        for(int I=0;I<3;++I) Rect(440+62*I,454,54,8,I<Seen?Ice:VMChoiceUI::Edge);
        Label(TEXT("Visit the fabricator after clearing a depot."),49,518,20,Paper,0,590);
        Label(TEXT("Install a conversion, then fire in combat to record it here."),49,550,18,Muted,0,590);
    }
    else
    {
        const uint32 Fitted=VMConversion::Color(Active);
        Label(TEXT("INSTALLED"),68,411+Offset,16,Fitted);
        Glyph(Active,83,459+Offset,Fitted,Line);
        Label(VMConversion::Name(Active),110,442+Offset,25,Paper,0,271);
        Label(P.Kit.Arm().Name,622,448+Offset,19,Muted,1,232);
        Label(TEXT("One conversion changes every gun you carry this run."),49,516+Offset,20,Paper,0,591);
        Label(TEXT("Swap for free at any cleared depot."),49,548+Offset,18,Muted,0,591);
        Label(TEXT("Choose Standard to remove your conversion."),49,576+Offset,18,Muted,0,591);
        if(!Normal && VMConversion::Hidden(R,Id))
            Label(TEXT("Fire in combat to add this conversion to the Archive."),49,610+Offset,18,Ice,0,591);
        if(!R.ShortVisit() && Active!=VMConversion::Stock && Active!=VMConversion::Option(R,0) && Active!=VMConversion::Option(R,1))
            Label(FString::Printf(TEXT("Switching removes %s. You can't reinstall it here."),VMConversion::Name(Active)),
                49,657,18,Gold,0,591);
    }
    UI.Frame(L,T,624,631,Tone,false);
    Rect(L,T,161,4,Tone);
    UI.Spark(L+161,T+2,8,Tone);
    Label(InArchive?TEXT("GUN CONVERSIONS"):TEXT("SHOT PREVIEW"),L+28,T+21,16,Tone,0,390);
    Label(Hidden?TEXT("Unidentified"):VMConversion::Name(Id),L+26,T+45,36,Paper,0,504);
    if(!Hidden)
    {
        Glyph(Id,L+575,T+62,Tone,Line);
        const float Span=InArchive?131.f:Active==Id?114.f:76.f;
        UI.Cap(InArchive?TEXT("FIELD TESTED"):Active==Id?TEXT("INSTALLED"):TEXT("FREE"),L+596-Span,T+14,Span,Tone,true);
    }
    const float X=L+28,Y=T+109;
    Rect(X,Y,568,250,VMChoiceUI::Deep);
    for(int I=1;I<16;++I) Rect(X+35.5f*I,Y,1,250,VMChoiceUI::Edge,.55f);
    for(int I=1;I<7;++I) Rect(X,Y+35.7f*I,568,1,VMChoiceUI::Edge,.55f);
    for(int I:{0,1}) for(int J:{0,1})
    {
        const float A=X+568*I,B=Y+250*J;
        Line(A,B,A+13*(1-2*I),B,Tone);
        Line(A,B,A,B+13*(1-2*J),Tone);
    }
    if(Hidden)
    {
        UI.Sun(X+284,Y+125,90,Muted,false);
        Diamond(X+284,Y+125,79,VMChoiceUI::Edge);
        Diamond(X+284,Y+125,70,Muted);
        Label(TEXT("?"),X+284,Y+86,64,Muted,.5f);
        Label(TEXT("NO FIRING DATA"),X,T+388,17,Muted);
        Label(TEXT("Try a new shot pattern on your next run."),X,T+420,22,Paper,0,562);
        return;
    }
    Diagram(Id,X,Y,P.Shake>0?Time:-1.f,Rect,Line,Label,Diamond);
    UI.Tile(X-6,T+371,580,72,VMChoiceUI::Well,6);
    UI.Tile(X-6,T+448,580,72,VMChoiceUI::Well,6);
    Label(Normal?TEXT("DIRECT FIRE"):TEXT("SHOT EFFECT"),X+7,T+381,16,Tone,0,257);
    if(!Normal) Label(TEXT("Once per trigger"),X+559,T+381,16,Muted,1,248);
    Label(VMConversion::Benefit(Id),X+7,T+408,21,Paper,0,553);
    Label(Normal?TEXT("CONVERSION"):TEXT("TRADE-OFF"),X+7,T+458,16,Normal?Muted:Gold,0,553);
    Label(VMConversion::Cost(Id),X+7,T+484,21,Paper,0,553);
    Line(X,T+531,X+568,T+531,Muted,1,.32f);
    const TCHAR* Tip=Id==VMConversion::Bank?TEXT("Aim down sights at scenery to preview the bounce."):
        Id==VMConversion::Fork?TEXT("Target the middle of a pack. Both paths need a clear line."):
        Id==VMConversion::Delay?TEXT("Match the marked zone on the same enemy before time runs out."):
        TEXT("Restore full direct damage with any gun.");
    Label(Tip,X,T+549,19,Tone,0,568);
    const TCHAR* Fine=Id==VMConversion::Bank?TEXT("Green marks a predicted hit. Gold marks a weak spot."):
        Id==VMConversion::Fork?TEXT("The two extra shots cannot hit the original target."):
        Id==VMConversion::Delay?TEXT("Hitting a different enemy or zone starts a new pair. Swapping guns resets it."):
        TEXT("You can install either conversion again at this depot.");
    Label(Fine,X,T+579,17,Muted,0,568);
}
}
