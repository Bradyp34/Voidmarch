#include "VMCrown.h"
#include "VMGame.h"
#include "VMInk.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

// Owned by the same actor as the creature. All three assemblies are cosmetic,
// including the ground mark, which stays put when its caster moves.
namespace VMCrown
{
struct FVisual
{
    TWeakObjectPtr<UProceduralMeshComponent> Diadem,Charge,Mark;
    int32 Id=INDEX_NONE;
    float Age=0;
    FVector Target=FVector::ZeroVector;
};
namespace Regalia
{
using V=FVector;
using R=FRotator;
const V Up=V::UpVector;
constexpr uint32 Ink=0x16132B,Bronze=0xAC5330,Gold=0xFFD17B,White=0xFFFFF4CE,Alert=0xFFFF4930;

V Ray(double Degrees)
{
    const double A=FMath::DegreesToRadians(Degrees);
    return V(FMath::Cos(A),FMath::Sin(A),0);
}

void Band(FVMesh& M,int Sides,double Z,double H,double Rad,double Flare,uint32 C)
{
    V A=Ray(0);
    for(int I=1;I<=Sides;++I)
    {
        const V B=Ray(I*360./Sides);
        const V L=A*Rad+Up*Z,U=L+A*Flare+Up*H;
        const V W=B*Rad+Up*Z,T=W+B*Flare+Up*H;
        M.Quad(L,W,T,U,C);
        M.Quad(U,T,T-B*5,U-A*5,C);
        M.Quad(T-B*5,W-B*5,L-A*5,U-A*5,Ink);
        M.Quad(W,L,L-A*5,W-B*5,Bronze);
        A=B;
    }
}

// Faceted kite with a contrasting folded ridge. Broad face looks outwards
// along the radial axis, so the silhouette survives a side-on approach.
void Petal(FVMesh& M,V D,V Base,V Tip,double Width,double Depth,uint32 Face,uint32 Edge,double Fold=.45)
{
    const V Cross=(D^(Tip-Base)).GetSafeNormal();
    const V Mid=FMath::Lerp(Base,Tip,Fold);
    const V L=Mid+Cross*Width,H=Mid-Cross*Width;
    const V Front=Mid+D*Depth,Back=Mid-D*Depth*.6;
    M.Tri(Base,H,Front,Face); M.Tri(Front,H,Tip,Face);
    M.Tri(Base,Front,L,Edge); M.Tri(L,Front,Tip,Edge);
    M.Tri(Base,Back,H,Ink); M.Tri(Tip,H,Back,Ink);
    M.Tri(Base,L,Back,Bronze); M.Tri(Back,L,Tip,Bronze);
}

void Jewel(FVMesh& M,V At,V D,double Radius,uint32 C)
{
    M.Tube(At-D,At,0,Radius,C,5);
    M.Tube(At,At+D,Radius,0,C,5);
}

void Forge(FVMesh& M,int Id)
{
    const uint32 Tint=Info(Id).Tint,Light=Tint|0xff000000u;
    // A rolled gilt rim with a luminous inlay shared by all six castings.
    Band(M,16,-12,5,27,6,Bronze);
    Band(M,16,-7,4,33,1,Light);
    Band(M,16,-3,9,34,4,Ink);
    Band(M,16,6,3,38,0,Gold);
    for(int I=0;I<8;++I)
    {
        const V N=Ray(I*45.);
        Petal(M,N,N*36-Up*7,N*39+Up*12,7,4,Bronze,Gold);
        Jewel(M,N*41+Up*2,Up*5,3.5,Light);
    }

    if(Id==Eclipse)
    {
        // A dark sun in a split pair of ascending gold crescents.
        M.Oval(Up*32,V(22),Ink,R::ZeroRotator,12,6);
        for(int I=0;I<2;++I)
        {
            const V Axis=Ray(90*I);
            auto Rim=[&](double Angle,double Radius)
            {
                const V U=Ray(Angle);
                return Up*32+(Axis*U.X+Up*U.Y)*Radius;
            };
            for(int J=0;J<14;++J)
            {
                const double A=J*25.7142857;
                M.Tube(Rim(A,24),Rim(A+23,24),2,2,Light,5);
            }
            for(int S:{-1,1})
            {
                V Last=Axis*(S*29);
                for(int J=1;J<=7;++J)
                {
                    const V Tip=Axis*(S*(29+23*FMath::Sin(J*.42)))+Up*(8.5*J);
                    M.Tube(Last,Tip,10-J,9-J,J<=4?Tint:Gold,7);
                    Last=Tip;
                }
                Jewel(M,Last+Up*4,Up*7,4,White);
            }
        }
        return;
    }

    const int N=Id==Briar?5:Id==Bastion?8:6;
    for(int I=0;I<N;++I)
    {
        const double Angle=I*360./N;
        const V D=Ray(Angle),Side=Up^D;
        const V Foot=D*33+Up*4;
        if(Id==Ember)
        {
            // Swept tongues of fire, a white-hot cleft and a floating cinder.
            const V Knee=D*43+Side*7+Up*29,Tip=D*53-Side*11+Up*56;
            Petal(M,D,Foot,Tip,16,10,0xB32822,0xF65722,.38);
            Petal(M,D,Foot+D*4,Knee+Side*10+Up*8,10,8,Light,Gold);
            Petal(M,D,Knee-Side*9+D*9,Tip,6,4,Gold,Light);
            Jewel(M,D*47+Side*13+Up*50,Up*7,3,Light);
        }
        else if(Id==Storm)
        {
            // Stepped bolts. Each elbow reverses across the radial plane.
            const V A=D*42+Side*11+Up*24,B=D*47-Side*9+Up*29;
            const V Tip=D*59+Side*14+Up*53;
            M.Tube(Foot,A,11,6,Tint,4);
            M.Tube(A,B,7,8,Light,4);
            M.Tube(B,Tip,10,0,Light,4);
            M.Tube(Foot+D*10,A+D*6,2,1,White,4);
            M.Tube(B+D*7,Tip,3,0,White,4);
        }
        else if(Id==Rime)
        {
            // A long hexagonal shaft, cut spear point and forked frost branches.
            const V Knee=D*42+Up*39,Tip=D*47+Up*62;
            M.Tube(Foot,Knee,8,12,Tint,6);
            M.Tube(Knee,Tip,12,0,Light,6);
            M.Tube(Foot+D*8,Knee+D*11,1,3,White,4);
            for(int S:{-1,1})
            {
                const V End=D*51+Side*(S*17)+Up*37;
                Petal(M,D,D*38+Up*12,End,5,5,0x337BD4,Light);
            }
        }
        else if(Id==Briar)
        {
            const V Stem=D*46+Up*27,Bud=D*39+Up*50;
            M.Tube(Foot,Stem,6,5,0x32543B,5);
            M.Tube(Stem,Bud,5,2,0x60B35B,5);
            for(int S:{-1,1})
            {
                const V Leaf=D*52+Side*(S*23)+Up*(S>0?41:28);
                Petal(M,D,D*42+Up*14,Leaf,11,6,Tint,0x308D4C);
                M.Tube(Stem+D*6,Leaf,2,0,Light,5);
            }
            M.Oval(Bud,V(11,12,13),Tint,R::ZeroRotator,7,4);
            Jewel(M,Bud+D*8,Up*13,6,Light);
            M.Tube(Stem,Stem+D*16+Up*8,5,0,Gold,5);
        }
        else
        {
            // Battlements with inlaid, outward-facing shields.
            const R Lean(0,Angle,0);
            M.Box(D*39+Up*23,V(12,23,34),Tint,Lean);
            M.Box(D*40+Up*40,V(16,24,8),Gold,Lean);
            for(int S:{-1,1}) M.Box(D*40+Side*(S*8)+Up*49,V(15,8,11),Gold,Lean);
            Petal(M,D,D*49+Up*7,D*49+Up*39,11,4,Ink,0x35324B,.65);
            Petal(M,D,D*54+Up*13,D*54+Up*35,6,2,Light,White,.68);
        }
    }
}

// The outward notches sit on the actual damage radius. Sample each endpoint
// separately on ramps and avoid stretching a bright line across a cliff.
void FootprintArt(FVMesh& M,const FVMLevel& L,V Center,int Id)
{
    const float Radius=Info(Id).Radius;
    const uint32 Light=Info(Id).Tint|0xff000000u;
    auto Ground=[&](double Angle,double Distance)
    {
        V P=Center+Ray(Angle)*Distance;
        P.Z=L.Floor(P);
        for(const FBox& B:L.Solids)
            if(B.Max.Z>P.Z && B.Max.Z<=Center.Z+9 && B.IsInsideXY(P)) P.Z=B.Max.Z;
        return P-Center+Up*7;
    };
    for(int I=0;I<48;++I)
    {
        const double A=I*7.5;
        const V Start=Ground(A,Radius),End=Ground(A+7.5,Radius);
        if(FMath::Abs(Start.Z-End.Z)<35)
        {
            M.Tube(Start,End,6,6,Alert,5);
            if(I%2==0) M.Tube(Start+Up*5,End+Up*5,2,2,White,4);
        }
        if(I%6) continue;
        const V Peak=Start+Up*76;
        M.Tube(Start,Peak,4,1,Alert,4);
        Jewel(M,Peak,Up*11,4,Light);
        for(int Side:{-1,1})
        {
            const V Wing=Ground(A+Side*5,Radius-60);
            if(FMath::Abs(Wing.Z-Start.Z)<40) M.Tube(Wing,Start,5,6,Light,4);
            M.Tube(Peak+Ray(A+90)*Side*12-Up*2,Peak-Up*21,3,3,Alert,4);
        }
    }
    // A scorch sun, paired lightning strikes or a snowflake at the epicentre.
    for(int I=0;I<6;++I)
    {
        const double A=60.*I;
        const V Base=Ground(A,8),Tip=Ground(A,74);
        if(FMath::Abs(Base.Z-Tip.Z)>37) continue;
        if(Id==Storm)
        {
            const V Joint=Ground(A+19,37),Elbow=Ground(A-11,43);
            M.Tube(Base,Joint,4,4,Light,4);
            M.Tube(Joint,Elbow,4,5,White,4);
            M.Tube(Elbow,Tip,6,0,Light,4);
        }
        else if(Id==Rime)
        {
            M.Tube(Base,Tip,3,4,Light,4);
            for(int Side:{-1,1}) M.Tube(Ground(A,38),Ground(A+Side*20,54),3,3,White,4);
        }
        else
        {
            M.Tube(Base,Ground(A+16,38),5,10,Light,5);
            M.Tube(Ground(A+16,38),Tip,10,0,Alert,5);
        }
    }
}

// Six orbiting seals close towards the crown as the strike approaches.
// All progress changes are component transforms, never per-frame mesh uploads.
void Seals(FVMesh& M,int Id)
{
    const uint32 Tint=Info(Id).Tint|0xff000000u;
    for(int I=0;I<6;++I)
    {
        const V D=Ray(60.*I),Side=Up^D,C=D*89;
        if(Id==Briar)
        {
            M.Tube(C-Up*13,C+Up*13,4,4,Tint,4);
            M.Tube(C-Side*13,C+Side*13,4,4,Tint,4);
        }
        else if(Id==Eclipse)
        {
            for(int J:{-1,1}) M.Tube(C-Side*9+Up*(13*J),C+Side*6,3,5,Tint,4);
        }
        else if(Id==Bastion) Petal(M,D,C-Up*15,C+Up*10,10,5,Tint,White,.72);
        else
        {
            Jewel(M,C,Up*14,7,Tint);
            Jewel(M,C+Up*23,Up*6,3,White);
        }
    }
}

void Recycle(TSharedPtr<FVisual>& View)
{
    if(!View) return;
    for(auto Slot:{View->Diadem,View->Charge,View->Mark}) if(Slot.IsValid()) Slot->DestroyComponent();
    View.Reset();
}

void Present(AVMState& S,FVMPuppet& Puppet,const FVMFoe& F,float Dt,float Motion)
{
    auto& View=Puppet.CrownArt;
    const int Id=F.Crown;
    if(Id<0 || Id>=Count || F.HP<=0 || !Puppet.Actor.IsValid())
    {
        Recycle(View);
        return;
    }
    auto* Root=Puppet.Actor->GetRootComponent();
    if(!Root) return;
    if(!View || View->Id!=Id || !View->Diadem.IsValid() || !View->Charge.IsValid() ||
        View->Diadem->GetOwner()!=Puppet.Actor.Get())
    {
        Recycle(View);
        View=MakeShared<FVisual>();
        View->Id=Id;
        FVMesh Body,Shards;
        Forge(Body,Id);
        FVMInk::Finish(Body,.94);
        View->Diadem=Body.Attach(Root,false);
        View->Diadem->SetAbsolute(true,true,true);
        Seals(Shards,Id);
        View->Charge=Shards.Attach(Root,false);
        View->Charge->SetAbsolute(true,true,true);
    }
    auto& A=*View;
    A.Age=FMath::Fmod(A.Age+Dt*Motion,360.f);
    const float CastTime=FMath::Clamp(F.CrownCast,0.f,1.f);
    const float Strength=FMath::SmoothStep(0.f,1.f,CastTime);
    const double Size=F.Size()*(.2+.8*FMath::SmoothStep(.04f,.55f,F.Arrival));
    const double Height=F.Type==0?130.:F.Type==1?223.:245.;
    const V Center=Root->GetComponentLocation()+Up*(Height+Motion*(3*FMath::Sin(A.Age*2.6)+7*Strength))*F.Size();
    const R Yaw(0,12.+A.Age*15,0);
    A.Diadem->SetWorldTransform(FTransform(Yaw,Center,V(Size,Size,Size*(1+.1*Strength*Motion))));
    const bool Charging=CastTime>0;
    if(A.Charge->IsVisible()!=Charging) A.Charge->SetVisibility(Charging);
    if(Charging)
    {
        const double Reach=Size*(1.05-.32*Motion*Strength);
        const V Hub=Center+Up*(26+(31-49*Strength)*Motion)*Size;
        A.Charge->SetWorldTransform(FTransform(R(0,-A.Age*38,0),Hub,V(Reach,Reach,Size)));
    }
    if(Charging && Id<=Rime)
    {
        if(!A.Mark.IsValid() || !A.Target.Equals(F.CrownPoint,.1))
        {
            A.Target=F.CrownPoint;
            FVMesh Ground;
            FootprintArt(Ground,S.Level,A.Target,Id);
            if(!A.Mark.IsValid())
            {
                A.Mark=Ground.Attach(Root,false);
                A.Mark->SetAbsolute(true,true,true);
            }
            else Ground.Apply(A.Mark.Get());
            A.Mark->SetWorldTransform(FTransform(A.Target));
        }
        if(!A.Mark->IsVisible()) A.Mark->SetVisibility(true);
    }
    else if(A.Mark.IsValid() && A.Mark->IsVisible()) A.Mark->SetVisibility(false);
}
}

void Visual(AVMState& S,FVMPuppet& Puppet,const FVMFoe& F,float Dt)
{
    if((F.Crown<0 && !Puppet.CrownArt) || S.GetNetMode()==NM_DedicatedServer) return;
    const auto* P=::Cast<AVMPilot>(UGameplayStatics::GetPlayerPawn(&S,0));
    const bool Paused=P && S.GetNetMode()==NM_Standalone && P->Screen!=VM::None;
    Regalia::Present(S,Puppet,F,Paused?0.f:Dt,P?FMath::Clamp(P->Shake,0.f,1.f):1.f);
}

#if !UE_BUILD_SHIPPING
bool TestArt(AVMState& S)
{
    using Regalia::V;
    if(!S.Test || S.GetNetMode()!=NM_Standalone) return false;
    AActor* Actor=S.GetWorld()->SpawnActor<AActor>();
    if(!Actor) return false;
    auto* Root=NewObject<USceneComponent>(Actor);
    Actor->SetRootComponent(Root);
    Root->RegisterComponent();
    FVMPuppet Puppet;
    Puppet.Actor=Actor;
    FVMFoe F;
    F.HP=F.MaxHP=500;
    F.Arrival=1;
    F.CrownPoint=S.Level.Start;
    Root->SetWorldLocation(S.Level.Start+V(1300,0,0));
    int Errors=0,Checks=0,Peak=0;
    auto Check=[&](bool Ok,const TCHAR* Why)
    {
        ++Checks;
        if(!Ok)
        {
            ++Errors;
            UE_LOG(LogTemp,Error,TEXT("VM CROWN ART FAIL id=%d %s"),F.Crown,Why);
        }
    };
    auto Triangles=[&](UProceduralMeshComponent* Mesh)
    {
        if(!Mesh || !Mesh->IsRegistered() || !Mesh->IsVisible() || Mesh->GetNumSections()!=1 ||
            Mesh->GetCollisionEnabled()!=ECollisionEnabled::NoCollision) return 0;
        const auto* Section=Mesh->GetProcMeshSection(0);
        if(!Section || Section->ProcVertexBuffer.ContainsByPredicate([](const FProcMeshVertex& Vert){
            return Vert.Position.ContainsNaN() || Vert.Normal.ContainsNaN();
        })) return 0;
        return Section->ProcIndexBuffer.Num()/3;
    };
    Visual(S,Puppet,F,.01f);
    Check(!Puppet.CrownArt,TEXT("ordinary enemies allocate nothing"));
    for(int Id=0;Id<Count;++Id)
    {
        F.Crown=Id;
        F.Type=Id%3;
        F.CrownCast=0;
        Visual(S,Puppet,F,.01f);
        if(!Puppet.CrownArt){Check(false,TEXT("elite allocated"));break;}
        auto& A=*Puppet.CrownArt;
        auto* Crown=A.Diadem.Get();
        auto* Pulse=A.Charge.Get();
        if(!Crown || !Pulse){Check(false,TEXT("crown and charge"));break;}
        int Tris=Triangles(Crown);
        Check(A.Id==Id && Tris>0 && !Pulse->IsVisible() && !A.Mark.IsValid(),TEXT("idle silhouette"));
        const double Offset=Crown->GetComponentLocation().Z-Root->GetComponentLocation().Z;
        Check(Offset>(F.Type==0?120.:210.),TEXT("clear of eyes"));
        F.CrownCast=.16f;
        Regalia::Present(S,Puppet,F,.2f,1.f);
        const int PulseTris=Triangles(Pulse);
        Check(PulseTris>0 && (A.Mark.IsValid()==(Id<=Rime)),TEXT("only ground spells create marks"));
        Tris+=PulseTris;
        const double Before=Pulse->GetComponentScale().X;
        auto* Mark=A.Mark.Get();
        Root->SetWorldLocation(Root->GetComponentLocation()+V(10,-45,9));
        F.CrownCast=.90f;
        Regalia::Present(S,Puppet,F,.2f,1.f);
        Check(Pulse->GetComponentScale().X<Before && Pulse==A.Charge.Get(),TEXT("seals converge without new geometry"));
        if(Mark)
        {
            const int FloorTris=Triangles(Mark);
            Tris+=FloorTris;
            Check(FloorTris>0 && Mark->GetComponentLocation().Equals(F.CrownPoint,.1),TEXT("mark fixed to ground"));
            // Allow for the 6 cm paint stroke surrounding the danger radius.
            double Reach=0;
            if(const auto* Section=Mark->GetProcMeshSection(0))
                for(const auto& Vertex:Section->ProcVertexBuffer)
                    Reach=FMath::Max(Reach,Vertex.Position.Size2D());
            Check(FMath::Abs(Reach-Info(Id).Radius)<=7,TEXT("mark follows hit radius"));
            F.CrownPoint.X+=16;
            Regalia::Present(S,Puppet,F,.1f,1.f);
            Check(A.Mark.Get()==Mark && Mark->GetComponentLocation().Equals(F.CrownPoint,.1),TEXT("retarget with reuse"));
        }
        Peak=FMath::Max(Peak,Tris);
        Regalia::Present(S,Puppet,F,.3f,0.f);
        const FTransform Fixed=Pulse->GetComponentTransform();
        F.CrownCast=.95f;
        Regalia::Present(S,Puppet,F,.3f,0.f);
        Check(Pulse->GetComponentTransform().Equals(Fixed),TEXT("reduced motion"));
        F.CrownCast=0;
        Visual(S,Puppet,F,.02f);
        Check(!Pulse->IsVisible() && (!Mark || !Mark->IsVisible()),TEXT("interrupt hides warning"));
    }
    Check(Peak>0 && Peak<10000,TEXT("single elite triangle budget"));
    F.HP=0;
    Visual(S,Puppet,F,.01f);
    Check(!Puppet.CrownArt,TEXT("death cleans up"));
    Actor->Destroy();
    UE_LOG(LogTemp,Display,TEXT("VM CROWN ART types=%d checks=%d peak_triangles=%d errors=%d"),int(Count),Checks,Peak,Errors);
    return !Errors;
}
#endif
}
