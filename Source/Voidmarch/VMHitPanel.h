#pragma once
#include "VMGame.h"

namespace VMHitPanel
{
// Reserve the whole rise of each number. A short float should never push a
// second number out of its lane, or make it jump across the sight.
struct FSlot
{
    float X,Y,Half;
    int32 Target;
    bool Indirect;
};

struct FLayout
{
    static constexpr int32 Limit=6;
    TArray<FSlot,TInlineAllocator<Limit>> Used;
    float W,H,X,Y,Keep;
    TConstArrayView<FVector2D> Labels;

    FLayout(float Width,float Height,float MidX,float MidY,float Aim,TConstArrayView<FVector2D> Markers):
        W(Width),H(Height),X(MidX),Y(MidY),Keep(35+21*Aim),Labels(Markers){}

    bool Free(float A,float B,float Half) const
    {
        if(A-Half<12 || A+Half>W-12 || B<36 || B>H-72) return false;
        if(FMath::Abs(A-X)<Keep+Half && FMath::Abs(B-Y)<Keep+21) return false;
        if(A-Half<452 && B<331) return false; // Objective and trial
        if(A+Half>W-365 && B<435) return false; // Map and crown
        if(A-Half<310 && B>H-404) return false;
        if(A+Half>W-355 && B>H-315) return false;
        if(FMath::Abs(A-X)<Half+212 && B<170) return false; // Boss
        for(const auto& V:Labels)
            if(FMath::Abs(V.X-A)<Half+107 && FMath::Abs(V.Y+16-B)<47) return false;
        for(const auto& S:Used)
            if(FMath::Abs(S.X-A)<Half+S.Half+5 && FMath::Abs(S.Y-B)<42) return false;
        return true;
    }

    bool Occupied(int32 Target,bool Indirect) const
    {
        for(const auto& S:Used)
            if(S.Target==Target && S.Indirect==Indirect) return true;
        return false;
    }

