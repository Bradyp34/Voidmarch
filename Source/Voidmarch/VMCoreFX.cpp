#include "VMCore.h"
#include "VMGame.h"
#include "VMReaction.h"
#include "VMesh.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"

// The idle target lives on its owner. The listener owns the transient effects
// so clearing the replicated core on impact cannot cut off its animation.
struct FVMCoreVisual
{
    using FPart=TWeakObjectPtr<UProceduralMeshComponent>;
    struct FLink
    {
        FPart Mesh;
        FVector From,To;
        int32 Id=INDEX_NONE;
    };
    struct FFlash
    {
        FPart Break,Wave;
        TArray<FLink,TInlineAllocator<8>> Links;
        FVector Crystal,At;
        int32 Id=INDEX_NONE,Count=0;
        float Age=0,Life=0,Radius=0;
    };
    FPart Stone,Sight,Ring;
    int32 Room=INDEX_NONE,Id=INDEX_NONE;
    uint32 Token=0;
    float Age=0;
    static constexpr int32 Capacity=4;
    TArray<FFlash> Pool;
    TWeakObjectPtr<USoundAttenuation> Pan;
};

namespace VMCore
{
namespace CrystalArt
{
using V=FVector;
using FPart=FVMCoreVisual::FPart;
using FFlash=FVMCoreVisual::FFlash;
using FLink=FVMCoreVisual::FLink;
const V X(1,0,0),Y(0,1,0),Z(0,0,1);
constexpr uint32 Ink=0x111128,White=0xffFFF8DA;
enum EShape : int32 {Shrapnel,Arc,Fire,Ice,Thorn,Pull,Drain,Heal,Freeze,Push,Nail,Sun,Count};
static_assert(Count==UE_ARRAY_COUNT(VM::Powers));

struct FPaint
{
    uint32 Glow,Mid,Shade;
    explicit FPaint(int32 Id)
    {
        const uint32 RGB=Info(Id).Color&0xffffff;
        Glow=RGB|0xff000000;
        Mid=RGB|0x73000000;
        Shade=((RGB&0xfcfcfc)>>2)+0x0f1024;
    }
};

V Ray(double Degrees)
{
    const double A=FMath::DegreesToRadians(Degrees);
    return Y*FMath::Cos(A)+Z*FMath::Sin(A);
}

V Flat(double Degrees)
{
    const V D=Ray(Degrees);
    return V(D.Y,D.Z,0);
}

// A folded diamond. The dark back and bright spine keep the shape legible
// against both sunlit floors and the night sky.
void Kite(FVMesh& M,V A,V B,V Normal,double Width,uint32 Face,uint32 Edge=White)
{
    const V Axis=(B-A).GetSafeNormal();
    const V Side=(Normal^Axis).GetSafeNormal();
    const V Mid=FMath::Lerp(A,B,.41),Fold=(Axis^Side)*Width*.53;
    const V L=Mid-Side*Width,R=Mid+Side*Width,F=Mid+Fold,H=Mid-Fold;
    M.Tri(A,L,F,Face); M.Tri(L,B,F,Face);
    M.Tri(F,B,R,Edge); M.Tri(F,R,A,Edge);
    M.Tri(A,H,L,Ink); M.Tri(H,B,L,Ink);
    M.Tri(R,B,H,Face); M.Tri(A,R,H,Face);
}

// Camera space, viewed down +X. Keep the sight still while the gem rotates.
void ArcBand(FVMesh& M,double Depth,double Radius,double Width,double Begin,double End,int Steps,uint32 C)
{
    V A=Ray(Begin);
    const V H=-X*Depth;
    for(int I=1;I<=Steps;++I)
    {
        const V B=Ray(FMath::Lerp(Begin,End,double(I)/Steps));
        M.Quad(H+A*Radius,H+B*Radius,H+B*(Radius+Width),H+A*(Radius+Width),C);
        A=B;
    }
}

void Badge(FVMesh& M,int Id,const FPaint& C)
{
    const V Base=-X*14;
    auto Mark=[&](double A,double B,double D,double E)
    {
        const V P=Base+Y*A+Z*B,Q=Base+Y*D+Z*E;
        const V N=((-X)^(Q-P)).GetSafeNormal();
        M.Quad(P-N,Q-N,Q+N,P+N,White);
    };
    switch(Id)
    {
    case Shrapnel:
        for(double S:{-1.,1.}) Mark(0,-4,S*4,3);
        Mark(0,-4,0,6); break;
    case Arc: Mark(3,5,-3,0); Mark(-3,0,3,0); Mark(3,0,-3,-5); break;
    case Fire: Mark(-4,-3,0,5); Mark(0,5,4,-3); Mark(0,-5,0,-1); break;
    case Ice:
        for(double S:{-1.,1.}){Mark(0,5,4*S,0); Mark(4*S,0,0,-5);}
        break;
    case Thorn: Mark(0,-5,0,5); Mark(0,-3,5,2); Mark(0,0,-4,3); break;
    case Pull: case Push:
        for(double S:{-1.,1.})
        {
            const double Outer=Id==Push?1.4:5.;
            for(double E:{-1.,1.}) Mark(S*Outer,E*3.6,S*(6.4-Outer),0);
        }
        break;
    case Drain: Mark(-4,-4,2,5); Mark(-2,-5,4,4); break;
    case Heal:
        for(double S:{-1.,1.})
        {
            Mark(0,-5,4*S,-1); Mark(4*S,-1,4*S,3); Mark(4*S,3,0,5);
        }
        break;
    case Freeze:
        for(int I=0;I<3;++I)
        {
            const V D=Ray(I*60+30)*5.5;
            Mark(-D.Y,-D.Z,D.Y,D.Z);
        }
        break;
    case Nail: Mark(0,-5,0,5); Mark(0,5,-4,1); Mark(0,5,4,1); break;
    case Sun:
        ArcBand(M,14,2.3,2.3,0,360,8,White);
        for(double S:{-1.,1.}) Kite(M,Base+Z*S*4,Base+Z*S*7,-X,1.5,C.Glow);
        break;
    }
}

void Jewel(int Id,FVMesh& Gem,FVMesh& Sight,FVMesh& Ring)
{
    const FPaint C(Id);
    const int Sides=Id==Ice || Id==Freeze?6:8;
    for(int I=0;I<Sides;++I)
    {
        const V D=Flat(360.*I/Sides),E=Flat(360.*(I+1)/Sides);
        const V A=D*12+Z*2,B=E*12+Z*2,L=D*11-Z*4,R=E*11-Z*4;
        Gem.Tri(A,B,Z*22,I%3==1?White:I%3==0?C.Glow:C.Mid);
        Gem.Quad(L,R,B,A,I%2?C.Mid:C.Shade);
        Gem.Tri(R,L,-Z*22,I%2?C.Glow:C.Shade);
        Gem.Tube(A,Z*22,.52,.12,White,3);
        Gem.Tube(L,-Z*22,.57,.15,C.Glow,3);
    }
    // Recessed enamel medallion and four fixed inward-pointing teeth.
    Sight.Tube(-X*10,-X*13,9.8,8.8,Ink,8);
    ArcBand(Sight,13.25,7.6,1.1,0,360,12,C.Glow);
    Badge(Sight,Id,C);
    for(int I=0;I<4;++I)
    {
        const V D=Ray(90.*I),Side=X^D;
        const V A=D*(I%2?23.:18.)-X*3,B=D*32-X*3;
        Sight.Tri(A,B+Side*5,B-Side*5,Ink);
        Sight.Tri(A-X*1.2+D*1.5,B-X*1.2+Side*3,B-X*1.2-Side*3,White);
    }
    const int N=Id==Heal || Id==Drain?4:Id==Freeze || Id==Ice?6:3;
    for(int I=0;I<N;++I)
    {
        const double Start=I*360./N,End=Start+360./N-13;
        ArcBand(Ring,0,25.7,5,Start,End,24/N,Ink);
        ArcBand(Ring,.45,26.9,2.6,Start+2,End-2,24/N,C.Glow);
        ArcBand(Ring,.8,26.9,2.6,Start+2,Start+9,2,White);
        Kite(Ring,Ray(End+6.5)*24,Ray(End+6.5)*33,-X,2.5,C.Glow);
    }
}

// The initial break follows the shooting plane. The secondary wave lives in
// the world, so the fragments still point outward as the viewer strafes.
void Crest(FVMesh& M,V A,V D,double Size,uint32 Light);

void Fracture(FVMesh& M,int Id,const FPaint& C)
{
    const int N=Id==Freeze?6:Id==Nail?4:8;
    for(int I=0;I<N;++I)
    {
        const V D=Ray(I*360./N+(Id==Nail?0:13)),Side=X^D;
        const double Length=I%2?66.:92.;
        Kite(M,D*29,D*Length+Side*11,-X,I%2?4:8,C.Glow);
        Kite(M,D*62-Side*12,D*(Length+16)-Side*17,-X,2.8,C.Mid);
        if(Id==Heal && I%2) Crest(M,D*90,-X,12,C.Glow);
        if(Id==Freeze)
            for(double S:{-1.,1.}) Kite(M,D*52,D*74+Side*S*18,-X,5,C.Glow);
    }
}

void Crest(FVMesh& M,V A,V D,double Size,uint32 Light)
{
    const V Side=Z^D;
    for(double S:{-1.,1.})
    {
        const V Rim=A+Side*(Size*.8*S);
        M.Tube(A-Z*Size,Rim-Z*(Size*.2),Size*.15,Size*.19,Light,3);
        M.Tube(Rim-Z*(Size*.2),Rim+Z*(Size*.6),Size*.19,Size*.19,Light,3);
        M.Tube(Rim+Z*(Size*.6),A+Z*Size,Size*.19,Size*.12,White,3);
    }
}

void Wave(FVMesh& M,int Id,const FPaint& C)
{
    const int N=Id==Nail?4:Id==Heal?6:Id==Pull || Id==Drain?5:8;
    for(int I=0;I<N;++I)
    {
        const double A=I*360./N;
        const V D=Flat(A),Side=Z^D;
        const double H=I%2?52:81;
        switch(Id)
        {
        case Shrapnel:
            Kite(M,D*16,D*104+Z*(I%2?12:32),Z,9,C.Glow);
            Kite(M,D*51+Side*14,D*85+Side*29+Z*10,Z,3,C.Glow);
            break;
        case Arc:
        {
            const V Bend=D*55+Side*18+Z*27;
            M.Tube(D*21,Bend,1,5,C.Glow,4);
            M.Tube(Bend,D*66-Side*7+Z*25,5,4,White,4);
            M.Tube(D*66-Side*7+Z*25,D*88+Z*H,4,0,C.Glow,4);
            break;
        }
        case Fire: case Sun:
        {
            const bool Tall=Id==Sun;
            const V Root=D*(Tall?25:75),Tip=Root+D*(Tall?29:19)+Z*(Tall?H*1.58:H*.74);
            Kite(M,Root,Tip+Side*18,D,15,C.Mid,C.Glow);
            Kite(M,Root+D*8,Tip-Z*18,D,8,C.Glow);
            Kite(M,Tip+Z*8,Tip+Z*31+Side*10,D,4,C.Glow);
            if(Tall) Kite(M,D*34,D*98+Z*12,Z,6,C.Glow);
            break;
        }
        case Ice: case Freeze:
        {
            const V Root=D*(Id==Ice?29:74),End=D*94+Z*(Id==Ice?H*.66:H);
            Kite(M,Root,End,D,11,C.Glow);
            Kite(M,Root+Side*8,End+Side*24-Z*21,Side,7,C.Mid,C.Glow);
            Kite(M,End+Z*3,End+Z*21+Side*8,D,3.4,White);
            break;
        }
        case Thorn:
        {
            const V A1=D*67+Side*22+Z*14,B=D*78-Side*7+Z*35;
            M.Tube(D*38,A1,6,5,C.Mid,5);
            M.Tube(A1,B,5,3.3,C.Glow,5);
            Kite(M,A1,A1+D*30+Side*9+Z*20,Side,6,C.Glow);
            Kite(M,B,B+Side*15+Z*32,D,5,C.Mid,C.Glow);
            break;
        }
        case Pull: case Drain:
        {
            V Last=D*96;
            for(int J=1;J<=7;++J)
            {
                const V Next=Flat(A+J*(Id==Drain?-16:18))*(96-J*10)+Z*J*(Id==Drain?9:3);
                M.Tube(Last,Next,J*.79,(J+1)*.79,J==7?White:C.Glow,4);
                Last=Next;
            }
            break;
        }
        case Heal:
            Crest(M,D*77+Z*35,D,13,C.Glow);
            for(double S:{-1.,1.})
                Kite(M,D*80+Z*6,D*72+Side*S*34+Z*25,Z,4,C.Glow);
            break;
        case Push:
            for(double S:{-1.,1.})
            {
                Kite(M,D*72+Side*S*31,D*101+Z*16,Z,9,C.Glow);
                Kite(M,D*48+Side*S*19+Z*24,D*73+Z*38,Z,5,C.Mid,C.Glow);
            }
            break;
        case Nail:
            Kite(M,D*66,D*11+Z*22,Z,6,C.Glow);
            Kite(M,D*35+Z*H,D*8+Z*23,Side,5,White);
            break;
        }
    }
}

// Directed strands have a length of 100 along X. Only the local length is
// stretched to the contacts. The thickness never scales with target range.
void Strand(FVMesh& M,int Id,const FPaint& C)
{
    if(Id==Arc || Id==Nail)
    {
        V Last=V::ZeroVector;
        for(int I=1;I<=9;++I)
        {
            const V B=I==9?X*100:X*(I*100./9)+Y*(I%2?9:-11)+Z*(I*7%17-8);
            M.Tube(Last,B,4,3,C.Glow,5);
            M.Tube(Last+Z*3,B+Z*3,2,1.6,White,4);
            if(I==3 || I==6)
            {
                const V Fork=B+X*6+Y*(I==3?16:-18);
                M.Tube(B,Fork,3,2,C.Glow,4);
                M.Tube(Fork,Fork+X*10+Z*18,2,0,White,4);
            }
            Last=B;
        }
        return;
    }
    if(Id==Thorn || Id==Drain || Id==Pull)
    {
        V Last=V::ZeroVector;
        for(int I=1;I<=9;++I)
        {
            const V B=I==9?X*100:X*(I*100./9)+Ray(I*53)*(Id==Thorn?14:8.);
            M.Tube(Last,B,2.8,2.8,I%3?C.Glow:White,4);
            if(Id==Thorn && I%2) Kite(M,B,B-X*8+Ray(I*53)*21,Ray(I*53+90),5,C.Glow);
            Last=B;
        }
        return;
    }
    for(int I=0;I<3;++I)
    {
        const V D=Ray(120.*I);
        Kite(M,X*(8+I*16.)+D*8,X*(87+5.*I),D,Id==Ice?6:3,C.Glow);
    }
}

struct FView
{
    V Eye,Look;
    double Motion;
    bool ADS;
    explicit FView(const AVMPilot& P)
        : Eye(P.Origin()),Look(P.GetControlRotation().Vector()),Motion(FMath::Clamp(double(P.Shake),0.,1.)),
          ADS(P.Scoped || P.Aim>.5f) {}
};

void Show(const FPart& Part,bool Visible)
{
    if(auto* Mesh=Part.Get();Mesh && Mesh->IsVisible()!=Visible) Mesh->SetVisibility(Visible);
}

void Put(const FPart& Part,V At,FQuat Turn,V Size)
{
    if(auto* Mesh=Part.Get())
    {
        Mesh->SetWorldTransform(FTransform(Turn,At,Size));
        Show(Part,true);
    }
}

void Install(USceneComponent* Root,FPart& Part,const FVMesh& Art)
{
    if(!Part.IsValid()) Part=Art.Attach(Root,false);
    else Art.Apply(Part.Get());
}

void HideTarget(FVMCoreVisual& G)
{
    Show(G.Stone,false); Show(G.Sight,false); Show(G.Ring,false);
}

void Target(USceneComponent* Root,FVMCoreVisual& G,const FVMCore& Core,const FView& Cam,float Dt)
{
    if(G.Id!=Core.Id || G.Token!=Core.Token)
    {
        G.Age=0;
        G.Token=Core.Token;
    }
    G.Age=FMath::Max(G.Age+Dt,Lifetime-Core.Life);
    const V Delta=Core.Point-Cam.Eye;
    const double Depth=Delta|Cam.Look;
    if(Depth<46 || Depth>11000)
    {
        HideTarget(G);
        return;
    }
    if(G.Id!=Core.Id || !G.Stone.IsValid() || !G.Sight.IsValid() || !G.Ring.IsValid())
    {
        FVMesh Stone,Sight,Ring;
        Jewel(Core.Id,Stone,Sight,Ring);
        Install(Root,G.Stone,Stone);
        Install(Root,G.Sight,Sight);
        Install(Root,G.Ring,Ring);
        G.Id=Core.Id;
    }
    const double Motion=Cam.Motion*(Cam.ADS?.34:1.);
    const double Time=G.Age;
    const double Beat=FMath::Sin(Time*3.7);
    const double Scale=(AimRadius/33.)*FMath::Min(1.,Depth/(Cam.ADS?245.:166.))*
        (1.-.36*Motion*(1.-FMath::SmoothStep(0.,.16,Time)));
    const FQuat Face=Delta.Rotation().Quaternion();
    const V Center=Core.Point+Face.GetAxisZ()*(Beat*1.65*Motion);
    Put(G.Stone,Center,Face*FQuat(Z,(Time*.93+.10*Beat)*Motion),V(Scale));
    Put(G.Sight,Center,Face,V(Scale));
    // Blink only the peripheral halo. Never flicker the point to aim at.
    const double Left=FMath::Min(double(Core.Life),Lifetime-Time);
    const bool Urgent=Left<=1.5;
    if(Urgent && Cam.Motion>.1 && FMath::Cos(Left*14.)<-.6) Show(G.Ring,false);
    else
    {
        const double Pulse=Urgent?.91+.085*Motion*FMath::Cos(Left*14.):1.;
        Put(G.Ring,Core.Point,Face*FQuat(X,Time*.58*Motion),V(Scale*Pulse));
    }
}

void Hide(FFlash& F)
{
    Show(F.Break,false);
    Show(F.Wave,false);
    for(const auto& L:F.Links) Show(L.Mesh,false);
    F.Life=0;
}

void Connect(FLink& L,const FView& Cam,double Progress,int Index)
{
    const bool Bolt=L.Id==Arc || L.Id==Nail;
    const bool DrawIn=L.Id==Pull || L.Id==Drain;
    const double Time=(Progress-(L.Id==Arc?.080:.022)*Index)/(Bolt?.61:.72);
    if(Time<0 || Time>=1){ Show(L.Mesh,false); return; }

    V A=L.From,B=L.To;
    if(DrawIn) Swap(A,B);
    // Sweep from one contact to the next. The head reaches the actual
    // target before the tail starts shrinking and never pull a bolt off its mark.
    const double Head=FMath::SmoothStep(0.,Bolt?.15:.59,Time);
    const double Tail=FMath::SmoothStep(Bolt?.85:.40,1.,Time);
    const V Span=B-A;
    B=A+Span*Head;
    A+=Span*Tail;
    const double DA=((A-Cam.Eye)|Cam.Look)-84.,DB=((B-Cam.Eye)|Cam.Look)-84.;
    if(DA<=0 && DB<=0){Show(L.Mesh,false);return;}
    if(DA<0) A+=(B-A)*(-DA/(DB-DA));
    else if(DB<0) B+=(A-B)*(-DB/(DA-DB));
    const double Length=(B-A).Size();
    if(Length<8 || Length>2500){Show(L.Mesh,false);return;}
    const double Scale=FMath::Clamp(V::Dist(Cam.Eye,(A+B)*.5)*.00135,.31,1.36)*
        (Cam.ADS?.77:1.)*FMath::Min(1.,Length*.01)*(1.-.62*Time);
    const double Twist=Bolt?.32*FMath::Sin(18.*Time):Time*3.;
    Put(L.Mesh,A,(B-A).Rotation().Quaternion()*FQuat(X,Index+Twist),V(Length*.01,Scale,Scale));
}

void Pose(FFlash& F,const FView& Cam)
{
    const double T=FMath::Lerp(.37,double(F.Age/F.Life),Cam.Motion);
    const double Ease=T*(2.-T),Fade=FMath::SmoothStep(.65,1.,T);
    const bool In=F.Id==Pull || F.Id==Drain;
    const V Delta=F.Crystal-Cam.Eye;
    const double Depth=Delta|Cam.Look;
    const double Scale=FMath::Min(1.72,Depth*(Cam.ADS?.00077:.00113));
    if(Depth>72 && T<.78)
    {
        const double Open=FMath::SmoothStep(0.,.78,T);
        const double Size=Scale*(In?1.6-1.46*Open:.46+1.17*Open);
        const FQuat Face=Delta.Rotation().Quaternion();
        Put(F.Break,F.Crystal,Face*FQuat(X,(In?-1.1:.36)*Ease),V(Size));
    }
    else Show(F.Break,false);

    V Anchor=F.At;
    if(F.Id==Nail && F.Count) Anchor=F.Links[0].To;
    const double Reach=FMath::Min(double(F.Radius),FMath::Max(0.,((Anchor-Cam.Eye)|Cam.Look)-50.)*.77);
    if(Reach>44)
    {
        const double Width=Reach*.01*(In?1.-.85*Ease:.21+.79*Ease);
        const double Height=FMath::Min(1.93,Reach*.0037)*(.28+.72*FMath::SmoothStep(0.,.22,T))*(1.-.96*Fade);
        const double Turn=In?1.96*Ease:F.Id==Sun?.66*Ease:.08*Ease;
        const V Base=Anchor+Z*(12+(F.Id==Heal?95:F.Id==Sun?53:19)*Ease);
        Put(F.Wave,Base,FQuat(Z,Turn),V(Width,Width,Height));
    }
    else Show(F.Wave,false);
    for(int I=0;I<F.Count;++I) Connect(F.Links[I],Cam,T,I);
}

// Use the project's recorded clips, including the cold and heat reactions.
// Keep these independent of the enemy charge/warning voice budget.
void SoundAt(AVMState& S,AVMPilot& Viewer,FVMCoreVisual& G,int Id,V At)
{
    if(Viewer.Volume<=0) return;
    const double D=V::Dist(Viewer.Origin(),At);
    if(D>=3000) return;
    constexpr int Reaction[]={VMReaction::Shatter,VMReaction::Conduction,VMReaction::Wildfire,
        VMReaction::Shatter,VMReaction::Steam,VMReaction::Collapse,VMReaction::Stasis,
        INDEX_NONE,VMReaction::Stasis,VMReaction::Collapse,VMReaction::Conduction,VMReaction::Wildfire};
    static_assert(UE_ARRAY_COUNT(Reaction)==Count);
    USoundWave* Clip=nullptr;
    if(Id==Heal && S.FollowSounds.IsValidIndex(1)) Clip=S.FollowSounds[1].Get();
    else if(S.ReactionSounds.IsValidIndex(Reaction[Id])) Clip=S.ReactionSounds[Reaction[Id]].Get();
    if(!Clip) return;
    if(!G.Pan.IsValid())
    {
        G.Pan=NewObject<USoundAttenuation>(&S);
        G.Pan->Attenuation.bSpatialize=true;
        G.Pan->Attenuation.bAttenuate=false;
    }
    const float Gain=Viewer.Volume*.48f*float(1.-FMath::SmoothStep(250.,3000.,D))*
        (S.Clear(Viewer.Origin(),At)?1.f:.38f);
    if(Gain>.003f)
        UGameplayStatics::PlaySoundAtLocation(&S,Clip,At,Gain,1.f,0.f,G.Pan.Get());
}

FVMCoreVisual& Get(AVMPilot& P,int32 Serial)
{
    if(P.CoreVisual && P.CoreVisual->Room!=Serial) ClearVisual(P);
    if(!P.CoreVisual)
    {
        P.CoreVisual=MakeShared<FVMCoreVisual>();
        P.CoreVisual->Room=Serial;
    }
    return *P.CoreVisual;
}
}

void ClearVisual(AVMPilot& P)
{
    if(!P.CoreVisual) return;
    auto& G=*P.CoreVisual;
    auto Remove=[](const FVMCoreVisual::FPart& Part){ if(Part.IsValid()) Part->DestroyComponent(); };
    Remove(G.Stone);
    Remove(G.Sight);
    Remove(G.Ring);
    for(auto& F:G.Pool)
    {
        Remove(F.Break);
        Remove(F.Wave);
        for(auto& L:F.Links) Remove(L.Mesh);
    }
    P.CoreVisual.Reset();
}

void Visuals(AVMState& S,float Dt)
{
    if(!FApp::CanEverRender() || S.GetNetMode()==NM_DedicatedServer) return;
    auto* Root=S.Arena.IsValid()?S.Arena->GetRootComponent():nullptr;
    TOptional<CrystalArt::FView> View;
    for(TActorIterator<AVMPilot> It(S.GetWorld());It;++It)
    {
        auto& P=**It;
        const bool Active=Live(P);
        if(!Active && !P.CoreVisual) continue;
        if(!Root || (P.CoreVisual && P.CoreVisual->Room!=S.Run.Serial)) ClearVisual(P);
        if(!Root || (!Active && !P.CoreVisual)) continue;
        auto& G=CrystalArt::Get(P,S.Run.Serial);
        if(!Active && G.Id!=INDEX_NONE) CrystalArt::HideTarget(G);
        if(!Active && !G.Pool.ContainsByPredicate([](const FVMCoreVisual::FFlash& F){return F.Life>0;})) continue;
        if(!View.IsSet())
        {
            auto* Player=Cast<AVMPilot>(UGameplayStatics::GetPlayerPawn(&S,0));
            if(!Player) return;
            if(S.GetNetMode()==NM_Standalone && Player->Screen!=VM::None) return;
            View.Emplace(*Player);
        }
        if(Active) CrystalArt::Target(Root,G,P.OrdnanceCore,*View,Dt);
        for(auto& F:G.Pool) if(F.Life>0)
        {
            F.Age+=Dt;
            if(F.Age>=F.Life || !F.Break.IsValid()) CrystalArt::Hide(F);
            else CrystalArt::Pose(F,*View);
        }
    }
}

void Flash(AVMState& S,int32 Id,FVector Crystal,FVector At,float Radius,const TArray<FVector>& Targets)
{
    using namespace CrystalArt;
    if(Id<0 || Id>=CrystalArt::Count || Crystal.ContainsNaN() || At.ContainsNaN() ||
       !FMath::IsFinite(Radius) || Radius<=0 || S.GetNetMode()==NM_DedicatedServer) return;
    auto* Player=Cast<AVMPilot>(UGameplayStatics::GetPlayerPawn(&S,0));
    if(!Player) return;
    auto& G=Get(*Player,S.Run.Serial);
    SoundAt(S,*Player,G,Id,Crystal);
    if(!FApp::CanEverRender() || !S.Arena.IsValid()) return;
    auto* Root=S.Arena->GetRootComponent();
    if(!Root) return;
    auto* Free=G.Pool.FindByPredicate([Id](const FFlash& F){return F.Life<=0 && F.Id==Id;});
    if(!Free) Free=G.Pool.FindByPredicate([](const FFlash& F){return F.Life<=0;});
    if(!Free)
    {
        if(G.Pool.Num()>=FVMCoreVisual::Capacity) return;
        Free=&G.Pool.AddDefaulted_GetRef();
    }
    auto& F=*Free;
    const FPaint Paint(Id);
    if(F.Id!=Id || !F.Break.IsValid() || !F.Wave.IsValid())
    {
        FVMesh Fragments,Field;
        Fracture(Fragments,Id,Paint);
        Wave(Field,Id,Paint);
        Install(Root,F.Break,Fragments);
        Install(Root,F.Wave,Field);
    }
    F.Id=Id;
    F.Age=0;
    F.Life=Id==Arc?.61f:Id==Shrapnel || Id==Nail?.42f:.57f;
    F.Crystal=Crystal;
    F.At=At;
    F.Radius=Radius;
    F.Count=0;
    FVMesh Beam;
    bool Made=false;
    auto Link=[&](V A,V B)
    {
        if(A.ContainsNaN() || B.ContainsNaN() || F.Count>=8) return;
        if(F.Count==F.Links.Num()) F.Links.AddDefaulted();
        auto& L=F.Links[F.Count++];
        if(L.Id!=Id || !L.Mesh.IsValid())
        {
            if(!Made){Strand(Beam,Id,Paint);Made=true;}
            Install(Root,L.Mesh,Beam);
            L.Id=Id;
        }
        L.From=A;
        L.To=B;
    };
    for(int I=0;I<FMath::Min(8,Targets.Num());++I)
        Link(Id==Arc && I>0?Targets[I-1]:Crystal,Targets[I]);
    if(Id==Nail && !Targets.IsEmpty()) Link(Targets[0]+Z*430,Targets[0]);
    Pose(F,FView(*Player));
}
}
