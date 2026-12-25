#include "VMAwakenArt.h"
#include "VMGame.h"
#include "VMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"

namespace VMAwaken
{
namespace RelicArt
{
using V=FVector;
const V X(1,0,0),Y(0,1,0),Z(0,0,1);
enum ERelic : int32 {Siphon,Web,Fuse,Frost,Starling,Heart,Reactor,Bounty,Shell,Split,Rewind,Leech,Themes};
static_assert(Themes==UE_ARRAY_COUNT(VM::Artifacts));
constexpr int MaxTargets=6;
constexpr uint32 Ink=0x100F25,Hot=0xBEFFF7D4;
constexpr float Life[]={.69f,.51f,.68f,.78f,.49f,.95f,.71f,.46f,.57f,.48f,.55f,.67f};
static_assert(Themes==UE_ARRAY_COUNT(Life));

struct FColorway
{
    uint32 Glow,Enamel,Shadow;
    explicit FColorway(int Id)
    {
        const uint32 Hue=VM::Artifacts[Id].Color;
        Glow=Hue|0xa0000000u;
        Enamel=Hue|0x20000000u;
        Shadow=((Hue&0xfcfcfc)>>2)+0x110D1B;
    }
};

V Ray(double Degrees)
{
    const double A=FMath::DegreesToRadians(Degrees);
    return Y*FMath::Cos(A)+Z*FMath::Sin(A);
}

// Local +X points downrange. Each folded vane has a bright spine, a
// darker back and a contrasting edge when seen from the other side.
void Vane(FVMesh& M,V A,V B,V Normal,double Width,uint32 Color,uint32 Edge=Hot,double Peak=.40)
{
    const V Axis=(B-A).GetSafeNormal();
    const V Side=(Axis^Normal).GetSafeNormal();
    const V Mid=FMath::Lerp(A,B,Peak),Depth=(Side^Axis)*(.55*Width);
    const V L=Mid-Side*Width,R=Mid+Side*Width,Front=Mid+Depth,Back=Mid-Depth;
    M.Tri(A,R,Front,Color); M.Tri(Front,R,B,Color);
    M.Tri(A,Front,L,Edge); M.Tri(L,Front,B,Edge);
    M.Tri(A,L,Back,Ink); M.Tri(Back,L,B,Ink);
    M.Tri(A,Back,R,Color); M.Tri(R,Back,B,Color);
}

void Bow(FVMesh& M,V Center,double Start,double End,double Radius,double Width,uint32 Color,int Steps)
{
    V A=Ray(Start);
    for(int I=1;I<=Steps;++I)
    {
        const V B=Ray(FMath::Lerp(Start,End,double(I)/Steps));
        M.Quad(Center+A*Radius,Center+B*Radius,Center+B*(Radius+Width),Center+A*(Radius+Width),Color);
        A=B;
    }
}

void Coin(FVMesh& M,V At,V Axis,double R,const FColorway& C)
{
    M.Tube(At-Axis*(R*.17),At+Axis*(R*.17),R,R,C.Shadow,10);
    for(double Sign:{-1.,1.})
    {
        const V Face=At+Axis*(Sign*R*.17);
        M.Tube(Face,Face+Axis*(Sign*R*.04),R*.90,R*.81,C.Glow,10);
        M.Tube(Face+Axis*(Sign*R*.04),Face+Axis*(Sign*R*.07),R*.60,R*.60,Ink,10);
        M.Tube(Face+Axis*(Sign*R*.07),Face+Axis*(Sign*R*.14),R*.45,R*.39,Hot,4);
    }
}

// The primary shape is kept open around the sight. For near-field powers
// it sits around the caster for others and below the sight for the owner.
void Crest(FVMesh& M,int Id)
{
    const FColorway C(Id);
    switch(Id)
    {
    case Siphon:
        // Three cupped petals collect the streams of blood.
        for(int I=0;I<3;++I)
        {
            const double A=I*120.+30.;
            Bow(M,V::ZeroVector,A-47.,A+47.,60.,9.,C.Shadow,8);
            Bow(M,-X,A-46.,A+46.,64.,3.,C.Glow,8);
            Vane(M,Ray(A)*54.,Ray(A)*105.,-X,10.,C.Glow,C.Enamel,.67);
            for(double Sign:{-1.,1.})
                Vane(M,Ray(A)*62.,Ray(A+Sign*36.)*92.,-X,8.,C.Enamel,C.Glow);
        }
        break;
    case Web:
        for(int I=0;I<6;++I)
        {
            const V D=Ray(I*60.),Next=Ray(I*60.+60.);
            Vane(M,D*48.,D*93.,-X,6.,C.Glow);
            const V Bend=(D+Next)*29.;
            M.Tube(D*76.,Bend,3,2,C.Enamel,4);
            M.Tube(Bend,Next*76.,2,3,C.Glow,4);
        }
        break;
    case Fuse:
        // The broken brass jackets of a cluster round.
        for(double Sign:{-1.,1.})
        {
            for(int I=0;I<3;++I)
            {
                const V D=Ray(90.+Sign*(34.+I*30.));
                const V Heel=D*49.,Tip=D*(I==1?107.:86.);
                Vane(M,Heel,Tip,-X,12.,C.Shadow,C.Enamel,.72);
                M.Tube(Heel-X*4.,Tip-X*5.,3,0,0xB1FF5224,4);
                M.Tube(Heel,Heel+D*5.,9,9,C.Glow,6);
            }
            Vane(M,Y*Sign*48.-Z*20.,Y*Sign*80.-Z*49.,-X,5.,C.Glow);
        }
        break;
    case Frost:
        for(int I=0;I<6;++I)
        {
            const V D=Ray(I*60.+30.),N=X^D;
            Vane(M,D*48.,D*110.,-X,6.,C.Enamel);
            for(double Sign:{-1.,1.})
            {
                Vane(M,D*73.,D*93.+N*(Sign*18.),-X,4.,C.Glow);
                Vane(M,D*54.,D*72.+N*(Sign*23.),-X,5.,C.Shadow,C.Enamel);
            }
        }
        break;
    case Starling:
        // Scissor cut with feathered, swept-back tips.
        for(double Sign:{-1.,1.})
        {
            const V Root=Y*Sign*39.-Z*32.;
            for(int I=0;I<4;++I)
            {
                const V Tip=Y*Sign*(128.-12.*I)+Z*(67.-29.*I)+X*(I*4.);
                Vane(M,Root+Z*(12.-I*6.),Tip,-X,9.-I,C.Glow,I%2?C.Enamel:Hot);
            }
            Vane(M,Root,Root-Y*Sign*21.-Z*47.,-X,4.,C.Enamel);
        }
        break;
    case Heart:
        // A phoenix with paired wings rising from an open heart.
        for(double Sign:{-1.,1.})
        {
            const V Chest=Y*Sign*48.;
            Vane(M,-Z*63.,Chest,-X,9.,C.Enamel,C.Glow);
            Vane(M,Chest,Chest+Z*47.-Y*Sign*23.,-X,12.,C.Glow,0x9BFF5127);
            Vane(M,Chest+Z*47.-Y*Sign*23.,Z*26.,-X,5.,C.Glow);
            for(int I=0;I<5;++I)
            {
                const V Base=Chest-Z*(I*7.);
                const V Tip=Y*Sign*(97.+FMath::Sin(I*.75)*19.)+Z*(84.-I*31.);
                Vane(M,Base,Tip,-X,10.-I,0x76FF6126,I%2?C.Glow:Hot,.62);
            }
        }
        break;
    case Reactor:
        for(int I=0;I<4;++I)
        {
            const double A=I*90.;
            for(int J=0;J<6;++J)
            {
                const V P=Ray(A+J*13.)*(111.-J*10.)+X*(J*5.);
                const V Q=Ray(A+(J+1)*13.)*(101.-J*10.)+X*((J+1)*5.);
                M.Tube(P,Q,7-J,6-J,J<4?C.Enamel:Hot,4);
            }
            Vane(M,Ray(A+8.)*95.,Ray(A+37.)*59.,-X,7.,C.Glow);
        }
        break;
    case Bounty:
        for(int I=0;I<3;++I)
        {
            const double A=I*120.-30.;
            Coin(M,Ray(A)*71.,X,17.,C);
            Bow(M,V::ZeroVector,A+21.,A+96.,64.,3.,C.Enamel,6);
            Vane(M,Ray(A+14.)*87.,Ray(A+52.)*98.,-X,3.,C.Glow);
        }
        break;
    case Shell:
        // Imbricated armor with a row of turquoise spikes.
        for(int I=0;I<8;++I)
        {
            const V D=Ray(I*45.),N=X^D;
            Vane(M,D*45.,D*93.,-X,21.,C.Shadow,C.Enamel,.67);
            Vane(M,D*63.-X*8.,D*124.-X*11.,-X,7.,C.Glow);
            Vane(M,D*82.-N*14.,D*95.-N*31.,-X,5.,C.Enamel);
        }
        break;
    case Split:
        for(int I=0;I<7;++I)
        {
            const V D=Ray(I*51.42857),N=X^D;
            Vane(M,D*41.,D*108.+N*32.,-X,12.,C.Glow,C.Enamel,.26);
            Vane(M,D*48.,D*78.-N*8.,-X,5.,C.Shadow,C.Glow);
        }
        break;
    case Rewind:
        // Reverse ticks and a pair of hammer heads.
        Bow(M,V::ZeroVector,12.,166.,65.,5.,C.Glow,12);
        Bow(M,V::ZeroVector,192.,346.,65.,5.,C.Glow,12);
        for(int I=0;I<12;++I)
        {
            const V D=Ray(I*30.);
            Vane(M,D*72.,D*(I%3?81.:94.),-X,3.,C.Enamel);
        }
        for(double Sign:{-1.,1.})
        {
            const V A=Y*Sign*67.;
            M.Box(A+Z*Sign*16.,V(9,9,39),C.Shadow);
            M.Box(A,V(15,42,20),C.Enamel);
            for(double Side:{-1.,1.}) M.Box(A+Y*Side*19.,V(19,5,24),C.Glow);
        }
        break;
    case Leech:
        for(int I=0;I<6;++I)
        {
            const V P=Ray(I*60.+30.),Q=Ray(I*60.+90.);
            M.Tube(P*78.,Q*78.,4,4,C.Enamel,4);
            Vane(M,P*55.,P*88.,-X,9.,C.Glow,C.Shadow);
            M.Tube(P*104.,(P+Q)*52.,2,3,Hot,4);
        }
        break;
    }
}

// Beams occupy the interval [0,100] on X. All other motifs use their own
// origin so impacts and projectiles can move independently of the crest.
void Detail(FVMesh& M,int Id)
{
    const FColorway C(Id);
    if(Id==Web)
    {
        V Last=V::ZeroVector;
        for(int I=1;I<=8;++I)
        {
            const V D=Ray(I*141.);
            const V Next=X*(12.5*I)+(I==8?V::ZeroVector:D*(I%2?9.:4.));
            M.Tube(Last,Next,3.,2.,C.Enamel,4);
            M.Tube(Last-X,Next-X,1.4,1.,Hot,4);
            if(I==2 || I==5)
            {
                const V End=Next+X*12.+D*14.;
                M.Tube(Next,End,2.,1.,C.Glow,4);
                M.Tube(End,End+X*13.-D*5.,1.,0.,Hot,4);
            }
            Last=Next;
        }
    }
    else if(Id==Starling || Id==Bounty)
    {
        M.Tube(V::ZeroVector,X*100.,2.,1.,Hot,4);
        for(double Sign:{-1.,1.})
        {
            const V D=Y*Sign;
            Vane(M,X*2.+D*5.,X*98.+D*5.,Z,2.,C.Glow);
            if(Id==Starling)
            {
                Vane(M,D*22.,X*93.+D*38.,Z,6.,C.Glow,C.Enamel);
                Vane(M,D*51.-Z*5.,X*73.+D*54.,Z,3.,C.Glow);
            }
        }
    }
    else if(Id==Siphon || Id==Leech || Id==Reactor)
    {
        const int N=Id==Reactor?5:3;
        for(int I=0;I<N;++I)
        {
            const V D=Ray(I*360./N);
            const V Tip=X*(Id==Leech?8.:19.);
            Vane(M,-X*28.+D*9.,Tip,D,7.,C.Enamel,C.Glow,.7);
            Vane(M,-X*54.+D*21.,D*11.,D,2.6,C.Glow);
            if(Id==Leech)
            {
                const V A=D*14.,B=Ray((I+1)*360./N)*14.;
                M.Tube(A,B,2.,2.,Hot,4);
                M.Tube(A,Tip,2.,1.,C.Glow,4);
            }
        }
    }
    else if(Id==Fuse)
    {
        M.Tube(-X*11.,X*9.,9.,10.,C.Enamel,6);
        M.Tube(X*9.,X*24.,10.,0.,Hot,6);
        for(int I=0;I<4;++I)
        {
            const V D=Ray(I*90.);
            Vane(M,-X*21.+D*17.,X*4.+D*8.,X^D,5.,C.Shadow,C.Glow);
        }
        M.Tube(-X*16.,-X*75.,9.,0.,0x9CFF592D,6);
        M.Tube(-X*19.,-X*86.,6.,0.,C.Glow,4);
    }
    else if(Id==Frost)
    {
        for(int I=0;I<5;++I)
        {
            const V D=Ray(I*72.);
            Vane(M,D*42.-X*13.,D*65.+X*(I%2?94.:143.),X^D,20.,C.Enamel,Hot,.66);
            Vane(M,D*54.,D*95.+X*51.,X^D,11.,C.Glow,C.Shadow);
        }
    }
    else if(Id==Heart)
    {
        for(int I=0;I<4;++I)
        {
            const V D=Ray(I*90.+45.),N=X^D;
            Vane(M,D*26.,D*65.+N*36.,-X,10.,C.Enamel,0xBCFF8026);
            Vane(M,D*54.,D*82.+N*15.,-X,6.,C.Glow);
        }
    }
    else if(Id==Shell)
    {
        for(int I=0;I<3;++I)
        {
            const V D=Ray(I*120.);
            Vane(M,-X*39.+D*13.,X*33.,D,10.,C.Shadow,C.Glow);
            M.Tube(-X*29.+D*15.,X*24.,2.,.5,Hot,4);
        }
    }
    else if(Id==Split)
    {
        Vane(M,-X*37.,X*53.,Z,14.,C.Enamel,Hot,.34);
        for(double Sign:{-1.,1.})
            Vane(M,-X*57.+Y*(Sign*29.),X*24.,Z,6.,C.Glow,C.Shadow);
        M.Tube(-X*41.,-X*28.,7.,4.,C.Glow,6);
    }
    else if(Id==Rewind)
    {
        M.Box(Y*24.+Z*34.,V(11.,9.,89.),C.Enamel,FRotator(0,0,33.));
        M.Box(V::ZeroVector,V(28.,65.,33.),C.Shadow);
        for(double Sign:{-1.,1.})
        {
            M.Box(Y*(Sign*31.),V(34.,8.,42.),C.Glow);
            Vane(M,Y*(Sign*29.)+Z*12.,Y*(Sign*39.)+Z*82.,-X,6.,C.Enamel);
        }
        Bow(M,-X*15.,0.,360.,6.,4.,C.Glow,10);
    }
}

// Each slot retains its non-colliding components across successive casts.
// Rebuild only the parts that changed relic, animate transforms thereafter.
struct FPart
{
    TWeakObjectPtr<UProceduralMeshComponent> Mesh;
    int Key=INDEX_NONE;
    void Hide() const
    {
        if(Mesh.IsValid() && Mesh->IsVisible()) Mesh->SetVisibility(false);
    }
    void Prepare(USceneComponent* Root,int Id,bool Main=false)
    {
        if(Mesh.IsValid() && Id==Key) return;
        FVMesh M;
        if(Main) Crest(M,Id);
        else Detail(M,Id);
        if(!Mesh.IsValid()) Mesh=M.Attach(Root,false);
        else M.Apply(Mesh.Get());
        Key=Id;
        Hide();
    }
    void Move(V At,FQuat Turn,V Size) const
    {
        if(auto* Part=Mesh.Get())
        {
            Part->SetWorldTransform(FTransform(Turn,At,Size));
            if(!Part->IsVisible()) Part->SetVisibility(true);
        }
    }
};

struct FTrace
{
    FPart Part;
    V A=V::ZeroVector,B=V::ZeroVector;
};

struct FEvent
{
    FPart Main;
    FTrace Extra,Links[MaxTargets];
    V Anchor=V::ZeroVector;
    double Age=0;
    int Id=INDEX_NONE,Count=0;
    bool LocalAura=false;
    void Stop(bool Destroy=false)
    {
        auto Clear=[Destroy](const FPart& P)
        {
            if(Destroy && P.Mesh.IsValid()) P.Mesh->DestroyComponent();
            else P.Hide();
        };
        Clear(Main);
        Clear(Extra.Part);
        for(auto& H:Links) Clear(H.Part);
        Count=0; Id=INDEX_NONE;
    }
};

struct FView
{
    V Eye,Forward;
    double Motion,Zoom;
    explicit FView(const AVMPilot& P):Eye(P.Origin()),Forward(P.GetControlRotation().Vector()),
        Motion(FMath::Clamp(double(P.Shake),0.,1.)),Zoom(P.Scoped || P.Aim>.5f?.60:1.) {}
    FView(V Origin,V Look,double Shake,double Width):Eye(Origin),Forward(Look),Motion(Shake),Zoom(Width) {}
    double Depth(V P) const {return (P-Eye)|Forward;}
    double Weight(V P) const
    {
        const double D=Depth(P);
        return D<70. || D>6500.?0.:Zoom*FMath::Min(1.44,D*.00128);
    }
};

bool Self(int Id){return Id==Fuse || Id==Frost || Id==Heart || Id==Shell || Id==Leech;}
bool ExtraLink(int Id){return Id==Siphon || Id==Starling || Id==Bounty;}

void Beam(const FTrace& H,int Id,const FView& View,double U)
{
    V A=H.A,B=H.B;
    const V Delta=B-A;
    // Starling leaves its entire cut behind, including the starting point.
    if(Id!=Starling)
    {
        B=A+Delta*FMath::SmoothStep(0.,.12,U);
        A+=Delta*FMath::SmoothStep(.67,1.,U);
    }
    const double Start=View.Depth(A)-104.,End=View.Depth(B)-104.;
    if(Start<=0 && End<=0){H.Part.Hide();return;}
    if(Start<0) A+=(B-A)*(-Start/(End-Start));
    else if(End<0) B+=(A-B)*(-End/(Start-End));
    const double Dist=(B-A).Size();
    if(Dist<9. || Dist>12000.){H.Part.Hide();return;}
    const double Fade=1.-.95*FMath::SmoothStep(.39,1.,U);
    const double Wide=FMath::Min(1.65,.34+View.Depth((A+B)*.5)*.001)*Fade*View.Zoom;
    H.Part.Move(A,(B-A).Rotation().Quaternion(),V(Dist*.01,Wide,Wide));
}

void Accent(const FTrace& H,int Id,const FView& View,double T,int I)
{
    const double Delay=Id==Web?.083:.029;
    const double U=(T-I*Delay)/(1.-I*Delay);
    if(U<=0 || U>=1.){H.Part.Hide();return;}
    if(Id==Web || Id==Bounty || Id==Starling)
    {
        Beam(H,Id,View,U);
        return;
    }
    const double Rise=4.*U*(1.-U);
    if(Id==Frost || Id==Heart || Id==Rewind)
    {
        const double S=View.Weight(H.B);
        if(!S){H.Part.Hide();return;}
        const double Height=FMath::SmoothStep(0.,.19,U)*(1.-.99*FMath::SmoothStep(.63,1.,U));
        if(Id==Frost)
        {
            H.Part.Move(H.B,FQuat(Z,I*1.1)*FQuat(Y,-UE_HALF_PI),V(S*Height,S,S));
            return;
        }
        const auto Face=(H.B-View.Eye).Rotation().Quaternion();
        const double Lift=Id==Heart?68.*U:139.*(1.-FMath::SmoothStep(0.,.49,U));
        const V At=H.B+Z*Lift*S-(H.B-View.Eye).GetSafeNormal()*FMath::Min(52.,S*84.);
        const double Turn=Id==Rewind?-.83*FMath::SmoothStep(0.,.54,U):U*1.12;
        H.Part.Move(At,Face*FQuat(X,Turn),V(S*Height));
        return;
    }

    // Keep the arc in world space. Origin and target are frozen at proc time,
    // including the body that set off a lethal-hit relic.
    const V Span=H.B-H.A;
    const V Side=(Z^Span).GetSafeNormal(UE_SMALL_NUMBER,Y)*(I%2?-1.:1.);
    const double Range=FMath::Min(1.,Span.Size()*.002);
    const double Spread=Id==Fuse?166.:Id==Leech?98.:Id==Split?55.:Id==Shell?17.:69.;
    const double Loft=Id==Fuse?145.:Id==Reactor?-38.:Id==Shell?0.:52.;
    const V Bowed=(Side*Spread+Z*Loft)*Range;
    const double Travel=Id==Reactor || Id==Siphon || Id==Leech?U*U:U;
    const V Here=H.A+Span*Travel+Bowed*(4.*Travel*(1.-Travel));
    double S=View.Weight(Here);
    if(!S){H.Part.Hide();return;}
    S*=.66+.60*Rise;
    const V Dir=Span+Bowed*(4.-8.*Travel);
    H.Part.Move(Here,Dir.Rotation().Quaternion()*FQuat(X,U*(Id==Split?3.:1.2)),V(S));
}

void Pose(const FEvent& E,const FView& View)
{
    const int Id=E.Id;
    const double T=FMath::Lerp(.39,FMath::Clamp(E.Age/Life[Id],0.,1.),View.Motion);
    const double Lift=FMath::SmoothStep(0.,.42,T);
    const double Thin=1.-.96*FMath::SmoothStep(.54,1.,T);
    const V Delta=E.Anchor-View.Eye;
    const double Inset=Self(Id)?0.:FMath::Min(54.,Delta.Size()*.21);
    const V At=E.Anchor-Delta.GetSafeNormal()*Inset;
    const double Base=View.Weight(At);
    if(Base<=0) E.Main.Hide();
    else
    {
        const bool Inward=Id==Reactor || Id==Siphon || Id==Leech;
        const double Radius=Inward?1.20-.62*T:.58+.39*Lift+.18*T;
        const double Size=Base*Radius*(E.LocalAura?.94:1.);
        const double Turn=Id==Web?.21:Id==Frost?.56:Id==Reactor?2.4:
            Id==Bounty?1.18:Id==Split?1.05:Id==Rewind?-1.47:Id==Leech?-.8:0.;
        const double Spread=Id==Heart || Id==Starling?.64+.50*Lift:1.;
        const FQuat Look=Delta.Rotation().Quaternion()*FQuat(X,Turn*T);
        const double Fade=Size*(.54+.46*Thin);
        E.Main.Move(At,Look,V(Fade,Fade*Spread,Fade));
    }
    if(ExtraLink(Id)) Accent(E.Extra,Id,View,T,0);
    for(int I=0;I<E.Count;++I) Accent(E.Links[I],Id,View,T,I);
}
}

struct FVisual
{
    static constexpr int Capacity=8;
    RelicArt::FEvent Casts[Capacity];
    TWeakObjectPtr<USceneComponent> Root;
    int Room=INDEX_NONE;
    int Live=0;
};

void Reset(AVMState& S)
{
    if(!S.AwakeView) return;
    for(auto& E:S.AwakeView->Casts) E.Stop(true);
    S.AwakeView.Reset();
}

namespace RelicArt
{
void ClearStale(AVMState& S)
{
    if(S.AwakeView && (!S.Arena.IsValid() || !S.AwakeView->Root.IsValid() ||
        S.Arena->GetRootComponent()!=S.AwakeView->Root.Get() || S.AwakeView->Room!=S.Run.Serial))
        Reset(S);
}

bool Start(AVMState& S,int Id,V From,V At,const TArray<V>& Targets,const FView& View,bool Owner)
{
    ClearStale(S);
    if(Id<0 || Id>=Themes || !S.Arena.IsValid() || !S.Arena->GetRootComponent() ||
        From.ContainsNaN() || At.ContainsNaN() || Targets.Num()>MaxTargets) return false;
    if(!S.AwakeView)
    {
        S.AwakeView=MakeShared<FVisual>();
        S.AwakeView->Root=S.Arena->GetRootComponent();
        S.AwakeView->Room=S.Run.Serial;
    }
    auto& Pool=*S.AwakeView;
    auto* Root=Pool.Root.Get();
    // The oldest ordinary cue yields first. A lethal-hit recovery is always
    // admitted, and other effects cannot replace it during a crowded proc.
    FEvent* Slot=nullptr;
    for(auto& E:Pool.Casts)
    {
        if(E.Id==INDEX_NONE){Slot=&E;break;}
        if(E.Id!=Heart && (!Slot || E.Age>Slot->Age)) Slot=&E;
    }
    if(!Slot && Id!=Heart) return false;
    if(!Slot) Slot=&Pool.Casts[0];
    if(Slot->Id==INDEX_NONE) ++Pool.Live;
    else Slot->Stop();
    auto& E=*Slot;
    E.Id=Id;
    E.Age=0;
    E.LocalAura=Owner && Self(Id);
    E.Anchor=At;
    if(E.LocalAura)
    {
        // Downrange imprint of the aura. Freeze the pose on activation,
        // so looking away leaves it in the world instead of dragging it.
        const V Right=(Z^View.Forward).GetSafeNormal(UE_SMALL_NUMBER,Y);
        E.Anchor=View.Eye+View.Forward*232.-(View.Forward^Right)*(68.*View.Zoom);
    }
    E.Main.Prepare(Root,Id,true);
    if(ExtraLink(Id))
    {
        E.Extra.Part.Prepare(Root,Id);
        E.Extra.A=Id==Siphon?At:From;
        E.Extra.B=Id==Siphon?From:At;
    }
    V Last=At;
    for(V To:Targets)
    {
        if(To.ContainsNaN()) continue;
        if((Id==Web || Id==Bounty) && To.Equals(Last,5.)) continue;
        auto& H=E.Links[E.Count++];
        H.Part.Prepare(Root,Id);
        H.A=At;
        H.B=To;
        switch(Id)
        {
        case Siphon: case Reactor: case Leech:
            Swap(H.A,H.B); break;
        case Frost:
            H.B.Z=FMath::Max(S.Level.Floor(To)+5.,To.Z-122.); break;
        case Web: case Bounty:
            H.A=Last; Last=To; break;
        case Starling:
        {
            const V Edge=(Z^(At-From)).GetSafeNormal(UE_SMALL_NUMBER,Y)*83.+Z*55.;
            H.A=To-Edge; H.B=To+Edge;
            break;
        }
        default: break;
        }
    }
    Pose(E,View);
    return true;
}

void Advance(FVisual& Pool,const FView& View,double Dt)
{
    for(auto& E:Pool.Casts)
    {
        if(E.Id==INDEX_NONE) continue;
        E.Age+=Dt;
        if(E.Age>=Life[E.Id]){E.Stop(); --Pool.Live;}
        else Pose(E,View);
    }
}
}

void Play(AVMState& S,AVMPilot* Pilot,int32 Id,FVector From,FVector At,const TArray<FVector>& Targets)
{
    if(!FApp::CanEverRender() || S.GetNetMode()==NM_DedicatedServer) return;
    auto* Viewer=Cast<AVMPilot>(UGameplayStatics::GetPlayerPawn(&S,0));
    if(Viewer) RelicArt::Start(S,Id,From,At,Targets,RelicArt::FView(*Viewer),Pilot==Viewer);
}

void Draw(AVMState& S,float Dt)
{
    if(!S.AwakeView) return;
    RelicArt::ClearStale(S);
    if(!S.AwakeView || !S.AwakeView->Live || Dt<=0) return;
    auto* Viewer=Cast<AVMPilot>(UGameplayStatics::GetPlayerPawn(&S,0));
    if(!Viewer || (S.GetNetMode()==NM_Standalone && Viewer->Screen!=VM::None)) return;
    RelicArt::Advance(*S.AwakeView,RelicArt::FView(*Viewer),Dt);
}

#if !UE_BUILD_SHIPPING
bool TestArt(AVMState& S)
{
    using namespace RelicArt;
    if(!S.Test || S.GetNetMode()!=NM_Standalone || !S.Arena.IsValid()) return false;
    TGuardValue<TSharedPtr<FVisual>> Prior(S.AwakeView,TSharedPtr<FVisual>());
    int Checks=0,Errors=0,Peak=0;
    auto Check=[&](bool Pass,const TCHAR* What,int Id=INDEX_NONE)
    {
        ++Checks;
        if(Pass) return;
        ++Errors;
        UE_LOG(LogTemp,Error,TEXT("VM AWAKE ART FAIL id=%d %s"),Id,What);
    };
    auto Triangles=[](const FPart& P)
    {
        auto* M=P.Mesh.Get();
        if(!M || !M->IsRegistered() || !M->IsVisible() || M->GetNumSections()!=1 ||
            M->GetCollisionEnabled()!=ECollisionEnabled::NoCollision ||
            M->GetComponentTransform().ContainsNaN()) return 0;
        const auto* Section=M->GetProcMeshSection(0);
        if(!Section) return 0;
        for(const auto& Vert:Section->ProcVertexBuffer)
            if(Vert.Position.ContainsNaN() || Vert.Normal.ContainsNaN()) return 0;
        return Section->ProcIndexBuffer.Num()/3;
    };
    const V Eye=S.Level.Start+Z*155.,At=Eye+X*820.-Z*49.,From=Eye-Z*40.;
    const FView View(Eye,X,1.,1.),Still(Eye,X,0.,1.),ADS(Eye,X,1.,.6),Behind(Eye+X*2900.,X,1.,1.);
    TArray<V> Targets;
    for(int I=0;I<MaxTargets;++I) Targets.Add(At+X*46.*I+Y*(I%2?-141.:141.));
    TArray<TArray<V>> Forms;
    Check(!Start(S,-1,From,At,Targets,View,true) && !Start(S,Themes,From,At,Targets,View,true) &&
        !S.AwakeView,TEXT("invalid id"));
    TWeakObjectPtr<UProceduralMeshComponent> First;
    for(int Id=0;Id<Themes;++Id)
    {
        if(!Start(S,Id,From,Self(Id)?From:At,Targets,View,true)){Check(false,TEXT("start"),Id);break;}
        auto& Pool=*S.AwakeView;
        auto& Event=Pool.Casts[0];
        Advance(Pool,View,Life[Id]*.55);
        auto* M=Event.Main.Mesh.Get();
        const int Main=Triangles(Event.Main);
        if(!M || !Main){Check(false,TEXT("main geometry"),Id);break;}
        Check(Id==0 || M==First.Get(),TEXT("reuse"),Id);
        First=M;
        TArray<V> Points;
        for(const auto& Vert:M->GetProcMeshSection(0)->ProcVertexBuffer) Points.Add(Vert.Position);
        Check(!Forms.Contains(Points),TEXT("different silhouettes"),Id);
        Forms.Add(MoveTemp(Points));
        const auto Live=M->GetComponentTransform();
        int Total=Main+Triangles(Event.Extra.Part);
        int Connected=0;
        for(int I=0;I<Event.Count;++I)
        {
            const int N=Triangles(Event.Links[I].Part);
            Total+=N;
            Connected+=N>0;
        }
        Peak=FMath::Max(Peak,Total);
        Check(Connected==MaxTargets,TEXT("all contacts visible"),Id);
        Pose(Event,ADS);
        Check(M->GetComponentScale().Y<Live.GetScale3D().Y,TEXT("ADS size"),Id);
        Pose(Event,Still);
        const auto Fixed=M->GetComponentTransform();
        const auto FixedHit=Event.Links[0].Part.Mesh->GetComponentTransform();
        Advance(Pool,Still,.04);
        Check(Fixed.Equals(M->GetComponentTransform()) &&
            FixedHit.Equals(Event.Links[0].Part.Mesh->GetComponentTransform()),TEXT("motion setting"),Id);
        Pose(Event,View);
        Check(!Fixed.Equals(M->GetComponentTransform()),TEXT("animated cue"),Id);
        Pose(Event,Behind);
        bool Hidden=!M->IsVisible() && !Triangles(Event.Extra.Part);
        for(const auto& Hit:Event.Links) Hidden&=!Triangles(Hit.Part);
        Check(Hidden,TEXT("near clipping"),Id);
        Advance(Pool,View,1.);
        Check(!Pool.Live && Event.Id==INDEX_NONE && !M->IsVisible(),TEXT("expiry"),Id);
        Check(Start(S,Id,From,At,Targets,View,false) && Event.Anchor.Equals(At) &&
            Triangles(Event.Main)>0,TEXT("remote anchor"),Id);
        Advance(Pool,View,1.);
    }
    Check(Forms.Num()==Themes && Peak>0 && Peak<2800,TEXT("geometry budget"));
    if(S.AwakeView)
    {
        Start(S,RelicArt::Heart,From,At,Targets,View,false);
        for(int I=0;I<2*FVisual::Capacity;++I) Start(S,Web,From,At,Targets,View,true);
        Check(S.AwakeView->Live==FVisual::Capacity && S.AwakeView->Casts[0].Id==RelicArt::Heart,
            TEXT("squad limit and recovery priority"));
        S.AwakeView->Room=S.Run.Serial?0:1;
        Draw(S,.01f);
    }
    Check(!S.AwakeView && (!First.IsValid() || !First->IsRegistered()),TEXT("teardown"));
    UE_LOG(LogTemp,Display,TEXT("VM AWAKE ART relics=%d checks=%d peak_triangles=%d errors=%d"),
        Forms.Num(),Checks,Peak,Errors);
    Reset(S);
    return Errors==0;
}
#endif
}