    bool Place(const FVector2D& Q,float Half,int32 Target,bool Indirect)
    {
        if(Used.Num()==Limit || Q.X<0 || Q.Y<0 || Q.X>=W || Q.Y>=H) return false;
        if(Occupied(Target,Indirect)) return false;
        // Prefer the outside shoulder. At the crosshair, small variations in
        // pellet impacts should keep the number on the same side.
        const float Side=Q.X<X-28?-1.f:1.f;
        for(float Row:{-15.f,30.f,-60.f})
            for(float Dir:{Side,-Side})
            {
                const float B=float(Q.Y)+Row;
                float A=float(Q.X)+Dir*(18+Half);
                if(FMath::Abs(B-Y)<Keep+21 && FMath::Abs(A-X)<Keep+Half)
                    A=X+Dir*(Keep+Half+1);
                if(FMath::Abs(A-Q.X)>Half+90 || !Free(A,B,Half)) continue;
                Used.Add(FSlot{A,B,Half,Target,Indirect});
                return true;
            }
        return false;
    }
};

// Separate symbols carry the defensive state and the outcome. A lethal
// critical can still show a broken shield alongside the elimination mark.
template<class TLine>
void Symbols(const VMHit::FNumber& Hit,float Left,float Right,float Y,float Alpha,TLine& Line)
{
    using namespace VM;
    for(int Pass=0;Pass<2;++Pass)
    {
        auto Stroke=[&](float X,float A,float B,float C,float D,uint32 Tint,float Width=2)
        {
            Line(X+A,Y+B,X+C,Y+D,Pass?Tint:Ink,Width+(Pass?0:2.7f),Alpha);
        };
        if(Hit.Broken) Stroke(Left,-2,5,2,-6,Paper,1.7f);
        for(float Sign:{-1.f,1.f})
        {
            if(Hit.Broken || Hit.Shield)
            {
                // A split crest separates visibly as soon as the shield falls.
                const float Gap=Hit.Broken?3.f:0.f;
                const float Edge=Gap+5;
                Stroke(Left,Gap*Sign,-7,Edge*Sign,-5,Ice);
                Stroke(Left,Edge*Sign,-5,Edge*Sign,2,Ice);
                Stroke(Left,Edge*Sign,2,Gap*Sign,7,Ice);
            }
            else if(Hit.Armor && !Hit.Kill)
            {
                for(int Rise:{-3,2}) Stroke(Left,0,Rise+3,Sign*6,Rise,Gold,2.5f);
            }
            if(Hit.Kill)
                Stroke(Right,-6,-6*Sign,6,6*Sign,Red,3.f);
            else if(Hit.Weak)
            {
                // Four-point flare. The digits retain their elemental tint.
                Stroke(Right,0,9*Sign,2,2*Sign,Gold);
                Stroke(Right,0,9*Sign,-2,2*Sign,Gold);
                Stroke(Right,7*Sign,0,0,0,Gold,3);
            }
        }
    }
}

template<class TRect,class TLine,class TLabel,class TPoint>
void Draw(const AVMPilot& P,float W,float H,float X,float Y,TRect&,TLine& Line,TLabel& Label,
          TPoint& Point,TConstArrayView<FVector2D> Labels={})
{
    using namespace VM;
    if(!P.State || !P.IsLocallyControlled() || P.Kit.HP<=0) return;
    const float Motion=FMath::Clamp(P.Shake,0.f,1.f);
    if(P.HitMark>0)
    {
        const float Alpha=FMath::Min(1.f,P.HitMark*2.8f);
        const float Inner=9.f+3.f*Motion*FMath::Square(P.HitMark);
        const float Edge=Inner+(P.Crit?8.f:6.f);
        for(int A:{-1,1}) for(int B:{-1,1})
        {
            Line(X+Inner*A,Y+Inner*B,X+Edge*A,Y+Edge*B,Ink,4,Alpha*.88f);
            Line(X+Inner*A,Y+Inner*B,X+Edge*A,Y+Edge*B,P.Crit?Gold:Paper,2.1f,Alpha);
        }
    }
    if(P.HitNumbers.IsEmpty()) return;

    // New direct hits get first choice. Background damage can occupy one
    // more lane per enemy, never a stack of overlapping burn ticks.
    TArray<int32,TInlineAllocator<16>> Order;
    for(int32 I=0;I<P.HitNumbers.Num();++I)
    {
        const auto& Hit=P.HitNumbers[I];
        if(Hit.Age>=0 && Hit.Age<VMHit::Life && Hit.Damage>0) Order.Add(I);
    }
    Order.Sort([&](int32 A,int32 B)
    {
        const auto& L=P.HitNumbers[A];
        const auto& R=P.HitNumbers[B];
        const bool BackL=L.Periodic || L.Secondary,BackR=R.Periodic || R.Secondary;
        if(BackL!=BackR) return !BackL;
        if(L.Age!=R.Age) return L.Age<R.Age;
        return L.Damage>R.Damage;
    });
    FLayout Layout(W,H,X,Y,P.Aim,Labels);
    const FVector Eye=P.Origin();
    for(int32 I:Order)
    {
        const auto& Hit=P.HitNumbers[I];
        const bool Indirect=Hit.Periodic || Hit.Secondary;
        // Skip repeated line-of-sight traces from automatic fire.
        if(Layout.Occupied(Hit.Target,Indirect)) continue;
        FVector2D Q;
        if(!Point(Hit.At,Q) || Q.X<0 || Q.Y<0 || Q.X>=W || Q.Y>=H || !P.State->Clear(Eye,Hit.At)) continue;
        const bool Strong=Hit.Weak || Hit.Broken || Hit.Kill;
        const FString Text=FString::FromInt(FMath::Max(1,FMath::RoundToInt(Hit.Damage)));
        const float Size=Strong?28.f:Indirect?19.f:24.f;
        const float Span=(Size+3)*.54f*Text.Len();
        const float Before=Hit.Broken || Hit.Shield || (Hit.Armor && !Hit.Kill)?23.f:0.f;
        const float After=Hit.Weak || Hit.Kill?21.f:0.f;
        const float Half=(Span+Before+After)*.5f+2;
        if(!Layout.Place(Q,Half,Hit.Target,Indirect)) continue;
        const auto& Slot=Layout.Used.Last();
        const float T=Hit.Age/VMHit::Life;
        const float Alpha=(1.f-FMath::SmoothStep(.69f,1.f,T))*(Indirect && !Strong && !P.HighContrast?.84f:1.f);
        const float Mid=Slot.X+(Before-After)*.5f;
        const float Top=Slot.Y+Motion*(6-12*T);
        const float Height=Size+3*Motion*(1-FMath::SmoothStep(0.f,.14f,Hit.Age));
        const uint32 Tint=Hit.Element>=0 && Hit.Element<int32(UE_ARRAY_COUNT(Tints))?Tints[Hit.Element]:Paper;
        Symbols(Hit,Mid-Span*.5f-12,Mid+Span*.5f+10,Top,Alpha,Line);
        Label(Text,Mid,Top-Height*.56f,Height,Tint,.5f,Span,Alpha,true);
        if(Layout.Used.Num()==FLayout::Limit) break;
    }
}

#if !UE_BUILD_SHIPPING
inline bool Test()
{
    for(float Scale:{.85f,1.f,1.15f}) for(float Aim:{0.f,1.f})
    {
        const float W=1440/Scale,H=810/Scale,X=W*.5f,Y=H*.5f;
        const FVector2D Markers[]={{X,Y-93}};
        FLayout Layout(W,H,X,Y,Aim,Markers);
        if(Layout.Place({-1,Y},36,0,false) || Layout.Place({W+1,Y},36,0,false) ||
           !Layout.Place({X,Y},48,0,false) || Layout.Place({X,Y},48,0,false) ||
           !Layout.Place({X,Y},24,0,true)) return false;
        for(int I=0;I<16;++I)
            Layout.Place({X+(I%4-1.5)*85,Y+(I/4-1.5)*48},32,I+1,false);
        if(Layout.Used.Num()!=FLayout::Limit) return false;
        for(int I=0;I<Layout.Used.Num();++I)
        {
            const auto& A=Layout.Used[I];
            if(FMath::Abs(A.X-X)<A.Half+Layout.Keep && FMath::Abs(A.Y-Y)<Layout.Keep+21) return false;
            for(int J=0;J<I;++J)
            {
                const auto& B=Layout.Used[J];
                if(FMath::Abs(A.X-B.X)<A.Half+B.Half && FMath::Abs(A.Y-B.Y)<42) return false;
            }
        }
    }
    return true;
}
#endif
}
