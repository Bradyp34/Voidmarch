#pragma once
#include "VMGame.h"
#include "VMPair.h"
#include "VMSurge.h"

namespace VMPairPanel
{
// Count down to the next multiple, including progress made before the
// first Surge fired. Both counters belong to the local pilot's run.
inline FString Action(int Id,const FVMKit& K)
{
    if(Id==VMSurge::Spool)
    {
        const int Left=3-K.WeakHits%3;
        return FString::Printf(TEXT("Land %d weak hit%s"),Left,Left==1?TEXT(""):TEXT("s"));
    }
    if(Id==VMSurge::Bloom)
    {
        const int Left=3-K.Frags%3;
        return FString::Printf(TEXT("Get %d kill%s"),Left,Left==1?TEXT(""):TEXT("s"));
    }
    return VMPair::Follow(Id);
}

struct FNotice
{
    int Next=INDEX_NONE,Pair=INDEX_NONE;
    float Seconds=0;
    explicit FNotice(const AVMPilot& P)
    {
        if(P.Kit.HP<=0) return;
        Next=VMPair::Primed(P,Seconds);
        Pair=Next>=0?Next/2:VMPair::Finished(P,Seconds);
    }

    template<class R,class L,class T,class D>
    void Draw(const FVMKit& K,float Height,const R& Rect,const L& Line,const T& Label,const D& Diamond) const
    {
        using namespace VM;
        const auto& Combo=VMPair::Info(Pair);
        const float Y=Height-315;
        const bool Done=Next<0;
        const uint32 Tint=Done?Gold:VMSurge::Info(Next).Color;
        Rect(32,Y,322,54,Ink,.92f);
        Rect(32,Y,4,54,Tint);
        if(Done)
        {
            VMSurge::Glyph(Pair*2,false,54,Y+15,.46f,Line,Diamond);
            VMSurge::Glyph(Pair*2+1,false,83,Y+15,.46f,Line,Diamond);
            Label(Combo.Name,106,Y+3,20,Gold,0,161);
            Label(TEXT("COMBO"),342,Y+6,15,Mint,1,67);
            Label(Combo.Effect,46,Y+29,17,Paper,0,296);
        }
        else
        {
            VMSurge::Glyph(Next,true,63,Y+26,.61f,Line,Diamond);
            Label(Combo.Name,95,Y+4,16,Tint,0,172);
            Label(Action(Next,K),95,Y+24,20,Paper,0,247);
            Label(FString::Printf(TEXT("%.1f s"),FMath::Max(.1f,Seconds)),342,Y+4,16,Gold,1,64);
            Rect(36,Y+51,318*FMath::Clamp(Seconds/Combo.Window,0.f,1.f),3,Tint);
        }
    }
};

// The cache's symbol panel has room for both triggers. Keep the lower
// detail card free for the two independent evolution bonuses.
template<class L,class T,class D>
void Preview(int Pair,float X,float Y,const L& Line,const T& Label,const D& Diamond)
{
    using namespace VM;
    const auto& Combo=VMPair::Info(Pair);
    Label(FString(TEXT("COMBO    /    "))+FString(Combo.Name).ToUpper(),X,Y-117,25,Gold,.5f,536);
    const float Mid=Y-25;
    for(int I=0;I<2;++I)
    {
        const int Id=Pair*2+I;
        const int Sign=I?1:-1;
        const float CX=X+Sign*168;
        const uint32 C=VMSurge::Info(Id).Color;
        for(int J=0;J<32;++J)
        {
            const float Angle=J*UE_TWO_PI/32;
            const float DX=FMath::Cos(Angle),DY=FMath::Sin(Angle);
            const float Length=J%4?55.f:60.f;
            Line(CX+DX*51,Mid+DY*51,CX+DX*Length,Mid+DY*Length,C,2,J%4?.45f:1.f);
        }
        VMSurge::Glyph(Id,true,CX,Mid,1.44f,Line,Diamond);
        Line(X+Sign*72,Mid,X+Sign*108,Mid,Gold,2,.65f);
        Diamond(X+Sign*68,Mid,4,Gold);
        Label(VMPair::Follow(Id),CX,Y+40,19,C,.5f,268);
    }
    Label(FString::Printf(TEXT("Within %.0f s"),Combo.Window),X,Mid-25,20,Paper,.5f,118);
    Label(TEXT("Either order"),X,Mid+4,17,Muted,.5f,118);
    Line(X-276,Y+72,X+276,Y+72,Gold,1,.35f);
    Label(FString::Printf(TEXT("%s    /    %.0f s recharge"),Combo.Effect,VMPair::Rest),X,Y+84,21,Paper,.5f,566);
}

// Three sockets fit one pair. Show the matched powers together even
// when the third Surge comes first in the library.
template<class R,class L,class T,class D>
void Bag(const FVMKit& K,float X,float Y,const R& Rect,const L& Line,const T& Label,const D& Diamond)
{
    using namespace VM;
    int First=INDEX_NONE,Single=INDEX_NONE;
    for(int I=0;I<VMSurge::Count;++I) if(VMSurge::Owned(K,I))
    {
        if(VMSurge::Evolved(K,I)) First=I&~1;
        else Single=I;
    }
    Rect(X,Y,610,138,Ink,.96f);
    Rect(X,Y,4,138,First>=0?Gold:Mint);
    if(First<0)
    {
        Label(TEXT("RUN SURGES"),X+26,Y+11,17,Mint);
        Label(TEXT("Open a surge tab to grow it or Exchange to swap"),X+581,Y+11,16,Muted,1,396);
        int Socket=0;
        for(int I=0;I<VMSurge::Count;++I) if(VMSurge::Owned(K,I))
        {
            const auto& Surge=VMSurge::Info(I);
            const float Top=Y+42+Socket++*30;
            Label(Surge.Name,X+26,Top,18,Surge.Color,0,145);
            Label(FString(Surge.Trigger)+TEXT("   /   ")+Surge.Effect,X+184,Top,17,Paper,0,403);
        }
        if(!Socket) Label(TEXT("Take a surge at a cache. Pair two to evolve both."),X+26,Y+62,19,Muted,0,555);
        return;
    }
    const auto& Combo=VMPair::Info(First/2);
    Label(FString(TEXT("COMBO   /   "))+FString(Combo.Name).ToUpper(),X+22,Y+6,18,Gold,0,238);
    Label(FString::Printf(TEXT("Trigger both within %.0f s in either order"),Combo.Window),X+588,Y+7,16,Paper,1,319);
    for(int I=0;I<2;++I)
    {
        const int Id=First+I;
        const auto& Surge=VMSurge::Info(Id);
        const float Top=Y+32+25*I;
        VMSurge::Glyph(Id,false,X+31,Top+10,.43f,Line,Diamond);
        Label(Surge.Name,X+51,Top,17,Surge.Color,0,117);
        Label(VMPair::Follow(Id),X+176,Top,17,Paper,0,154);
        Label(Surge.Evolution,X+341,Top,16,Mint,0,247);
    }
    Rect(X+4,Y+80,606,27,Gold,.10f);
    Label(Combo.Effect,X+22,Y+83,18,Gold,0,400);
    Label(FString::Printf(TEXT("%.0f s recharge"),VMPair::Rest),X+588,Y+84,16,Muted,1,140);
    if(Single>=0)
    {
        const auto& Surge=VMSurge::Info(Single);
        VMSurge::Glyph(Single,false,X+31,Y+122,.43f,Line,Diamond);
        Label(Surge.Name,X+51,Y+112,17,Surge.Color,0,117);
        Label(FString(Surge.Trigger)+TEXT("   /   ")+Surge.Effect,X+176,Y+112,17,Paper,0,412);
    }
    else Label(TEXT("Open a surge tab to grow it or Exchange to swap"),X+22,Y+112,16,Muted,0,566);
}
}
