#include "VMRuptureArt.h"
#include "VMRupture.h"
#include "VMGame.h"
#include "VMFamily.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace VMRupture
{
namespace Art
{
using V=FVector;
using C=FColor;
const V Up=V::UpVector;
constexpr int Sides=24;
constexpr float Tail=.52f;
const C Ink(4,2,9,0),Red(255,10,5,86),Amber(255,91,6,122),Ivory(255,231,144,95);
V Radial(double T){return V(FMath::Cos(T),FMath::Sin(T),0);}
V Ground(const FVMLevel& Level,V At,double Rise)
{
    At.Z=Level.Floor(At)+Rise;
    return At;
}

// Outer edge is the damage radius. Project against the actual floor, not
// the local tangent plane. When cover cuts a circle leave an open arc at
// the wall instead of printing a warning on the far side of it.
struct FPlate
{
    FZone Zone;
    struct FTick {V Edge,Inset,Tip; bool Visible;};
    FTick Marks[Sides];
    void Bake(const AVMState& S,const FZone& In,int Index)
    {
        Zone=In;
        for(int I=0;I<Sides;++I)
        {
            FTick& Mark=Marks[I];
            const V D=Radial(I*UE_DOUBLE_TWO_PI/Sides);
            const double H=5.+Index*.18;
            Mark.Edge=Ground(S.Level,In.At+D*In.Radius,H);
            Mark.Inset=Ground(S.Level,In.At+D*(In.Radius-17.),H);
            Mark.Tip=Ground(S.Level,In.At+D*(In.Radius-36.),H);
            Mark.Visible=Exposed(S,In,Mark.Edge-Up*H);
        }
    }
};

// One dynamic section shared by all the boss's strikes. Preserve its index
// buffer across frames. Degenerate padding stays inside the current bounds.
struct FBatch
{
    TWeakObjectPtr<UProceduralMeshComponent> Mesh;
    TArray<V> Vertices,Normals;
    TArray<C> Colors;
    int Capacity=0;
    void Begin(){Vertices.Reset(); Normals.Reset(); Colors.Reset();}
    void Face(V A,V B,V D,V E,C Tint)
    {
        const V N=((B-A)^(E-A)).GetSafeNormal(UE_SMALL_NUMBER,Up);
        Vertices.Append({A,B,D,E});
        Normals.Append({N,N,N,N});
        Colors.Append({Tint,Tint,Tint,Tint});
    }
    void Flush(AVMState& S)
    {
        if(Vertices.IsEmpty())
        {
            if(Mesh.IsValid()) Mesh->SetVisibility(false);
            return;
        }
        if(!Mesh.IsValid() || Mesh->GetOwner()!=S.Arena.Get())
        {
            auto* M=NewObject<UProceduralMeshComponent>(S.Arena.Get());
            M->SetupAttachment(S.Arena->GetRootComponent());
            M->SetCanEverAffectNavigation(false);
            M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            M->SetGenerateOverlapEvents(false);
            M->SetCastShadow(false);
            M->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Surface/M_Composite.M_Composite")));
            M->RegisterComponent();
            Mesh=M;
            Capacity=0;
        }
        Mesh->SetVisibility(true);
        const bool Grow=Vertices.Num()>Capacity;
        if(Grow) Capacity=FMath::RoundUpToPowerOfTwo(uint32(Vertices.Num()));
        const V Pad=Vertices[0];
        while(Vertices.Num()<Capacity)
        {
            Vertices.Add(Pad);
            Normals.Add(Up);
            Colors.Add(Ink);
        }
        if(Grow)
        {
            TArray<int32> Indices;
            Indices.Reserve(Capacity*3/2);
            for(int I=0;I<Capacity;I+=4) Indices.Append({I,I+2,I+1,I,I+3,I+2});
            Mesh->CreateMeshSection(0,Vertices,Indices,Normals,{},Colors,{},false);
        }
        else Mesh->UpdateMeshSection(0,Vertices,Normals,{},Colors,{});
    }
};

struct FSwatch {C Core,Edge,Shadow;};
// M_Composite uses the vertex alpha for emission. Keep the lower facets
// dark, even on bright snow. Only the narrow leading edges are luminous.
const FSwatch Colors[]={
    {{133,255,32,97}, {255,29,46,66}, {8,48,10,0}},    // Briars
    {{253,132,255,78},{115,53,255,51},{18,5,40,0}},    // Eclipse
    {{255,146,18,99}, {249,11,2,65},  {64,4,4,3}},      // Wildfire
    {{120,252,255,96},{17,92,255,57}, {2,20,96,4}},     // Glacial ice
    {{255,168,22,85}, {157,57,4,22},  {14,21,37,3}},    // Refinery
    {{230,140,255,96},{123,28,255,61},{17,3,54,1}},     // Ruin glyphs
    {{255,49,216,94}, {58,71,253,50}, {11,3,28,2}},     // Split rift
    {{255,218,36,97}, {255,54,1,53},  {35,6,9,2}},      // Sulfur vents
    {{211,243,22,84}, {14,109,89,33}, {4,9,19,1}},      // Tar
    {{127,233,255,99},{5,83,255,64},  {5,20,85,4}}      // Lightning
};
static_assert(UE_ARRAY_COUNT(Colors)==VMTravel::Count);

// The same rim language on every planet. The amber fuse vanishes one
// segment at a time over the final second, independently for each strike.
void Ring(FBatch& B,const FPlate& Plate,double Left,double Motion)
{
    const bool Fired=Left<=0.;
    const double Pressure=FMath::Clamp(1.-Left,0.,1.);
    const double Lift=Fired?0.:Motion*Pressure*8.;
    for(int I=0;I<Sides;++I)
    {
        const auto& A=Plate.Marks[I];
        const auto& D=Plate.Marks[(I+1)%Sides];
        if(!A.Visible || !D.Visible) continue;
        const V Lip=Up*(2.+Lift);
        B.Face(A.Edge,D.Edge,D.Inset,A.Inset,Ink);
        const V E=FMath::Lerp(A.Edge,A.Inset,.73)+Lip;
        const V G=FMath::Lerp(D.Edge,D.Inset,.73)+Lip;
        B.Face(A.Edge+Up,D.Edge+Up,G,E,!Fired && Left<.23?Amber:Red);
        if(Fired) continue;
        if(I+.5>=Pressure*Sides)
            B.Face(E,G,D.Inset+Up,A.Inset+Up,Left<1.?Ivory:Amber);
        if(I%4==0)
        {
            const auto& Other=Plate.Marks[(I+Sides-1)%Sides];
            if(Other.Visible)
            {
                const V P=A.Tip+Up*3.;
                B.Face(FMath::Lerp(Other.Inset,A.Inset,.48)+Lip,FMath::Lerp(A.Inset,D.Inset,.52)+Lip,
                    P,P,Left<.65?Ivory:Red);
            }
        }
    }
}

struct FBrush
{
    FBatch& B;
    const FSwatch& Paint;
    V View,Side;
    FBrush(FBatch& Batch,const FSwatch& Scheme,V Eye,V At)
        : B(Batch),Paint(Scheme),View((Eye-At).GetSafeNormal2D(UE_SMALL_NUMBER,V::ForwardVector)),Side(Up^View) {}

    void Ribbon(V A,V D,double W,double End,C Color)
    {
        const V Axis=((D-A)^View).GetSafeNormal(UE_SMALL_NUMBER,Side);
        B.Face(A-Axis*W,A+Axis*W,D+Axis*End,D-Axis*End,Color);
    }
    void Crystal(V Foot,V Tip,double W,C Light,C Shade,double Waist=.42)
    {
        const V O=FMath::Lerp(Foot,Tip,Waist);
        const V Axis=((Tip-Foot)^View).GetSafeNormal(UE_SMALL_NUMBER,Side);
        const V Spine=O+View*W*.58;
        B.Face(Foot,O+Axis*W,Tip,Spine,Shade);
        B.Face(Foot,Spine,Tip,O-Axis*W,Light);
    }

    // A downward tip visible when looking parallel to the floor. Lower
    // and warm it as the strike approaches without pulsing the exposure.
    void Charge(V Root,double Left,double Motion)
    {
        const double Heat=FMath::Clamp(1.-Left,0.,1.);
        const V Pin=Root+Up*(16.+15.*Motion*(1.-Heat));
        Crystal(Pin-Up*7.,Pin+Up*29.,15.,Amber,Red,.72);
        Crystal(Pin+View*8.,Pin+Up*21.+View*8.,8.,Ivory,Heat>.5?Amber:Paint.Core,.72);
        for(double Sign:{-1.,1.})
        {
            const V Edge=Pin+Side*(Sign*21.)+Up*14.;
            Ribbon(Edge,Edge+Side*(Sign*14.)+Up*7.,3.,0.,Red);
        }
    }

    // Hero shapes use a small number of broad, folded facets. Shards form
    // around the edges and disappear well before the next mechanic starts.
    void Burst(int Place,bool IsSecond,V Root,double Age,double Motion,double Distance)
    {
        const double T=FMath::Clamp(Age/Tail,0.,1.);
        const double Rise=FMath::Lerp(.66,1.-FMath::Square(1.-FMath::Min(1.,T*4.8)),Motion);
        const double End=1.-FMath::SmoothStep(.44,1.,T);
        const double Proximity=FMath::SmoothStep(120.,430.,Distance);
        const double Scale=(.30+.70*Proximity)*FMath::Lerp(.65,1.,Motion);
        const double Turn=IsSecond?-1.:1.;
        const double U=FMath::Lerp(.32,T,Motion);
        const double Height=Rise*End*Scale;
        const double W=Scale*End;
        const C Bright=Paint.Core,Mid=Paint.Edge,Dark=Paint.Shadow;
        const V Axis=Side*Turn;
        const int Count=IsSecond?5:4;
        V O=Root+Up*4.;
        auto Local=[&](double X,double Z){return O+Axis*(X*W)+Up*(Z*Height);};
        switch(Place)
        {
        case 0: // Brambles curl in around the flower. Each thorn has a swept leaf.
            if(IsSecond)
            {
                // Petals snap open around the pod, tossing out spores.
                Crystal(O,Local(0.,111.),18.*W,Bright,Dark);
                for(int I=0;I<5;++I)
                {
                    const V D=Radial(I*UE_DOUBLE_TWO_PI/5.);
                    const V Tip=Local(0.,124.-U*76.)+D*W*(31.+54.*U);
                    Crystal(Local(0.,49.),Tip,23.*W,Mid,Dark,.67);
                    Crystal(Tip,Tip+Up*14.*W,7.*W,Bright,Ivory);
                    const V Spore=Tip+Up*Height*(58.+35.*(I%3));
                    Crystal(Spore,Spore+Up*19.*W,10.*W,Bright,Dark);
                }
                break;
            }
            for(int I=0;I<Count;++I)
            {
                const V D=Radial(I*UE_DOUBLE_TWO_PI/Count+.2*Turn);
                const V Foot=O+D*(32.*W),Knee=O+D*(73.*W)+Up*(67.*Height);
                const V Tip=O+(D*(61.-41.*U)+(Up^D)*Turn*26.)*W+Up*((I%2?139.:176.)*Height);
                Ribbon(Foot,Knee,15*W,11*W,Dark);
                Ribbon(Knee,Tip,12*W,0.,Bright);
                Crystal(Knee,Knee+D*36.*W+Up*39.*Height,10*W,Bright,Dark);
                Crystal(Tip-Up*24.*Height,Tip+Up*14.*Height,10*W,Mid,Dark);
            }
            Crystal(O,Local(10,114),17*W,Bright,Dark);
            break;
        case 1: // Black moon with a narrow crescent and levitating basalt.
            {
                const V Center=Local(0,117);
                for(int I=0;I<12;++I)
                {
                    auto Disc=[&](int J){
                        const V D=Radial((J+U*Turn)*UE_DOUBLE_TWO_PI/12.);
                        return Center+(Axis*D.X+Up*D.Y)*(45.*W);
                    };
                    const V A=Disc(I),D=Disc(I+1);
                    if(IsSecond) B.Face(Center,D,A,A,Dark);
                    else B.Face(Center,A,D,D,Dark);
                    Ribbon(A+View,D+View,(I<4?8.:3.)*W,(I<3?8.:3.)*W,I<4?Bright:Mid);
                }
                for(int I=0;I<Count;++I)
                {
                    const double Angle=I*UE_DOUBLE_TWO_PI/Count+U*2.;
                    const V Base=IsSecond?Center+(Side*FMath::Cos(Angle)+Up*FMath::Sin(Angle))*81.*W:
                        Local(I%2?69:-69,32.+U*54.+25.*I);
                    Crystal(Base,Base+Up*22.*W+Axis*8.*W,12*W,Mid,Dark);
                }
            }
            break;
        case 2: // A pair of wind-sheared fire fronts, white at the leading edges.
            if(IsSecond)
            {
                for(double Sign:{-1.,1.})
                {
                    const V Start=Local(Sign*38.,0.),Joint=Local(-Sign*53.,160.);
                    Crystal(Start,Joint,12.*W,Mid,Dark);
                    Crystal(Joint,Local(Sign*17.,206.),17.*W,Bright,Mid);
                    Crystal(Joint,Local(-Sign*76.,105.),11.*W,Bright,Mid);
                }
                break;
            }
            for(double Sign:{-1.,1.})
            {
                V Last=Local(Sign*37.,0.);
                for(int I=1;I<=6;++I)
                {
                    const V Tip=Local(Sign*FMath::Cos(.84*I+U*3.)*(49.-4.*I),I*(Sign>0?34.:26.));
                    Ribbon(Last,Tip,(29.-4.*I)*W,(25.-4.*I)*W,Mid);
                    Ribbon(Last+View*2.,Tip+View*2.,(14.-2.*I)*W,(12.-2.*I)*W,Bright);
                    Last=Tip;
                }
                Crystal(Last+Up*10.*W,Last+(Up*58.+Axis*26.)*W,5.*W,Bright,Dark);
            }
            break;
        case 3: // A glacial spear and branching ice needles.
            for(int I=-2;I<=2;++I)
            {
                if(IsSecond && I==0) continue;
                const V Tip=IsSecond?Local(I*38.,255.-68.*FMath::Abs(I)):Local(I*43.,210.-55.*FMath::Abs(I));
                const V Base=Local(I*15.,-12.);
                Crystal(Base,Tip,20.*W,Mid,Dark,.81);
                Crystal(FMath::Lerp(Base,Tip,.53)+View*14.,Tip+View*14.,12.*W,Bright,Mid,.58);
                Ribbon(Tip+View*16.,FMath::Lerp(Base,Tip,.2)+View*16.,3.*W,0.,Ivory);
            }
            break;
        case 4: // Detached refinery flywheel with lit steel teeth.
            {
                if(IsSecond)
                {
                    // Paired diverging rails with broken cross ties.
                    for(double Sign:{-1.,1.})
                    {
                        const V Toe=Local(Sign*24.,0.),Tip=Local(Sign*55.,168.);
                        Ribbon(Toe,Tip,11.*W,11.*W,Dark);
                        Ribbon(Toe+View,Tip+View,5.*W,5.*W,Bright);
                    }
                    for(int I=0;I<4;++I)
                    {
                        const V A=Local(-42.-I*11.,22.+I*40.)+View*2.;
                        const V D=Local(42.+I*11.,22.+I*40.)+View*2.;
                        Ribbon(A,D,11.*W,11.*W,Mid);
                        Ribbon(A+View,D+View,5.*W,5.*W,Dark);
                    }
                    break;
                }
                const V Center=Local(0,94);
                for(int I=0;I<10;++I)
                {
                    auto Cog=[&](double J,double Radius){
                        const V D=Radial((J+U*2.)*UE_DOUBLE_TWO_PI/10.);
                        return Center+(Axis*D.X+Up*D.Y)*(Radius*W);
                    };
                    Ribbon(Cog(I,56),Cog(I+1,56),11.*W,11.*W,Dark);
                    Ribbon(Cog(I,47)+View,Cog(I+1,47)+View,3.*W,3.*W,Bright);
                    Crystal(Cog(I,59),Cog(I+.7,91),11.*W,Bright,Mid,.35);
                }
                Crystal(Center-Up*27.*W,Center+Up*27.*W,24.*W,Mid,Dark);
            }
            break;
        case 5: // Ascending pointed arch with an unblinking violet eye.
            for(double Sign:{-1.,1.})
            {
                const V Base=Local(Sign*45.,0.),Bend=Local(Sign*66.,96.),Top=Local(0.,194.);
                Ribbon(Base,Bend,3*W,12*W,Mid);
                Ribbon(Bend,Top,12*W,2*W,Bright);
                Crystal(Bend+Axis*Sign*16.*W,Bend+Axis*Sign*33.*W+Up*54.*Height,8.*W,Mid,Dark);
            }
            if(IsSecond)
            {
                for(int I=-1;I<=1;++I)
                    Crystal(Local(24.*I,41.),Local(24.*I,161.-32.*FMath::Abs(I)),11.*W,Bright,Mid,.83);
                break;
            }
            Crystal(Local(-44.,99.),Local(44.,99.),26.*W,Bright,Mid,.5);
            Crystal(Local(0.,74.)+View*18.,Local(0.,124.)+View*18.,9.*W,Ink,Dark,.5);
            break;
        case 6: // Twin rifts fold in opposite directions, each with its own core.
            for(double Sign:{-1.,1.})
            {
                const V A=IsSecond?Local(0.,100.+Sign*84.):Local(Sign*22.,100.+Sign*94.);
                const V D=Local(Sign*79.,100.-Sign*36.);
                const V E=IsSecond?Local(0.,100.-Sign*84.):Local(-Sign*35.,100.-Sign*21.);
                Ribbon(A,D,3*W,8*W,Mid);
                Ribbon(D,E,8*W,3*W,Bright);
                if(!IsSecond) Ribbon(A,FMath::Lerp(A,E,.6),6*W,0.,Bright);
                else Crystal(Local(0.,100.),Local(Sign*28.,100.),25.*W,Dark,Mid);
                Crystal(FMath::Lerp(D,A,.45),A+Axis*Sign*20.*W,10.*W,Mid,Dark);
            }
            break;
        case 7: // Twin vents eject molten drops that crust over at the apex.
            if(IsSecond)
            {
                for(int I=-2;I<=2;++I)
                {
                    const V Base=Local(I*34.,0.),Peak=Local(I*34.,142.+I*31.);
                    Ribbon(Base,Peak,15.*W,15.*W,Dark);
                    Ribbon(Peak-Up*47.*W,Peak,7.*W,7.*W,Mid);
                    Ribbon(Peak+View,Peak+Up*9.*W+View,16.*W,16.*W,Bright);
                    Crystal(Peak+Up*23.*W,Peak+Up*42.*W,10.*W,Mid,Dark);
                }
                break;
            }
            for(int I=0;I<Count+2;++I)
            {
                const V D=Radial(I*UE_DOUBLE_TWO_PI/(Count+2));
                const V Foot=O+D*22.*W;
                const V Drop=Foot+Up*(Height*(155.+33.*(I%3)))+D*W*(32.+64.*U);
                const V TailEnd=FMath::Lerp(Foot,Drop,.73+.18*U);
                Ribbon(Foot,TailEnd,11.*W,2.*W,I%2?Mid:Bright);
                Crystal(Drop-Up*23.*W,Drop+Up*7.*W,11.*W,I%2?Bright:Mid,Dark,.72);
            }
            break;
        case 8: // Breaking waves of glossy pitch with crests of yellow foam.
            for(double Sign:{-1.,1.})
            {
                V Last=Local(Sign*16.,0.);
                for(int I=1;I<=7;++I)
                {
                    const double A=I*(IsSecond?.29:.51);
                    const V Tip=IsSecond?Local(Sign*(12.+46.*(1.-FMath::Cos(A))),113.*FMath::Sin(A)):
                        Local(Sign*(31.+45.*FMath::Sin(A)),(1.-FMath::Cos(A))*(Sign>0?82.:50.));
                    Ribbon(Last,Tip,(32.-4.*I)*W,(30.-4.*I)*W,Dark);
                    Ribbon(Last+View,Tip+View,(17.-2.*I)*W,(15.-2.*I)*W,I<5?Mid:Bright);
                    Last=Tip;
                }
                Crystal(Last+Up*9.*W,Last+Up*39.*W,8.*W,Bright,Mid,.35);
            }
            break;
        case 9: // Two-tone forked lightning. No frame-random flicker.
            if(IsSecond)
            {
                for(int I=0;I<4;++I)
                {
                    // Curved wind blades in a rising funnel.
                    const double Span=28.+I*16.;
                    auto Arc=[&](int J){
                        const double A=I*1.24+U*3.+J*.58;
                        return Local(Span*FMath::Cos(A),31.+I*43.+J*5.+11.*FMath::Sin(A));
                    };
                    for(int J=0;J<7;++J)
                        Ribbon(Arc(J),Arc(J+1),(9.-J)*W,(8.-J)*W,I%2?Bright:Mid);
                }
                break;
            }
            for(int I=0;I<3;++I)
            {
                const double Slant=(I-1)*84.;
                V Last=Local(Slant*.4,0.);
                for(int J=1;J<=5;++J)
                {
                    const V Tip=Local(Slant*J*.21+(J%2?17.:-14.),J*(I==1?55.:33.));
                    Ribbon(Last,Tip,10*W,6*W,Mid);
                    Ribbon(Last+View,Tip+View,5*W,2*W,Bright);
                    Last=Tip;
                }
            }
            break;
        }
    }
};
}

struct FVisual
{
    Art::FBatch Batch;
    TArray<Art::FPlate> Plates;
    int32 Serial=-1,Phase=0;
    float Last=0;

    void Prepare(const AVMState& S,const FZones& Zones)
    {
        Plates.SetNum(Zones.Num());
        for(int I=0;I<Zones.Num();++I) Plates[I].Bake(S,Zones[I],I);
    }
    void Render(int Destination,bool IsSecond,float Time,float Motion,FVector Eye)
    {
        using namespace Art;
        Batch.Begin();
        for(const auto& Plate:Plates)
        {
            const auto& Z=Plate.Zone;
            const double Left=Time+Z.Delay;
            if(Left<=-Tail) continue;
            FBrush Brush(Batch,Colors[Destination],Eye,Z.At);
            if(Left>-.15) Ring(Batch,Plate,Left,Motion);
            if(Left>0) Brush.Charge(Z.At,Left,Motion);
            else Brush.Burst(Destination,IsSecond,Z.At,-Left,Motion,V::Dist2D(Eye,Z.At));
        }
    }
};

void Hide(AVMState& S)
{
    if(!S.RuptureView) return;
    auto& Visual=*S.RuptureView;
    if(Visual.Batch.Mesh.IsValid() && Visual.Batch.Mesh->IsVisible()) Visual.Batch.Mesh->SetVisibility(false);
    Visual.Phase=0;
}

bool WarningVisible(const AVMState& S)
{
    const auto* M=S.RuptureView?S.RuptureView->Batch.Mesh.Get():nullptr;
    return M && M->IsRegistered() && M->IsVisible() && M->GetNumSections()>0 &&
        M->GetOwner()==S.Arena.Get() && M->GetOwner() && !M->GetOwner()->IsHidden();
}

void Draw(AVMState& S,const FVMFoe& F,float Motion)
{
    const int Destination=S.Run.Destination();
    const auto* Clan=VMFamily::Find(F.Family);
    if(!S.Arena.IsValid() || S.GetNetMode()==NM_DedicatedServer || !F.Boss || F.HP<=0 ||
        !Clan || Destination<0 || Destination>=VMTravel::Count || !F.RupturePhase)
    {
        Hide(S);
        return;
    }
    if(!S.RuptureView) S.RuptureView=MakeShared<FVisual>();
    auto& Visual=*S.RuptureView;
    // The host locks the field for a whole phase. Bake cover queries once
    // for that cast on each machine. Paused frames require no buffer upload.
    if(Visual.Serial!=S.Run.Serial || Visual.Phase!=F.RupturePhase)
    {
        Visual.Serial=S.Run.Serial;
        Visual.Phase=F.RupturePhase;
        Visual.Prepare(S,Field(S,F));
    }
    else if(Visual.Last>=F.RuptureTime && Visual.Last-F.RuptureTime<1.f/45.f &&
        !Visual.Plates.ContainsByPredicate([&](const Art::FPlate& P)
        {
            return Visual.Last+P.Zone.Delay>0 && F.RuptureTime+P.Zone.Delay<=0;
        })) return;
    Visual.Last=F.RuptureTime;
    const auto* Pilot=Cast<AVMPilot>(UGameplayStatics::GetPlayerPawn(&S,0));
    const FVector Eye=Pilot?Pilot->Origin():FVector::ZeroVector;
    Visual.Render(Destination,Second(S,F),F.RuptureTime,FMath::Clamp(Motion,0.f,1.f),Eye);
    Visual.Batch.Flush(S);
}

#if !UE_BUILD_SHIPPING
bool TestArt(AVMState& S)
{
    using namespace Art;
    if(!S.Test || !S.Arena.IsValid()) return false;
    TGuardValue<TSharedPtr<FVisual>> Prior(S.RuptureView,MakeShared<FVisual>());
    auto& Visual=*S.RuptureView;
    auto& Batch=Visual.Batch;
    int Cases=0,Errors=0,Peak=0;
    auto Check=[&](bool Condition,const TCHAR* Detail)
    {
        if(!Condition)
        {
            ++Errors;
            UE_LOG(LogTemp,Error,TEXT("VM RUPTURE ART FAIL case=%d %s"),Cases,Detail);
        }
    };
    const V Eye(1100,0,164);
    {
        TGuardValue<FVMLevel> SaveLevel(S.Level,FVMLevel());
        const V Center=V::ZeroVector;
        const FZone Z{Center,220.f,0.f};
        S.Level.Solids.Emplace(V(74,-90,0),V(122,90,290));
        FPlate Test;
        Test.Bake(S,Z,0);
        Check(!Test.Marks[0].Visible && Test.Marks[Sides/2].Visible,TEXT("cover clips warning"));
        S.Level.Solids.Reset();
        FZones FieldTest;
        FieldTest.Add(Z);
        Visual.Prepare(S,FieldTest);
        Visual.Render(0,false,1.f,1.f,Eye);
        Check(!Batch.Vertices.IsEmpty(),TEXT("warning geometry"));
        Batch.Flush(S);
        Check(WarningVisible(S) && Batch.Mesh->GetCollisionEnabled()==ECollisionEnabled::NoCollision,TEXT("visible non-colliding mesh"));
        const auto* First=Batch.Mesh.Get();
        TArray<TArray<V>> Forms;
        for(int Place=0;Place<VMTravel::Count;++Place)
            for(bool Other:{false,true})
                for(float Motion:{0.f,1.f})
                {
                    Visual.Render(Place,Other,-.19f,Motion,Eye);
                    ++Cases;
                    const auto& Points=Batch.Vertices;
                    Check(!Points.IsEmpty() && !Points.ContainsByPredicate([](const V& P)
                    {
                        return P.ContainsNaN() || P.SizeSquared()>360.*360.;
                    }),TEXT("bounded eruption mesh"));
                    if(Motion==0.f)
                    {
                        Check(!Forms.Contains(Points),TEXT("distinct reduced-motion forms"));
                        Forms.Add(Points);
                        Visual.Render(Place,Other,-.21f,Motion,Eye);
                        Check(Forms.Last()==Batch.Vertices,TEXT("motion preference"));
                    }
                    Visual.Render(Place,Other,-.12f,Motion,Eye);
                    Peak=FMath::Max(Peak,Batch.Vertices.Num()/4);
                    Visual.Render(Place,Other,-.19f,Motion,V(38,0,96));
                    Check(!Batch.Vertices.ContainsByPredicate([](const V& P){return P.Z>=96.;}),TEXT("clear crouched view"));
                }
        Check(Peak<=128,TEXT("per-zone mesh budget"));
        for(int I=1;I<24;++I) FieldTest.Add({V(I*45.,0,0),180.f,I%2?.45f:0.f});
        Visual.Prepare(S,FieldTest);
        Visual.Render(7,true,-.13f,1.f,Eye);
        Batch.Flush(S);
        Check(WarningVisible(S) && Batch.Mesh.Get()==First && Batch.Mesh->GetNumSections()==1 &&
            Batch.Capacity<=16384,TEXT("single section for full cast"));
        Visual.Render(7,true,-1.f,1.f,Eye);
        Batch.Flush(S);
        Check(!WarningVisible(S),TEXT("expiry"));
        Visual.Render(7,true,.2f,1.f,Eye);
        Batch.Flush(S);
        Check(WarningVisible(S) && Batch.Mesh.Get()==First,TEXT("reuse mesh"));
        Hide(S);
        Check(!WarningVisible(S),TEXT("interruption"));
    }
    if(Batch.Mesh.IsValid()) Batch.Mesh->DestroyComponent();
    UE_LOG(LogTemp,Display,TEXT("VM RUPTURE ART casts=%d peak_quads=%d errors=%d"),Cases,Peak,Errors);
    return !Errors;
}
#endif
}
