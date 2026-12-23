#include "VMJunctionArt.h"
#include "VMGame.h"
#include "VMJunction.h"
#include "VMInk.h"
#include "VMNav.h"
#include "Kismet/GameplayStatics.h"

// Keep the moving subassemblies on the visible room actor. A switch can
// change the model without rebuilding the room or adding collision.
struct FVMJunctionView
{
    int32 Room=INDEX_NONE,Mode=INDEX_NONE;
    TWeakObjectPtr<UProceduralMeshComponent> Body,Wheel,Charge;
    FVector Center=FVector::ZeroVector;
    float Time=0,Impact=0;
    bool Warning=false;
};

namespace VMJunctionArt
{
namespace
{
using V=FVector;
using Rot=FRotator;
const V X=V::ForwardVector,Y=V::RightVector,Z=V::UpVector;
constexpr uint32 Ink=0x151628,Steel=0x383956,Copper=0xC95732,Rust=0x803535,Amber=0xFFB842,
    Ceramic=0xF5E6B7,White=0xFFFFF1B9,Teal=0xFF32EFCC,Red=0xFFFF3926;
constexpr double Axle=178.;

V Rim(double A)
{
    const double R=FMath::DegreesToRadians(A);
    return V(0,FMath::Cos(R),FMath::Sin(R));
}

V Radial(double A)
{
    const double R=FMath::DegreesToRadians(A);
    return V(FMath::Cos(R),FMath::Sin(R),0);
}

V Floor(const FVMLevel& L,V C,V Offset)
{
    V P=C+Offset;
    P.Z=L.Floor(P);
    return P-C;
}

void Diamond(FVMesh& M,V A,V D,float Radius,uint32 Color)
{
    M.Tube(A-D,A,0,Radius,Color,4);
    M.Tube(A,A+D,Radius,0,Color,4);
}

// Side walls and end caps make the damaged ring readable from either side.
void Segment(FVMesh& M,V C,double Rad,double Thickness,double Depth,double Start,double Sweep,uint32 Color)
{
    const V Half=X*(Depth*.5);
    V U=Rim(Start);
    const int Count=FMath::Max(1,FMath::CeilToInt(Sweep/7.5));
    for(int I=1;I<=Count;++I)
    {
        const V W=Rim(Start+Sweep*I/Count);
        const V A=C+U*Rad,B=C+W*Rad,D=A-U*Thickness,E=B-W*Thickness;
        M.Quad(A+Half,B+Half,E+Half,D+Half,Color);
        M.Quad(D-Half,E-Half,B-Half,A-Half,Color);
        M.Quad(A-Half,B-Half,B+Half,A+Half,Color);
        M.Quad(E-Half,D-Half,D+Half,E+Half,Color);
        if(I==1) M.Quad(D-Half,A-Half,A+Half,D+Half,Color);
        if(I==Count) M.Quad(B-Half,E-Half,E+Half,B+Half,Color);
        U=W;
    }
}

// Trace two approach cables along the available ground toward the entry and the exit.
// Terminate a run at cover, never point through a wall.
void Cables(FVMesh& M,const FVMLevel& L,V C,uint32 Light)
{
    for(int Lane=0;Lane<2;++Lane)
    {
        const V Axis=Lane==0?X:(C.Y>0?-Y:Y);
        V D=Axis;
        int Length=0;
        for(int Angle:{0,-15,15,-30,30})
        {
            const V Aim=Axis.RotateAngleAxis(Angle,Z);
            int N=0;
            while(N<(Lane?14:10) && VMNav::Walkable(L,C,C+Aim*(90+(N+1)*75),55)) ++N;
            if(N>Length){Length=N;D=Aim;}
        }
        const V Left=Z^D;
        auto Strand=[&](int I,int Side)
        {
            const double W=30+10*FMath::Cos(I*.8);
            return Floor(L,C,D*(90+I*75)+Left*(W*Side))+Z*4;
        };
        for(int I=0;I<Length;++I)
        {
            for(int Side:{-1,1})
            {
                const V A=Strand(I,Side),B=Strand(I+1,Side);
                M.Tube(A,B,4,4,Ink,6);
                M.Tube(A+Z*3,B+Z*3,1.6f,1.6f,I%3?Copper:Light,5);
                if(I==Length-1) M.Tube(B-9*D,B+5*D,7,5,Amber,6);
            }
            if(I%2) continue;
            const V Marker=D*(112+75*I);
            const V Tip=Floor(L,C,Marker)+Z*5;
            for(int Side:{-1,1})
                M.Tube(Tip,Floor(L,C,Marker+15*D+Left*(16*Side))+Z*5,3,2,Light,4);
        }
    }
}

void Housing(FVMesh& M,const FVMLevel& L,V C,uint32 Light)
{
    Cables(M,L,C,Light);
    // Dark skirt and brass base wrap into the ground on sloping approaches.
    M.Tube(-Z*48,Z*12,89,100,Ink,10);
    M.Tube(Z*12,Z*21,100,90,Copper,10);
    M.Tube(Z*21,Z*36,90,75,Steel,10);
    M.Tube(Z*36,Z*40,75,75,Light,10);
    M.Tube(Z*40,Z*67,72,43,Ink,10);
    for(int Sign:{-1,1})
    {
        const V S=Y*Sign;
        const V B=S*118;
        const V Ground=Floor(L,C,B);
        M.Tube(Ground-Z*14,B+Z*72,25,16,Steel,6);
        M.Tube(B+Z*55,B+Z*77,25,22,Copper,6);
        M.Tube(B+Z*77,B+Z*151,11,11,Ink,8);
        for(int J=0;J<5;++J)
        {
            const V A=B+Z*(79+12*J);
            M.Tube(A,A+Z*6,19,12,J==3?Light:Ceramic,8);
        }
        M.Tube(B+Z*139,B+Z*164,19,13,Copper,6);
        M.Tube(B+Z*164,S*100+Z*182,10,12,Amber,6);
        M.Tube(B+Z*62,S*51+Z*23,14,22,Ink,6);
        for(int Face:{-1,1})
        {
            const V F=X*Face;
            M.Tube(F*37+S*58+Z*32,F*23+S*90+Z*123,11,9,Copper,5);
            // Porcelain insulators and black-yellow warning chevrons.
            for(int I=0;I<3;++I)
            {
                const V A=F*(67-6*I)+S*(20+13*I)+Z*39;
                M.Tube(A,A+S*13+Z*15,5,4,I==1?Ink:Amber,4);
            }
        }
        // Torn ribbons of foliage caught on the rusted feet.
        for(int J=0;J<5;++J)
        {
            const V A=Ground+X*(J*11-22);
            const V Blade=S*(13+7*(J%3))+X*(J*5-10)+Z*(52-J*6);
            const V Bend=A+Blade*.6+Z*13;
            M.Tube(A,Bend,3,8,0x345845,4);
            M.Tube(Bend,A+Blade+S*18,8,0,J%2?0x86B34E:0xC0C942,4);
        }
    }
    const V Hub=Z*Axle;
    Segment(M,Hub,110,25,36,122,294,Ink);
    Segment(M,Hub,84,4,31,124,286,Light);
    for(int J=0;J<10;++J)
    {
        const double A=123+29.*J;
        Segment(M,Hub,113,20,41,A,26,J%3?Copper:Amber);
        Segment(M,Hub,115,6,22,A+2,21,Rust);
        for(int Face:{-1,1})
        {
            const V F=X*Face;
            Segment(M,Hub+F*22,104,5,4,A+6,14,Light);
            const V Bolt=Hub+Rim(A+3)*101;
            M.Tube(Bolt+F*20,Bolt+F*24,4,4,Ink,6);
        }
    }
    // Broken terminals at the crown frame a suspended, live arc.
    for(int Sign:{-1,1})
    {
        const V S=Y*Sign;
        const V Post=Hub+S*61+Z*72;
        M.Tube(Post,Post+Z*42,17,10,Ink,6);
        for(int I=0;I<3;++I)
            M.Tube(Post+Z*(I*12+7),Post+Z*(I*12+13),16,10,I==2?Light:Ceramic,6);
        M.Tube(Post+Z*41,Post+Z*54,13,11,Copper,6);
        M.Tube(Post+Z*54,Post+Z*59-S*19,6,4,Amber,6);
    }
}

void Badge(FVMesh& M,V C,uint32 Glow,int Mode,double Size)
{
    // A shield and a split bolt are distinct even without the teal/red cues.
    if(Mode==VMJunction::Shelter)
    {
        const V Path[]={V(0,-23,18),V(0,0,27),V(0,23,18),V(0,19,-9),
                        V(0,0,-27),V(0,-19,-9),V(0,-23,18)};
        for(int J=0;J<6;++J)
            M.Tube(C+Path[J]*Size,C+Path[J+1]*Size,2.8f*Size,2.8f*Size,Glow,5);
        M.Tube(C-Z*9*Size,C+Z*11*Size,3*Size,3*Size,Glow,4);
        M.Tube(C-Y*10*Size,C+Y*10*Size,3*Size,3*Size,Glow,4);
    }
    else
    {
        for(int Sign:{-1,1})
        {
            const V Knee=C+V(0,-11,-2)*(Size*Sign);
            M.Tube(Knee,C+V(0,11,31)*(Size*Sign),7*Size,0,Glow,5);
            M.Tube(C,Knee,4*Size,7*Size,Glow,5);
        }
    }
}

void Rotor(FVMesh& Wheel,FVMesh& Frame,uint32 Glow,int Mode)
{
    const V Hub=Z*Axle;
    // Curved blade tips and alternating bright roots read as a turbine in motion.
    for(int J=0;J<9;++J)
    {
        const double A=40.*J;
        const V A0=Rim(A)*44,A1=Rim(A+21)*65,A2=Rim(A+24)*78;
        const V B0=Rim(A+17)*44,B1=Rim(A+43)*65,B2=Rim(A+53)*78;
        for(int Face:{-1,1})
        {
            const V F=X*Face;
            const V P=A0+F*9,Q=A1+F*6,R=A2+F*3,U=B0+F*9,W=B1+F*6,T=B2+F*3;
            if(Face==1)
            {
                Wheel.Quad(P,Q,W,U,J%3?Steel:Copper);
                Wheel.Quad(Q,R,T,W,Amber);
            }
            else
            {
                Wheel.Quad(P,U,W,Q,J%3?Steel:Copper);
                Wheel.Quad(Q,W,T,R,Amber);
            }
            Wheel.Tube(P,Q,2.1f,2.1f,Glow,4);
        }
        const V S=X*9,M=X*6,T=X*3;
        Wheel.Quad(A0-S,A1-M,A1+M,A0+S,Ink);
        Wheel.Quad(A1-M,A2-T,A2+T,A1+M,Ink);
        Wheel.Quad(B0+S,B1+M,B1-M,B0-S,Rust);
        Wheel.Quad(B1+M,B2+T,B2-T,B1-M,Rust);
        Wheel.Quad(A2-T,B2-T,B2+T,A2+T,Amber);
    }
    Frame.Tube(Hub-X*28,Hub+X*28,47,47,Ink,10);
    for(int Face:{-1,1})
    {
        const V F=X*Face;
        Frame.Tube(Hub+F*27,Hub+F*33,47,42,Amber,10);
        Frame.Tube(Hub+F*33,Hub+F*35,42,39,Glow,10);
        Frame.Tube(Hub+F*35,Hub+F*36,36,36,Steel,10);
        Badge(Frame,Hub+F*42,Glow,Mode,1.);
    }
}

// Reuse a silhouette for the broken contacts and the strike. Its endpoints
// stay anchored while the bright core rolls around the contact axis.
void Arc(FVMesh& M,V A,V B,V Side,V Bend,uint32 Tint,float Width)
{
    const V Along=B-A;
    constexpr int Offset[]={0,4,-3,1,-5,3,-4,2,0};
    V P=A;
    for(int I=1;I<=8;++I)
    {
        const V Q=A+Along*(I*.125)+Side*Offset[I]+Bend*(I==8?0:I%3-1);
        M.Tube(P,Q,Width,Width*.85f,Tint,5);
        M.Tube(P+Bend*.1,Q+Bend*.1,Width*.41f,Width*.4f,White,4);
        if(I==2 || I==5)
        {
            const V Elbow=Q+Along*.07-Side*Offset[I];
            M.Tube(Q,Elbow,Width*.51f,Width*.5f,Tint,4);
            M.Tube(Elbow,Elbow+Along*.1+Bend*2,Width*.5f,0,White,4);
        }
        P=Q;
    }
}

void Generator(const FVMLevel& Level,V Center,int Mode,FVMesh& Body,FVMesh& Wheel,FVMesh& Charge)
{
    const uint32 Glow=Mode==VMJunction::Shelter?Teal:Mode==VMJunction::Overload?Red:0xFFFFB543;
    Housing(Body,Level,Center,Glow);
    Rotor(Wheel,Body,Glow,Mode);
    Arc(Charge,-Y*42,Y*42,Z*2.6,X*9,Glow,2.7f);
    for(int J=0;J<14;++J)
    {
        const V P=Y*(J*8-52)+X*(J%3*8-8);
        const V D=V(0,J%4-1.5,3+J%3);
        Diamond(Charge,P+Z*(15+(7*J)%22),D,2,J%3?Glow:White);
    }
    FVMInk::Finish(Body,.65);
    FVMInk::Finish(Wheel,.4);
}

// Sample the perimeter on the actual walk surface. The ring never scales
// during a countdown, so its edge always agrees with server damage.
void Boundary(FVMesh& M,const FVMLevel& L,V C,double Radius,bool Shelter)
{
    const uint32 Glow=Shelter?Teal:Red;
    auto OnGround=[&](double A,double D){return Floor(L,C,Radial(A)*D)+Z*8;};
    for(int I=0;I<72;++I)
    {
        const double Angle=I*5.;
        const V A=OnGround(Angle,Radius),B=OnGround(Angle+5,Radius);
        M.Tube(A,B,5,5,Glow,5);
        if(I%3==0) M.Tube(OnGround(Angle,Radius-32),OnGround(Angle+5,Radius-32),3,3,White,4);
        if(I%6) continue;
        const V D=Radial(Angle);
        const V Tip=OnGround(Angle,Radius+(Shelter?-97:60));
        for(int Sign:{-1,1})
            M.Tube(OnGround(Angle+Sign*5,Radius+(Shelter?-44:7)),Tip,4,5,Glow,4);
        if(Shelter)
        {
            M.Tube(A,A+Z*27,11,5,Steel,6);
            Diamond(M,A+Z*38,Z*15,7,Teal);
        }
        else
        {
            M.Tube(A,A+Z*47+D*22,9,0,Red,4);
            M.Tube(A+Z*16,A+Z*60-D*8,5,0,White,4);
        }
    }
}

void Shelter(const FVMLevel& L,V C,FVMesh& Ground,FVMesh& Dome,FVMesh& Seal)
{
    const double Radius=VMJunction::ShelterRadius;
    Boundary(Ground,L,C,Radius,true);
    // Suspend a filigree canopy above the sight line, leave the walls open
    // for tracing enemies and hazards through the field.
    for(int J=0;J<8;++J)
    {
        const double A=45*J;
        auto Point=[&](int I)
        {
            const double Rise=I*UE_DOUBLE_PI/28;
            return Radial(A+I*3.)*(Radius*FMath::Cos(Rise))+Z*(227+221*FMath::Sin(Rise));
        };
        for(int I=0;I<12;++I)
            Dome.Tube(Point(I),Point(I+1),2.5f,2.5f,I%4==2?White:Teal,4);
        for(int I=0;I<6;++I)
        {
            const V U=Radial(A+7.5*I),W=Radial(A+7.5*(I+1));
            Dome.Tube(U*Radius+Z*227,W*Radius+Z*227,3,3,Teal,4);
            Dome.Tube(U*107+Z*445,W*107+Z*445,4,4,White,4);
        }
        const V Head=Radial(A)*Radius+Z*227;
        Diamond(Dome,Head,Z*31,12,Teal);
    }
    Badge(Seal,V::ZeroVector,Teal,VMJunction::Shelter,1.55);
}

void Storm(const FVMLevel& L,V C,FVMesh& Ground,FVMesh& Crown,FVMesh& Strike)
{
    const double Radius=VMJunction::ShockRadius;
    Boundary(Ground,L,C,Radius,false);
    for(int I=0;I<8;++I)
    {
        const double A=45.*I;
        const V D=Radial(A);
        const V Tip=D*Radius*.7;
        for(int Sign:{-1,1})
            Crown.Tube(Radial(A+Sign*9)*Radius*.88+Z*36,Tip,6,4,Red,5);
        Crown.Tube(D*Radius*.9+Z*64,D*Radius*.84+Z*13,4,3,White,4);
        const V Root=Floor(L,C,D*Radius*.36);
        Strike.Tube(Root,Root+D*145+Z*(75+(I%3)*62),13,0,I%2?Red:White,5);
    }
    for(int I=0;I<3;++I)
    {
        const V D=Radial(120.*I),T=Z^D;
        Arc(Strike,Z*1000+D*145,Z*11,D*19,T*72,I?Red:White,I?9.f:14.f);
    }
    // Keep the lethal center distinct from the boss's green root circles.
    Diamond(Ground,Z*58,Z*43,13,Red);
    Diamond(Ground,Z*111,Z*8,7,White);
}

void SetMesh(USceneComponent* Root,TWeakObjectPtr<UProceduralMeshComponent>& Slot,
             FVMesh& Model,V Center,bool CastShadow=false)
{
    if(Slot.IsValid()) Model.Apply(Slot.Get());
    else Slot=Model.Attach(Root,CastShadow);
    Slot->SetWorldTransform(FTransform(Center));
    Slot->SetVisibility(true);
}

void Hide(FVMJunctionView& View)
{
    if(View.Body.IsValid()) View.Body->SetVisibility(false);
    if(View.Wheel.IsValid()) View.Wheel->SetVisibility(false);
    if(View.Charge.IsValid()) View.Charge->SetVisibility(false);
}

void SiteVisual(AVMState& S,FVMJunctionView& View)
{
    if(View.Mode!=S.Run.Junction || !View.Body.IsValid())
    {
        View.Mode=S.Run.Junction;
        View.Center=VMJunction::Location(S);
        FVMesh Frame,Fan,ArcLight;
        Generator(S.Level,View.Center,View.Mode,Frame,Fan,ArcLight);
        auto* Root=S.Arena->GetRootComponent();
        SetMesh(Root,View.Body,Frame,View.Center,true);
        SetMesh(Root,View.Wheel,Fan,View.Center+Z*Axle);
        SetMesh(Root,View.Charge,ArcLight,View.Center+Z*(Axle+131));
    }
    const float T=View.Time;
    const float Turn=View.Mode==VMJunction::Bypass?12*FMath::Sin(T*2):
        View.Mode==VMJunction::Shelter?T*38:-T*110;
    View.Wheel->SetWorldRotation(Rot(0,0,Turn));
    View.Charge->SetWorldRotation(Rot(23*FMath::Sin(T*9),0,0));
    View.Charge->SetWorldScale3D(V(1,1,.85+.26*FMath::Sin(T*16)));
}

void FieldVisual(AVMState& S,FVMJunctionView& View)
{
    if(View.Mode!=3 || View.Center!=S.Run.GridPoint || !View.Body.IsValid())
    {
        S.Sound(13,.42f,.8f);
        View.Mode=3;
        View.Center=S.Run.GridPoint;
        FVMesh Ground,Dome,Seal;
        Shelter(S.Level,View.Center,Ground,Dome,Seal);
        auto* Root=S.Arena->GetRootComponent();
        SetMesh(Root,View.Body,Ground,View.Center);
        SetMesh(Root,View.Wheel,Dome,View.Center);
        SetMesh(Root,View.Charge,Seal,View.Center+Z*336);
    }
    const float T=View.Time;
    const float Fade=FMath::Clamp(S.Run.GridTime/1.6f,0.f,1.f);
    View.Wheel->SetWorldRotation(Rot(0,T*8,0));
    View.Wheel->SetWorldScale3D(V(1,1,.65+.35*Fade));
    View.Charge->SetWorldLocationAndRotation(View.Center+Z*(336+6*FMath::Sin(T*2)),Rot(0,T*25,0));
    View.Charge->SetWorldScale3D(V(.5+.5*Fade));
}

void StormVisual(AVMState& S,FVMJunctionView& View,float Dt)
{
    const bool Warn=S.Run.GridTime>0 && S.Run.GridTime<=VMJunction::Warning;
    if(Warn)
    {
        if(!View.Warning || View.Center!=S.Run.GridPoint || !View.Body.IsValid())
        {
            S.Sound(6,.58f,1.55f);
            View.Mode=4;
            View.Warning=true;
            View.Center=S.Run.GridPoint;
            FVMesh Ground,Crown,Bolt;
            Storm(S.Level,View.Center,Ground,Crown,Bolt);
            auto* Root=S.Arena->GetRootComponent();
            SetMesh(Root,View.Body,Ground,View.Center);
            SetMesh(Root,View.Wheel,Crown,View.Center);
            SetMesh(Root,View.Charge,Bolt,View.Center);
            View.Charge->SetVisibility(false);
        }
        const float F=S.Run.GridTime/VMJunction::Warning;
        // The descending crown is a fuse; the red floor rim stays fixed.
        View.Wheel->SetWorldLocationAndRotation(View.Center+Z*(48+328*F),Rot(0,View.Time*25,0));
        View.Wheel->SetWorldScale3D(V(.37+.63*F,.37+.63*F,1));
    }
    else if(View.Warning)
    {
        S.Sound(11,.7f,.64f);
        View.Warning=false;
        View.Impact=.33f;
        View.Wheel->SetVisibility(false);
        View.Charge->SetVisibility(true);
    }
    else if(View.Impact>0)
    {
        View.Impact-=Dt;
        if(View.Impact<=0) Hide(View);
        else
        {
            const double Width=.18+View.Impact*2.5;
            View.Charge->SetWorldScale3D(V(Width,Width,1));
        }
    }
}
}

void Tick(AVMState& S,float Dt)
{
    if(S.GetNetMode()==NM_DedicatedServer || !FApp::CanEverRender() || !S.Arena.IsValid()) return;
    auto& View=S.JunctionView;
    const auto& R=S.Run;
    // Arena owns the components and destroys them when a new room is built.
    if(View && View->Room!=R.Serial) View.Reset();
    const bool AtSite=VMJunction::Site(R) && S.Level.JunctionPath;
    if(!AtSite && (!VMJunction::Boss(R) || R.GridTime<0 || (R.Junction==VMJunction::Shelter && R.GridTime<=0)))
    {
        if(View)
        {
            Hide(*View);
            View.Reset();
        }
        return;
    }
    if(!View)
    {
        View=MakeShared<FVMJunctionView>();
        View->Room=R.Serial;
    }
    const auto* P=Cast<AVMPilot>(UGameplayStatics::GetPlayerPawn(&S,0));
    const bool Paused=P && S.GetNetMode()==NM_Standalone && P->Screen!=VM::None;
    const float Step=Paused?0.f:Dt;
    View->Time+=Step*(P?FMath::Clamp(P->Shake,0.f,1.f):1.f);
    if(AtSite) SiteVisual(S,*View);
    else if(R.Junction==VMJunction::Shelter) FieldVisual(S,*View);
    else StormVisual(S,*View,Step);
}
}
