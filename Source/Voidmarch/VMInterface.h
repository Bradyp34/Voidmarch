#pragma once
#include "VMGame.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "Styling/CoreStyle.h"
#include "Engine/Engine.h"

// Geometry is authored in the same units as the input regions. A screen can
// change DPI without rebuilding textures or moving a button's hit area.
namespace VMUI
{
using V=FVector2D;
inline constexpr uint32 Deep=0x0C0E1D, Slate=0x20233C, Edge=0x464962, Glow=0x9C93FA;
inline FLinearColor Pigment(uint32 RGB,float Alpha=1)
{
    FLinearColor C=FLinearColor::FromSRGBColor(FColor(uint8(RGB>>16),uint8(RGB>>8),uint8(RGB),255));
    C.A=Alpha;
    return C;
}

struct FBrush
{
    UCanvas* Canvas;
    float U;
    bool Contrast;
    float Beat;

    void Plate(float L,float T,float W,float H,uint32 Start,uint32 End,float Cut=10) const
    {
        if(W<1 || H<1) return;
        const float D=FMath::Min3(Cut,H*.42f,W*.42f);
        const V Points[]={{L,T+D},{L+D,T},{L+W,T},{L+W,T+H-D},{L+W-D,T+H},{L,T+H}};
        TArray<FCanvasUVTri> Mesh;
        Mesh.Reserve(4);
        const auto A=Pigment(Start),B=Pigment(End);
        auto Shade=[&](V P){return FMath::Lerp(A,B,float(((P.X-L)/W)*.76+((P.Y-T)/H)*.24));};
        for(int I=1;I<=4;++I)
        {
            auto& Tri=Mesh.AddDefaulted_GetRef();
            Tri.V0_Pos=Points[0]*U; Tri.V1_Pos=Points[I]*U; Tri.V2_Pos=Points[I+1]*U;
            Tri.V0_Color=Shade(Points[0]); Tri.V1_Color=Shade(Points[I]); Tri.V2_Color=Shade(Points[I+1]);
            Tri.V0_UV=Tri.V1_UV=Tri.V2_UV=V::ZeroVector;
        }
        Canvas->K2_DrawTriangle(nullptr,MoveTemp(Mesh));
    }

    void Gem(float X,float Y,float Size,uint32 Tint,bool Star=false) const
    {
        TArray<FCanvasUVTri> Mesh;
        for(float I:{-1.f,1.f}) for(float J:{-1.f,1.f})
        {
            auto& Tri=Mesh.AddDefaulted_GetRef();
            const V At(X,Y);
            const float Inner=Star?.21f:.5f;
            Tri.V0_Pos=At*U; Tri.V1_Pos=(At+V(I*Size,0))*U;
            Tri.V2_Pos=(At+V(I*Size*Inner,J*Size*Inner))*U;
            const auto A=Pigment(Tint);
            Tri.V0_Color=Tri.V1_Color=Tri.V2_Color=A;
            Tri.V0_UV=Tri.V1_UV=Tri.V2_UV=V::ZeroVector;
            auto Other=Tri;
            Other.V1_Pos=(At+V(0,J*Size))*U;
            Mesh.Add(Other);
        }
        Canvas->K2_DrawTriangle(nullptr,MoveTemp(Mesh));
    }

    template<class F>
    void Arc(float X,float Y,float R,float Angle,float Span,uint32 Tint,float Weight,float Opacity,const F& Line) const
    {
        auto At=[&](float T){return V(X+R*FMath::Cos(T),Y+R*FMath::Sin(T));};
        const int Count=FMath::Clamp(FMath::CeilToInt(R*Span/9),9,100);
        auto P=At(Angle);
        for(int I=1;I<=Count;++I)
        {
            const auto Q=At(Angle+Span*I/Count);
            Line(P.X,P.Y,Q.X,Q.Y,Tint,Weight,Opacity);
            P=Q;
        }
    }

    template<class F>
    void Seal(float X,float Y,float Scale,const F& Line) const
    {
        using namespace VM;
        for(int Side:{-1,1})
        {
            const float D=Side*Scale;
            auto Cut=[&](float A,float B,float C,float E,float Weight,uint32 Tint){
                Line(X+D*A,Y+B*Scale,X+D*C,Y+E*Scale,Tint,Weight*Scale);
            };
            Cut(21,-12,0,17,5,Ice);
            Cut(12,-12,0,4,3,Paper);
            Cut(25,-4,13,13,1.5f,Gold);
            Cut(7,19,0,24,1,Gold);
            Cut(22,-14,16,-14,2,Gold);
        }
        Gem(X,Y-12*Scale,7*Scale,Gold,true);
    }

    template<class F>
    void Sky(float Width,float H,bool Title,const F& Line) const
    {
        using namespace VM;
        const float Radius=Title?398:257;
        const float CX=Title?184:629,CY=Title?122:18;
        for(int J=0;J<3;++J)
            Arc(CX,CY,Radius+J*11,Title?.18f:1.47f,Title?1.21f:1.23f,
                J==1?0x524970:0x393357,J==1?1.8f:1.f,.8f,Line);
        FRandomStream R(14273);
        for(int J=0;J<78;++J)
        {
            const float A=R.FRandRange(10,Width-12),B=R.FRandRange(8,H-9);
            const float D=J%8?1.1f:2.1f;
            if(B<152 && A<(Title?589.f:454.f)) continue;
            Line(A-D,B,A+D,B,J%8?0x635E80:0xDAC492,1.f,.75f);
            if(!(J%8)) Line(A,B-D,A,B+D,Gold,1,.46f);
        }
        if(Title)
        {
            Arc(108,120,55,-.21f,3.15f,Gold,1.5f,.83f,Line);
            Arc(108,120,55,UE_PI,2.59f,Ice,1.5f,.83f,Line);
            Arc(108,120,49,-.91f,5.55f,Paper,1,.33f,Line);
            Gem(156,94,6+Beat,Gold,true);
            Seal(108,120,1.64f,Line);
        }
    }

