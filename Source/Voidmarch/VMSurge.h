#pragma once
#include "CoreMinimal.h"

struct FVMRun;
struct FVMKit;
class AVMPilot;

namespace VMSurge
{
    enum EId : int32 { Spool, Sun, Edge, Wake, Meteor, Choir, Thorns, Blood, Bloom, Bell, Vortex, Spike, Count };
    constexpr int32 Limit=3;
    struct FInfo
    {
        const TCHAR *Name,*Trigger,*Effect,*Evolution,*Grade;
        uint32 Color;
    };
    const FInfo& Info(int32 Id);
    int32 Slots(const FVMRun& R);
    constexpr int32 Partner(int32 Id){return Id^1;}
    bool Owned(const FVMKit& K,int32 Id);
    bool Evolved(const FVMKit& K,int32 Id);
    bool Valid(int32 Mask);
    FString Requirement(const FVMRun& R,int32 Id);
    int32 Replacement(const FVMKit& K,int32 Id);
    int32 Offer(const FVMRun& R,const FVMKit& K);
    FString Forecast(const FVMRun& R,const FVMKit& K);

    // Host resolves all secondary hits. Clients only draw their trails.
    void Trigger(AVMPilot& P,int32 Id,FVector At,int32 Exclude=INDEX_NONE);
#if !UE_BUILD_SHIPPING
    bool Test(AVMPilot& P);
#endif

    // The Archive, cards and large preview share the same line art.
    template<typename FLine,typename FDiamond>
    void Glyph(int32 Id,bool Linked,float CX,float CY,float Scale,const FLine& Line,const FDiamond& Diamond)
    {
        const uint32 C=Info(Id).Color;
        auto Slash=[&](float A,float B,float D,float E,float Stroke=3){
            Line(CX+Scale*A,CY+Scale*B,CX+Scale*D,CY+Scale*E,C,Stroke*Scale);
        };
        switch(Id)
        {
        case Bloom:
            for(int I=0;I<5;++I)
                Diamond(CX+13*Scale*FMath::Cos(I*1.2566f),CY+13*Scale*FMath::Sin(I*1.2566f),7*Scale,C);
            break;
        case Bell:
            for(int D:{-1,1}){Slash(0,-20,D*9,-11);Slash(D*9,-11,D*15,10);Slash(0,10,D*18,10);}
            Slash(-5,17,5,17);break;
        case Vortex:
            for(int D:{-1,1}){Slash(D*20,0,D*10,D*15);Slash(D*10,D*15,-D*9,D*10);Slash(-D*9,D*10,0,0);}
            break;
        case Spike:
            for(int D:{-1,1}){Slash(D*14,16,0,-22);Slash(D*14,16,0,8);}
            Slash(0,-8,0,18);break;
        case VMSurge::Spool:
            Slash(7,-20,-12,2,5); Slash(-12,2,10,-2,4); Slash(10,-2,-6,20,5); break;
        case VMSurge::Sun:
            Diamond(CX,CY,9*Scale,C);
            for(int I=0;I<8;++I)
            {
                const float Angle=I*UE_TWO_PI/8;
                const float DX=FMath::Cos(Angle),DY=FMath::Sin(Angle);
                Slash(DX*13,DY*13,DX*20,DY*20);
            }
            break;
        case VMSurge::Edge:
            for(int D:{-1,1})
            {
                Slash(D*16,D*10,D*11,-D*10,4); Slash(D*11,-D*10,-D*6,-D*18);
                Slash(-D*6,-D*18, D*16,-D*10); Slash(D*16,-D*10,D*16,D*10);
                Slash(D*8,D*3,D*2,-D*7,3);
            }
            break;
        case VMSurge::Wake:
            for(int I=0;I<6;++I)
            {
                const float DX=FMath::Sin(I*UE_PI/3),DY=FMath::Cos(I*UE_PI/3);
                Slash(DX*3,DY*3,DX*21,DY*21);
                for(int D:{-1,1}) Slash(DX*11,DY*11,DX*16+DY*6*D,DY*16-DX*6*D,2);
            }
            Diamond(CX,CY,5*Scale,C);
            break;
        case VMSurge::Meteor:
            Diamond(CX-8*Scale,CY+8*Scale,10*Scale,C);
            Slash(-13,0,3,-17); Slash(-4,2,15,-18,4); Slash(1,11,17,-5); break;
        case VMSurge::Choir:
            for(int D:{-1,1})
            {
                Slash(0,D*22,-5,D*6); Slash(0,D*22,5,D*6);
                Slash(-5,D*6,-16,0); Slash(5,D*6,16,0);
                Slash(D*13,D*9,D*13,D*15,2); Slash(D*10,D*12,D*16,D*12,2);
            }
            Diamond(CX,CY,3*Scale,C);
            break;
        case VMSurge::Thorns:
            Slash(-13,13,11,-11,5);
            for(int D:{-1,1})
            {
                Slash(-D*9,D*9,-D*14,-D*5); Slash(-D*14,-D*5,-D*3,D*3);
                Slash(D*3,-D*3,-D*5,-D*14); Slash(-D*5,-D*14,D*9,-D*9);
            }
            break;
        case VMSurge::Blood:
            for(int D:{-1,1}) {Slash(0,17,D*17,-3,4); Slash(D*17,-3,D*11,-13,4); Slash(D*11,-13,D*5,-10);}
            Slash(1,-17,-4,-2); Slash(-4,-2,3,-5); Slash(3,-5,0,7);
            break;
        }
        if(Linked) Diamond(CX,CY,31*Scale,0xFFCC67);
    }
}