    template<class F>
    void Row(float L,float T,float W,float H,bool On,uint32 Tone,const F& Line,bool Strong=false) const
    {
        using namespace VM;
        const uint32 Trim=Contrast?Paper:Gold;
        const float D=Strong?13:9;
        if(On)
        {
            Plate(L-3,T-2,W+6,H+4,Trim,Contrast?Paper:0xB88548,D+2);
            Plate(L,T,W,H,Contrast?0:0x424163,Contrast?0:0x262744,D);
            Line(L,T+D,L,T+H,Trim,Contrast?7:4);
            Line(L+D,T+1,L+W*.46f,T+1,Trim,1.25f,.5f);
            Gem(L-11-Beat*2,T+H*.5f,6+Beat,Trim);
            Line(L-20,T+H*.5f,L-29,T+H*.5f,Trim,1.5f);
        }
        else Plate(L,T,W,H,Contrast?0:0x242840,Contrast?0:0x191B32,D);
        if(Strong) Line(L+W-37,T+H-1,L+W-D,T+H-1,Tone,2);
    }

    template<class F>
    void Panel(float L,float T,float W,float H,uint32 Tone,const F& Line) const
    {
        Plate(L-2,T-2,W+4,H+4,Contrast?VM::Paper:Edge,Deep,16);
        Plate(L,T,W,H,Contrast?0:Slate,Contrast?0:0x101224,14);
        Line(L+15,T+1,L+W*.24f,T+1,Tone,3);
        Line(L+W*.24f+15,T+1,L+W-2,T+1,Tone,1,.27f);
        Gem(L+W*.24f+7,T+1,5,Tone,true);
        Line(L+1,T+15,L+1,T+H*.32f,Tone,2);
        Line(L+W-14,T+H-1,L+W-1,T+H-14,Tone,2);
    }

    template<class F>
    void Symbol(int Kind,float X,float Y,uint32 C,const F& Line) const
    {
        auto Stroke=[&](float A,float B,float D,float E){Line(X+A,Y+B,X+D,Y+E,C,2.2f);};
        auto Circle=[&](float A,float B,float R){Arc(X+A,Y+B,R,0,UE_TWO_PI,C,2,1,Line);};
        switch(Kind)
        {
        case 0: // launch
            Stroke(-8,8,0,-11); Stroke(0,-11,8,8); Stroke(-8,8,0,4); Stroke(0,4,8,8); Gem(X,Y+9,2.5f,C);break;
        case 1: // tuning
            for(int J=-1;J<=1;++J)
            {
                const float H=J*7,K=J==0?-4.f:4.f;
                Stroke(-11,H,K-3,H); Stroke(K+3,H,11,H); Gem(X+K,Y+H,3.4f,C);
            }
            break;
        case 2: // squad
            Circle(-3,-5,4); Stroke(-11,8,-9,3); Stroke(-9,3,-3,1); Stroke(-3,1,3,3); Stroke(3,3,5,8);
            Stroke(5,-8,8,-5); Stroke(8,-5,5,-2); Stroke(7,1,11,4); Stroke(11,4,12,8);break;
        case 3: // signal
            Gem(X,Y,3,C);
            for(int J=0;J<2;++J) for(int I=0;I<2;++I) Arc(X,Y,7+5*J,I*UE_PI-.8f,1.6f,C,2,1,Line);
            break;
        case 4:
            Arc(X,Y,10,-1,5.13f,C,2.25f,1,Line);Stroke(0,-12,0,-1);break;
        case 5: // return
            Stroke(-11,0,-3,-8); Stroke(-11,0,-3,8); Stroke(-11,0,8,0); Stroke(8,0,8,8);break;
        case 6:
            Stroke(-7,0,-2,6);Stroke(-2,6,9,-6);break;
        case 7: // sealed
            Stroke(-6,-1,-6,-6);Stroke(6,-1,6,-6);Stroke(-6,-6,0,-10);Stroke(6,-6,0,-10);
            Stroke(-8,0,8,0);Stroke(-8,0,-8,9);Stroke(8,0,8,9);Stroke(-8,9,8,9);Gem(X,Y+4,2,C);break;
        default:
            Gem(X,Y,10,C,true);break;
        }
    }

    template<class R,class T>
    void Key(float X,float Y,float W,const FString& KeyText,const FString& Action,const R& Rect,const T& Label) const
    {
        using namespace VM;
        const float Cap=FMath::Min(FMath::Max(29.f,KeyText.Len()*8.f+14.f),W*.55f);
        Plate(X,Y+2,Cap,26,0x666580,0x50526F,4);
        Plate(X,Y,Cap,25,Contrast?Paper:0xE6DFCD,Paper,4);
        Label(KeyText,X+Cap*.5f,Y+3,16,Deep,.5f,Cap-7);
        Label(Action,X+Cap+9,Y+2,17,Paper,0,W-Cap-13);
    }
};
}
