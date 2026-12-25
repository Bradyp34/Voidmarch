#include "VMImpact.h"
#include "VMEvolution.h"
#include "VMFollow.h"
#include "VMReaction.h"
#include "VMSurge.h"
#include "VMGame.h"
#include "Components/PointLightComponent.h"
#include "CollisionQueryParams.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace VMImpact
{
namespace
{
using V=FVector;
using C=FColor;
constexpr int32 MaxRounds=24,MaxBlasts=8,MaxCombos=4,MaxReactions=6,MaxFollows=4,MaxCards=4096;

// Linear vertex colors. M_Composite takes emissive strength from alpha.
// Each family has a hot core, a saturated edge and a cool outer crust.
struct FInk {C Hot,Edge,Crust;};
const FInk Palette[]={
    {{255,204,83,255},{255,69,4,159},{47,19,8,0}},
    {{100,214,255,244},{3,43,239,165},{1,2,54,14}},
    {{255,153,9,232},{232,14,0,114},{54,1,0,5}},
    {{191,253,255,192},{4,184,236,85},{2,26,121,19}},
    {{208,255,19,177},{44,174,1,76},{5,37,1,4}},
    {{241,86,255,183},{102,4,232,137},{16,1,49,5}}
};
static_assert(UE_ARRAY_COUNT(Palette)==UE_ARRAY_COUNT(VM::Tints));
const C Soot(7,6,9,0),White(255,249,211,249);

float Unit(float T){return FMath::Clamp(T,0.f,1.f);}
float Ease(float T){return 1-FMath::Square(1-Unit(T));}
float Fade(float T,float Start){return 1-FMath::SmoothStep(Start,1.f,T);}

struct FHit
{
    V At,N,X,Y,Foot;
    int32 Element;
    float Radius,Age,Life,Phase;
    bool Foe,Surface;
    int32 Surge=INDEX_NONE;
    int32 Pair=INDEX_NONE;
    int32 Reaction=INDEX_NONE,Perch=INDEX_NONE;
    int32 Follow=INDEX_NONE;
    uint8 Evolution=0,Rank=0;
    bool LocalDash=false;
    V From=V::ZeroVector;
    bool Evolved=false;
    V Ray(double Angle) const {return X*FMath::Cos(Angle)+Y*FMath::Sin(Angle);}
};

// The pair index follows the two consecutive Surge ids in VMSurge::EId.
// Ground effects stay low and project each flower, shard or thorn to its grade.
struct FBurstStyle {int32 Element;float Reach,Life;bool Ground;};
constexpr FBurstStyle Styles[]={
    {VM::Heat,186,1.10f,false}, {VM::Cold,388,1.08f,true},
    {VM::Heat,204,1.25f,false}, {VM::Toxic,304,1.38f,true},
    {VM::Cold,422,1.42f,true}, {VM::Void,178,1.23f,false}
};
static_assert(UE_ARRAY_COUNT(Styles)*2==VMSurge::Count);

// In VMReaction::EKind order. Reach sizes the artwork in cm independently
// of the damage radius. Only the root cage attaches to the ground.
constexpr FBurstStyle ReactionStyles[]={
    {VM::Cold,172,.72f,false}, {VM::Heat,178,.89f,false},
    {VM::Shock,164,.65f,false}, {VM::Void,206,.86f,false},
    {VM::Heat,197,.92f,false}, {VM::Cold,142,1.17f,true}
};
static_assert(UE_ARRAY_COUNT(ReactionStyles)==VMReaction::Count);

const FInk& Pigment(const FHit& Hit)
{
    // Differentiate powers sharing an element without changing their damage.
    static const FInk Solar={{255,244,142,247},{238,112,4,153},{58,10,1,7}};
    static const FInk Magma={{255,136,58,245},{240,19,5,155},{49,2,3,4}};
    static const FInk Heart={{255,101,174,232},{235,2,53,135},{51,2,22,11}};
    if(Hit.Surge==VMSurge::Choir) return Solar;
    if(Hit.Surge==VMSurge::Meteor) return Magma;
    if(Hit.Surge==VMSurge::Blood) return Heart;
    return Palette[Hit.Element];
}

// Quads share one non-colliding mesh, one material and one draw submission.
// Reuse the same indices while the population changes. Unused quads collapse
// to a point inside the current batch so they never extend its bounds.
struct FBatch
{
    TWeakObjectPtr<UProceduralMeshComponent> Mesh;
    TArray<V> Vertices,Normals;
    TArray<C> Colors;
    int32 Count=0,Capacity=0;

    void Card(V A,V B,V D,V E,C CA,C CB,C CD,C CE,V Normal)
    {
        if(Count>=MaxCards) return;
        ++Count;
        Vertices.Append({A,B,D,E});
        Colors.Append({CA,CB,CD,CE});
        Normals.Append({Normal,Normal,Normal,Normal});
    }
    void Begin()
    {
        Count=0;
        Vertices.Reset();
        Normals.Reset();
        Colors.Reset();
    }
    void Flush(AVMState* State)
    {
        if(!Count)
        {
            if(Mesh.IsValid()) Mesh->SetVisibility(false);
            if(Capacity>512) Capacity=0;
            return;
        }
        if(!Mesh.IsValid())
        {
            // AGameStateBase inherits AInfo, which is hidden in game.
            // Use the room's visible, stationary presentation actor.
            auto* Owner=State->Arena.Get();
            if(!Owner) return;
            auto* M=NewObject<UProceduralMeshComponent>(Owner);
            M->SetupAttachment(Owner->GetRootComponent());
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
        const bool Grow=Count>Capacity;
        if(Grow) Capacity=FMath::RoundUpToPowerOfTwo(uint32(FMath::Max(Count,128)));
        const V Pad=Vertices[0];
        while(Vertices.Num()<4*Capacity)
        {
            Vertices.Add(Pad);
            Normals.Add(V::UpVector);
            Colors.Add(Soot);
        }
        if(Grow)
        {
            TArray<int32> Indices;
            Indices.Reserve(Capacity*6);
            for(int32 I=0;I<4*Capacity;I+=4)
                Indices.Append({I,I+2,I+1,I,I+3,I+2});
            Mesh->CreateMeshSection(0,Vertices,Indices,Normals,{},Colors,{},false);
        }
        else Mesh->UpdateMeshSection(0,Vertices,Normals,{},Colors,{});
    }
};

struct FPainter
{
    FBatch& Batch;
    const FHit& H;
    const FInk& Ink;
    const bool Blast;
    const V Viewer,View,Right,Up;
    const float R,T,Motion;
    FPainter(FBatch& B,const FHit& Hit,V Eye,float Size,float Move)
        : Batch(B),H(Hit),Ink(Pigment(Hit)),Blast(H.Radius>0),
        Viewer(Eye),View((Eye-H.At).GetSafeNormal()),Right(((FMath::Abs(View.Z)<.97?V::UpVector:V::ForwardVector)^View).GetSafeNormal()),
        Up(View^Right),R(Size),T(FMath::Lerp(.23f,H.Age/H.Life,Move)),Motion(Move) {}

    // Dashing through a stationary ring can otherwise carry a plate across
    // the near plane. Suppress the nearest stroke while passing through.
    bool NearRing(V A,V B) const
    {
        return H.Follow!=INDEX_NONE && !H.Foe &&
            (V::DistSquared(Viewer,A)<60*60 || V::DistSquared(Viewer,B)<60*60 ||
             V::DistSquared(Viewer,(A+B)*.5)<60*60);
    }

    // The trail moves through world space. Only the cross section turns
    // toward the viewer, so a spark is still visible edge-on.
    void Trail(V A,V B,float W,float End,C Tail,C Head)
    {
        if(NearRing(A,B)) return;
        const V Cross=((H.Pair==INDEX_NONE && H.Reaction==INDEX_NONE && H.Follow==INDEX_NONE?View:Viewer-A)^(B-A)).GetSafeNormal();
        Batch.Card(A-Cross*W,B-Cross*End,B+Cross*End,A+Cross*W,Tail,Head,Head,Tail,View);
    }

    // A cut shard with differently lit faces along its long ridge.
    void Shard(V A,V B,float W,C Base,C Tip,C Facet)
    {
        if(NearRing(A,B)) return;
        const V Cross=((H.Pair==INDEX_NONE && H.Reaction==INDEX_NONE && H.Follow==INDEX_NONE?View:Viewer-A)^(B-A)).GetSafeNormal()*W;
        const V Joint=FMath::Lerp(A,B,.36);
        Batch.Card(A,Joint-Cross,B,Joint,Base,Facet,Tip,Tip,View);
        Batch.Card(A,Joint,B,Joint+Cross,Base,Tip,Tip,Base,View);
    }

    // Three adjoining trapezoids make a small irregular octagon. A point
    // glint and a baked rim keep the droplets readable on light backgrounds.
    void Puff(V P,float Size,C Base,C Top,bool Wet=false)
    {
        const V X=Right*Size,Y=Up*Size;
        Batch.Card(P-X*.47-Y,P+X*.39-Y,P+X-Y*.38,P-X-Y*.43,Base,Base,Base,Base,View);
        Batch.Card(P-X-Y*.43,P+X-Y*.38,P+X+Y*.39,P-X+Y*.39,Base,Base,Top,Top,View);
        Batch.Card(P-X+Y*.39,P+X+Y*.39,P+X*.35+Y,P-X*.42+Y,Top,Top,Top,Top,View);
        if(Wet)
        {
            P+=View*(.03*Size)+Y*.47;
            Trail(P-X*.51,P-X*.04,.15f*Size,.21f*Size,Ink.Hot,White);
        }
    }

    void Scar()
    {
        if(!H.Surface || (H.N|View)<.04) return;
        // Keep residue attached to the actual wall / ramp. No scorch
        // decals in mid-air or on a creature after it has moved away.
        // Keep the scar in contact with its surface even when a far-away
        // impact needs larger flying fragments to remain visible.
        const float Size=FMath::Min(R,Blast?170.f:54.f)*(Blast?.50f:.31f)*Fade(T,.73f);
        const bool Acid=H.Element==VM::Toxic;
        const C Fill=Acid?Ink.Crust:Soot;
        const V P=H.Foot+H.N*.75;
        constexpr int32 N=12;
        V A=P+H.Ray(H.Phase)*Size;
        for(int32 I=1;I<=N;++I)
        {
            const V B=P+H.Ray(H.Phase+UE_TWO_PI*I/N)*(Size*(I%2?.70:1.));
            Batch.Card(P,A,B,P,Fill,Ink.Crust,Ink.Crust,Fill,H.N);
            // Bright vein inside a dark fissure reads on snow as well as
            // on the dark decks in the orbital base.
            if(I%2==0)
            {
                const V Tip=FMath::Lerp(A,B,.57);
                const V Lift=H.N*.28;
                const V End=P+(Tip-P)*(1.36+.17*(I%5));
                Batch.Card(P+Lift,A+Lift,End+Lift,B+Lift,Fill,Ink.Crust,Soot,Ink.Crust,H.N);
                const V L=Lift*2;
                const C Color=T<.36f?Ink.Hot:Ink.Edge;
                Batch.Card(P+L,FMath::Lerp(A,Tip,.58)+L,FMath::Lerp(Tip,End,.81)+L,Tip+L,
                    Ink.Crust,Color,Ink.Crust,Ink.Edge,H.N);
            }
            A=B;
        }
    }

    // Eject sparks into the hemisphere above the contact plane. Sample the
    // same ballistic arc twice to form a moving, tapered incandescent streak.
    void Sparks(int32 Count,float Fall,bool Debris)
    {
        const float S=T*(Blast?1.42f:1.19f);
        if(S>=1) return;
        for(int32 I=0;I<Count;++I)
        {
            const float Age=S*(1+.14f*(I%4));
            if(Age>=1) continue;
            const V Axis=H.Ray(H.Phase+2.4*I);
            const V Velocity=Axis*(.92+.22*((I*5)%7))+H.N*(.42+.23*(I%6));
            auto Point=[&](float A)
            {
                const V D=Velocity*A-V::UpVector*(A*A*Fall);
                return H.At+(D-H.N*FMath::Min(0.,D|H.N))*R;
            };
            const float Size=R*Fade(Age,.37f);
            const V A=Point(FMath::Max(0.f,Age-.17f)),B=Point(Age+.065f);
            const float W=Size*(Blast?.017f:.037f);
            // A wider, dark edge against pale scenery and a smaller
            // incandescent filament at the leading end of each spark.
            Trail(A,B,0,W*1.42f,Ink.Crust,Ink.Edge);
            const V Lift=View*(W*.39);
            Trail(FMath::Lerp(A,B,.15)+Lift,B+Lift,0,W*.70f,Ink.Edge,Ink.Hot);
            if(Debris && I%3==0)
            {
                const float Spin=H.Phase+I+Age*13*Motion;
                const V Offset=(Right*FMath::Cos(Spin)+Up*FMath::Sin(Spin))*W*3.8;
                Shard(B-Offset,B+Offset,W*2.3f,Soot,Ink.Edge,Ink.Crust);
            }
        }
    }

    void Shatter()
    {
        const float Size=R*Fade(T*3.7f,.1f);
        if(Size>0)
        {
            Puff(H.At+View*.5,Size*.22f,Ink.Edge,White);
            for(int32 I=0;I<7;++I)
            {
                const double A=H.Phase+I*.898;
                const V D=Right*FMath::Cos(A)+Up*FMath::Sin(A);
                Trail(H.At,H.At+D*(Size*(.29+.23*(I%3))),Size*.057f,0,White,Ink.Edge);
            }
        }
        // Send chips and wisps out past the target silhouette. The short
        // pressure front is broken so it cannot be read as a damage area.
        if(Blast)
        {
            const float Front=Ease(T*2.8f);
            const float Strength=Fade(T*2.8f,.06f);
            auto Direction=[&](float Angle)
            {
                return Right*FMath::Cos(Angle)+Up*FMath::Sin(Angle);
            };
            for(int32 I=0;I<19;++I)
            {
                const float A=H.Phase+I*UE_TWO_PI/19;
                const float Age=T*(1+.12f*(I%5));
                if(Age>=1) continue;
                const V D=Direction(A);
                const V P=H.At+D*(R*(.17+.66*Front+.027*(I%6)));
                if(Strength>0)
                {
                    const V Q=H.At+Direction(A+.23f)*(P-H.At).Size();
                    Trail(P,Q,R*Strength*.022f,0,Ink.Hot,Ink.Edge);
                    Shard(P-D*R*.17*Strength,P+D*R*(.28+.08*(I%5))*Strength,
                        R*.033f*Strength,Ink.Edge,White,Ink.Hot);
                }
                if(I%2 || D.Z<-.38) continue;
                const V Dust=H.At+R*(D*(.32+.69*Ease(Age*2))+H.N*.11+V::UpVector*(.23+.83*Age));
                const float Width=R*(.058f+.027f*(I%4))*Ease(Age*7)*Fade(Age,.23f);
                Puff(Dust,Width,Age<.17f?Ink.Edge:C(32,23,19,0),Age<.17f?Ink.Hot:C(96,71,54,0));
            }
        }
        Sparks(Blast?34:15,1.1f,true);
    }

    void Charge()
    {
        // Forks writhe continuously along each channel. No randomized
        // per-frame noise, switching visibility or pulsing light.
        const float Reach=R*(.34f+Ease(T*5))*Fade(T,.53f);
        const int32 Count=Blast?10:6;
        for(int32 I=0;I<Count;++I)
        {
            const V Axis=H.Ray(H.Phase+I*UE_TWO_PI/Count+.21*(I%3));
            const V Side=H.N^Axis;
            const float Width=Reach*(Blast?.024f:.045f);
            const V Span=Axis*(.61+.18*(I%4))+H.N*(.06+.15*(I%5));
            V P=H.At;
            for(int32 J=1;J<=7;++J)
            {
                const double U=J/7.;
                const double Twist=FMath::Sin(H.Phase+I*2.3+J*1.8+Motion*21*T);
                const V Offset=Side*(.095*Twist+(J%2?.069:-.047))+H.N*(.069*FMath::Abs(Twist));
                const V B=H.At+(Span*U+Offset)*Reach;
                const float W=Width*(1-.1f*J);
                Trail(P,B,2*W,1.7f*W,Ink.Crust,Ink.Edge);
                const V Lift=View*(Width*.63);
                Trail(P+Lift,B+Lift,W,W*.77f,Ink.Edge,I%3?Ink.Hot:White);
                if(J==4)
                {
                    const V Fork=B+Reach*(Axis*.09+Side*.19);
                    Trail(B,Fork,W*.85f,W*.57f,Ink.Hot,Ink.Edge);
                    Trail(Fork,Fork+Reach*(Axis*.28+Side*.13+H.N*.08),W*.58f,0,Ink.Hot,Ink.Edge);
                }
                P=B;
            }
        }
        Puff(H.At,Reach*.087f,Ink.Edge,Ink.Hot);
        Sparks(Blast?18:6,.4f,false);
    }

    void Fire()
    {
        // Flames leave the impact normal, then turn upward. The deep red
        // outside bends around a narrower hot inner tongue.
        const int32 Count=Blast?12:5;
        for(int32 I=0;I<Count;++I)
        {
            const float Time=T*(1+.16f*(I%3));
            if(Time>=1) continue;
            const float Height=R*(.15f+Ease(Time*4))*Fade(Time,.36f)*(.59f+.22f*(I%4));
            const float W=Height*(Blast?.078f:.15f);
            const V Axis=H.Ray(H.Phase+I*2.4);
            const V Source=H.At+Axis*(.068+.15*(I%4))*R*Ease(Time*6)+H.N*R*.06;
            const V Rise=H.N*.22+Axis*.28+V::UpVector*.69;
            const V Sway=Right*(Height*.15*FMath::Sin(I*2.2+Time*11*Motion));
            const V Mid=Source+Rise*(Height*.46)-Sway;
            const V Top=Source+Rise*Height+Sway;
            const V Lift=View*(W*.35);
            Puff(Source,W*1.5f,Ink.Crust,Ink.Edge);
            Trail(Source,Mid,W*1.72f,W*1.21f,Ink.Crust,Ink.Edge);
            Trail(Mid,Top,W*1.21f,0,Ink.Edge,Ink.Crust);
            Trail(Source+Lift,Mid+Lift,W*.97f,W*.56f,White,Ink.Hot);
            Trail(Mid+Lift,FMath::Lerp(Mid,Top,.58)+Lift,W*.56f,0,Ink.Hot,Ink.Edge);
            if(I%2==0 && Time>.18f)
            {
                const V Ember=Top+V::UpVector*(R*Time*.55);
                Trail(Ember,Ember+V::UpVector*W*1.25,W*.21f,0,Ink.Hot,Ink.Edge);
            }
        }
        Sparks(Blast?15:6,-.32f,false);
    }

    void Ice()
    {
        const int32 Count=Blast?16:7;
        for(int32 I=0;I<Count;++I)
        {
            const V D=H.Ray(H.Phase+I*2.4);
            const float Age=Unit(T*(1+.13f*(I%4)));
            const float Length=R*(.14f+Ease(Age*5))*Fade(Age,.48f);
            const V Base=H.At+D*Length*(.10+.09*(I%4));
            const V Tip=Base+Length*(D*(.52+.14*(I%3))+H.N*(.24+.19*(I%5)));
            const float Width=Length*(Blast?.082f:.125f);
            Shard(Base,Tip,Width,Ink.Crust,Ink.Hot,Ink.Edge);
            const V Lift=View*Width*.28;
            Trail(Base+Lift,FMath::Lerp(Base,Tip,.88)+Lift,Width*.31f,0,Ink.Edge,White);
            // A second, detached chip spins off the growing crystal.
            const V P=H.At+R*(D*(Age*1.39)+H.N*(Age*1.8)-V::UpVector*(Age*Age*1.23));
            const double Angle=I+Age*Motion*10;
            const V Chip=(Right*FMath::Cos(Angle)+Up*FMath::Sin(Angle))*R*.12*Fade(Age,.62f);
            Shard(P-Chip,P+Chip,Width*.46f,Ink.Edge,White,Ink.Crust);
        }
    }

    void Acid()
    {
        const int32 Count=Blast?22:10;
        for(int32 I=0;I<Count;++I)
        {
            const float Age=Unit(T*(1+.13f*(I%5)));
            if(Age>=1) continue;
            const V D=H.Ray(H.Phase+I*2.4);
            const V Velocity=D*(.65+.17*(I%4))+H.N*(.64+.33*(I%5))+V::UpVector*.46;
            const V Offset=(Velocity-V::UpVector*(Age*2.35))*Age;
            const double Normal=Offset|H.N;
            const V Center=H.At+R*(Offset-H.N*FMath::Min(0.,Normal));
            const float W=R*(.043f+.024f*(I%4))*Fade(Age,.56f);
            if(Normal>0)
            {
                const V Stem=Center-R*(Velocity-V::UpVector*(4.7*Age))*FMath::Min(.14f,Age);
                Trail(Stem,Center,0,W*.75f,Ink.Crust,Ink.Edge);
            }
            Puff(Center,W,Ink.Crust,Ink.Edge,true);
        }
        for(int32 I=0;I<4;++I)
        {
            const float Age=Unit(T*(1+.24f*I));
            const V P=H.At+R*(V::UpVector*Age*.59+H.Ray(I*2.4+H.Phase)*Age*.39);
            Puff(P,R*.19f*Fade(Age,.34f),Ink.Edge,Ink.Hot,true);
        }
    }

    void Rift()
    {
        const float Size=R*Fade(T,.56f);
        const float Spin=T*Motion*6;
        // The iris contracts while fragments follow the curved streamlines
        // toward the dark center. Alternate the tilt of the two orbital bands.
        auto Arm=[&](double Angle,double Depth,double Tilt)
        {
            const double U=FMath::Cos(Angle),Vt=FMath::Sin(Angle);
            return H.At+Depth*(Right*U+Up*(Vt*.68+U*Tilt)+View*Vt*.22);
        };
        for(int32 I=0;I<(Blast?6:4);++I)
        {
            const double Phase=H.Phase+I*2.4-Spin;
            const double Tilt=I%2?.32:-.32;
            V P=Arm(Phase,Size,Tilt);
            for(int32 J=1;J<=14;++J)
            {
                const double U=J/14.;
                const V B=Arm(Phase-U*3,Size*(1-.81*U),Tilt);
                const float W=Size*(Blast?.035f:.047f);
                const V Lift=View*W*.39;
                Trail(P,B,W*(J-1)/9,W*J/9,Ink.Crust,Ink.Edge);
                Trail(P+Lift,B+Lift,W*(J-1)/19,W*J/19,Ink.Edge,J<8?Ink.Edge:Ink.Hot);
                if(J==3+(I*3)%9)
                    Shard(P,B,W*1.9f,Ink.Edge,Ink.Hot,Ink.Crust);
                P=B;
            }
        }
        const V Front=H.At+View*Size*.16;
        Puff(Front,Size*.23f,Ink.Edge,Ink.Hot);
        Puff(Front+View*Size*.025,Size*.177f,C(1,0,3,0),Soot);
    }

    // The outer lobes arrive after the initial detonation. Keep the
    // center clear again as the wave travels away from the contact.
    void Erupt()
    {
        const float Wave=T*1.52f;
        if(Wave>=1 || H.Element==VM::Kinetic || H.Element==VM::Shock) return;
        for(int32 I=0;I<9;++I)
        {
            const float U=Unit(Wave-.048f*(I%4));
            if(U<=0) continue;
            const float Reach=R*Ease(U*4)*Fade(Wave,.51f);
            const V D=H.Ray(H.Phase+I*UE_TWO_PI/9);
            const V Edge=H.At+D*R*(.38+Ease(U*2.2)*.86);
            const V Center=Edge+H.N*Reach*.12;
            const V Rise=H.N*(.32+.13*(I%4))+D*.27;
            if(H.Element==VM::Heat)
            {
                const V Peak=Center+Reach*(Rise+V::UpVector*.21);
                const V Lift=View*Reach*.025;
                Shard(Edge,Peak,Reach*.13f,Ink.Crust,Ink.Edge,Ink.Edge);
                Trail(Edge+Lift,FMath::Lerp(Center,Peak,.66)+Lift,Reach*.064f,0,Ink.Hot,Ink.Edge);
            }
            else if(H.Element==VM::Cold)
            {
                const V Peak=Center+Reach*Rise;
                Shard(Edge,Peak,Reach*.096f,Ink.Crust,Ink.Hot,Ink.Edge);
                Shard(Edge,Center+Reach*(Rise*.64-D*.28),Reach*.057f,Ink.Edge,White,Ink.Crust);
            }
            else if(H.Element==VM::Toxic)
            {
                const V Splash=Center+Reach*Rise*4*U*(1-U);
                Trail(Edge,Splash,0,Reach*.047f,Ink.Crust,Ink.Edge);
                Puff(Splash,Reach*.107f,Ink.Crust,Ink.Edge,true);
            }
            else if(H.Element==VM::Void)
            {
                // A gravity well draws inward rather than expanding.
                const V Head=H.At+D*R*1.46*(1-Ease(U))+Rise*Reach*.48;
                const V Tail=Head+Reach*((H.N^D)*.31+D*.15);
                Shard(Tail,Head,Reach*.059f,Ink.Crust,Ink.Hot,Ink.Edge);
            }
        }
    }

    // Follow the animated torso rather than the original hit point. These
    // marks are driven by the same active burn and slow flags on all peers.
    // Keep the aim point and attack wind-ups clear through the middle.
    void Status(float Time)
    {
        const float Clock=Time*Motion+H.Phase;
        const V Z=V::UpVector;
        if(H.Element==VM::Void)
        {
            for(int32 I=0;I<2;++I)
            {
                auto Orbit=[&](float T0)
                {
                    const float A=Clock*5+I*UE_PI+T0*2.4f;
                    return H.At+R*(H.Ray(A)*(1.45-.40*T0)+Z*(.06-.49*T0+.18*FMath::Sin(A)));
                };
                V P=Orbit(0);
                for(int32 J=1;J<=9;++J)
                {
                    const V Q=Orbit(J/9.f);
                    Trail(P,Q,(J-1)*R*.009f,J*R*.009f,J<6?Ink.Crust:Ink.Edge,J<9?Ink.Edge:Ink.Hot);
                    P=Q;
                }
                Shard(P-Z*.18*R,P+Z*.18*R,R*.08f,Ink.Crust,Ink.Hot,Ink.Edge);
            }
            return;
        }
        for(int32 I=0;I<7;++I)
        {
            const V D=H.Ray(H.Phase+I*UE_TWO_PI/7);
            const V Base=H.At+R*D*(.84+.08*(I%3));
            const float Phase=FMath::Frac(Clock*1.23f+I*.37f);
            const float Width=R*FMath::Sin(Phase*UE_PI);
            if(H.Element==VM::Heat)
            {
                const V P=Base+R*Z*(.12+.13*(I%3));
                const V Q=P+R*(Z*(.79+.26*FMath::Sin(Clock*9+I*4))+D*.29);
                const V Lift=View*(.04*R);
                Shard(P,Q,R*.21f,Ink.Crust,Ink.Edge,Ink.Edge);
                Trail(P+Lift,FMath::Lerp(P,Q,.63)+Lift,R*.12f,0,Ink.Hot,Ink.Edge);
                const V Ember=P+R*(Z*(.48+1.1*Phase)+D*.4);
                Trail(Ember,Ember+Z*.22*Width,Width*.055f,0,Ink.Hot,Ink.Edge);
            }
            else if(H.Element==VM::Toxic)
            {
                const V Bubble=Base+R*(Z*(Phase*1.44-.49)+D*Phase*.46);
                Puff(Bubble,Width*(.13f+.045f*(I%3)),Ink.Crust,Ink.Edge,true);
                Trail(Bubble-Z*Width*.48,Bubble,0,Width*.10f,Ink.Crust,Ink.Edge);
            }
            else if(H.Element==VM::Cold)
            {
                const V Foot=Base-Z*R*.62;
                const V Tip=Base+R*(D*.36+Z*(.02+.12*(I%4)));
                Shard(Foot,Tip,R*.17f,Ink.Crust,Ink.Hot,Ink.Edge);
                const V Particle=Tip+R*(D*.29+Z*(.34-Phase*.87));
                Shard(Particle-Z*Width*.14,Particle+Z*Width*.14,Width*.067f,Ink.Edge,White,Ink.Crust);
            }
        }
    }

    void Surge()
    {
        const float Width=R*.034f*Fade(T,.28f);
        const C Gold(255,153,10,194);
        const C Flare=H.Evolved?Gold:Ink.Hot;
        // An evolved effect has a second, counter-rotating gold orbit.
        // Draw broken arcs so they never cover the target's weak spot.
        for(int Ring=0;Ring<=(H.Evolved?1:0);++Ring)
        {
            const float Span=R*(.48f+.37f*Ease(T*3)+Ring*.22f);
            const float Offset=H.Phase+(Ring?-3.f:3.f)*T;
            auto ArcPoint=[&](int Index)
            {
                const float A=Offset+Index*UE_TWO_PI/24;
                return H.At+(Right*FMath::Cos(A)+Up*FMath::Sin(A))*Span;
            };
            for(int I=0;I<24;++I)
            {
                if(I%6==0) continue;
                Trail(ArcPoint(I),ArcPoint(I+1),Width*.4f,Width*(I%6)*.55f,
                    Ring?Gold:Ink.Edge,Ring?Gold:Ink.Hot);
            }
            for(int I=0;I<24;I+=6)
            {
                const V Point=ArcPoint(I);
                Shard(Point-(Point-H.At)*.13,Point+(Point-H.At)*.22,Width*2,Ink.Crust,White,Flare);
            }
        }
        if(H.Surge==VMSurge::Meteor)
        {
            // A dark faceted core stays legible against bright terrain and
            // the flame underneath. Adjacent strikes arrive slightly apart.
            const V Fall=V(.24,-.19,1)*R;
            const float Flight=Unit(T*(2.6f+.28f*FMath::Sin(H.Phase)));
            const V Rock=H.At+Fall*(3.6*(1-Flight*Flight))+View*R*.14;
            const float Scale=R*Fade(T,.22f);
            Trail(Rock+Fall*2.8,Rock,0,Scale*.26f,Ink.Crust,Ink.Edge);
            for(int I=-1;I<=1;++I)
            {
                const V Point=Rock+Right*Scale*.16*I;
                Shard(Point+Fall*(1.8-.6*FMath::Abs(I)),Point-Fall*.15,Scale*.12f,Ink.Edge,White,Flare);
            }
            const V Hub=Rock+View*Scale*.34;
            auto Rim=[&](int I)
            {
                const float A=H.Phase+Flight*2+I*UE_PI/4;
                return Hub+(Right*FMath::Cos(A)+Up*FMath::Sin(A))*Scale*(I%2?.24:.28);
            };
            for(int I=0;I<8;++I)
            {
                const V A=Rim(I),B=Rim(I+1),Knee=FMath::Lerp(Hub,A,.54)+View*Scale*.1;
                Batch.Card(Hub,Knee,A,B,Soot,I%3?Ink.Crust:Ink.Edge,Ink.Crust,Ink.Edge,View);
                if(!(I%2)) Trail(Knee+View,A+View,Width*.12f,Width*.66f,Ink.Edge,Flare);
            }
        }
        else if(H.Surge==VMSurge::Wake)
        {
            // The dash leaves its origin behind the camera. Send a low
            // front of ice across the ground to mark the control radius.
            const float Span=(H.Evolved?500.f:300.f)*(.44f+.56f*Ease(T*4));
            const float Height=Fade(H.Age/H.Life,.52f)*(.65f+.35f*Motion);
            const V Center=H.At-V::UpVector*75;
            for(int I=0;I<24;++I)
            {
                const V D=H.Ray(H.Phase+I*UE_PI/12);
                const V A=Center+D*Span;
                const V B=Center+H.Ray(H.Phase+(I+1)*UE_PI/12)*Span;
                const V Tip=A+D*24+V::UpVector*((I%2?35:62)*Height);
                Trail(A,B,3*Height,Height,Ink.Edge,Flare);
                Shard(A-V::UpVector*15,Tip,11*Height,Ink.Crust,White,Ink.Edge);
            }
        }
        else if(H.Surge==VMSurge::Spool || H.Surge==VMSurge::Choir || H.Surge==VMSurge::Thorns || H.Surge==VMSurge::Spike)
        {
            if(H.Surge==VMSurge::Choir)
            {
                const V Halo=H.At+Up*R*.84+View*R*.26;
                for(int I=0;I<4;++I)
                {
                    const V Axis=I%2?Right:Up;
                    const V Point=Halo+Axis*Width*(I<2?1:-1)*(I%2?7:15);
                    Shard(Halo,Point,Width*2.4f,White,Ink.Hot,Ink.Edge);
                }
            }
            // Leave space around the camera for the first-person weapon.
            const V A=H.Surge==VMSurge::Spool?H.From:FMath::Lerp(H.From,H.At,.21)+Up*R*.48;
            V Last=A;
            for(int I=1;I<=12;++I)
            {
                const float U=I/12.f;
                const float Amp=FMath::Sin(UE_PI*U)*R;
                const float Angle=U*UE_TWO_PI+H.Phase+T*4;
                V Point=FMath::Lerp(A,H.At,double(U));
                if(H.Surge==VMSurge::Spool)
                    Point+=Amp*(Right*FMath::Cos(Angle+I*9)*.27+Up*FMath::Sin(Angle+I*2)*.2);
                else Point+=Amp*(Right*FMath::Cos(Angle)+Up*FMath::Sin(Angle))*.51;
                if(H.Surge==VMSurge::Thorns && !(I%3)) Shard(Last,Point,Width*2.5f,Ink.Crust,Flare,Ink.Edge);
                else
                {
                    Trail(Last,Point,Width,Width*1.3f,Ink.Crust,Ink.Edge);
                    Trail(Last+View,Point+View,Width*.4f,Width*.52f,Flare,White);
                }
                Last=Point;
            }
        }
        else
        {
            for(int I=0;I<12;++I)
            {
                const float U=H.Surge==VMSurge::Edge?1-Ease(T*1.7f):Ease(T*2);
                const V Dir=H.Ray(H.Phase+I*UE_TWO_PI/12+U*1.15);
                const V Base=H.At+Dir*R*(.48+U*.87);
                const V Tip=Base+(H.Surge==VMSurge::Wake?Up:Dir)*R*(I%2?.24:.47);
                Shard(Base,Tip,Width*2.5f,Ink.Crust,Flare,Ink.Edge);
            }
        }
    }

    // An outlined filament keeps lightning legible against bright terrain.
    void Filament(V A,V B,float Width,C Shell,C Core)
    {
        const V Lift=View*Width*.47;
        Trail(A,B,Width,Width*.83f,Ink.Crust,Shell);
        Trail(A+Lift,B+Lift,Width*.48f,Width*.35f,Shell,Core);
    }

    void Combo(const FVMLevel& Level)
    {
        const V Z=V::UpVector;
        const float FadeOut=Fade(H.Age/H.Life,.55f);
        const float Size=R*FadeOut;
        const float Turn=T*Motion;
        const C Gold(255,166,11,184),Mint(43,255,159,159),Rose(255,12,88,167);
        auto Ground=[&](V P)
        {
            P.Z=Level.Floor(P)+6;
            return P;
        };
        auto Radial=[&](double A){return Right*FMath::Cos(A)+Up*FMath::Sin(A);};
        switch(H.Pair*2)
        {
        case VMSurge::Spool:
        {
            // Put the empty center just in front of the impact. The enemy's
            // mesh and the ordinary Sunstamp blast would otherwise bury it.
            const V Sun=H.At+View*R*.48+Up*R*.26;
            for(int I=0;I<12;++I)
            {
                const double A=H.Phase+I*UE_PI/6+Turn*.64;
                const V D=Radial(A);
                const float Span=R*(.25f+.42f*Ease(T*4));
                const V Root=Sun+D*Span;
                const V Tip=Root+D*Size*(I%2?.35:.72);
                Shard(Root,Tip,Size*.094f,Ink.Crust,Gold,Ink.Edge);
                Shard(Root+View*2,FMath::Lerp(Root,Tip,.71)+View*2,Size*.036f,Gold,White,Ink.Hot);
                V P=Root;
                for(int J=1;J<=6;++J)
                {
                    const double U=J/6.;
                    const double Lift=FMath::Sin(U*UE_PI);
                    const double Reach=(J%2?.24:.10)+.08*FMath::Cos(Turn*15+I*5+J);
                    const V Q=Sun+Radial(A+U*UE_PI/6)*(Span+Size*Lift*Reach)+View*(Size*Lift*.18);
                    Filament(P,Q,Size*.029f,Palette[VM::Shock].Edge,Palette[VM::Shock].Hot);
                    P=Q;
                }
            }
            break;
        }
        case VMSurge::Edge:
            // Icebreaker. Purple seams split open into a delayed fan of ice.
            for(int I=0;I<21;++I)
            {
                const float U=Unit(T*1.27f-.055f*(I%5));
                if(U<=0 || U>=1) continue;
                const V D=H.Ray(H.Phase+I*UE_TWO_PI/21);
                const V Across=Z^D;
                const float Reach=R*(.32f+.58f*Ease(U*2));
                const float Scale=Size*.22f*Ease(U*6)*Fade(U,.47f);
                const V Root=Ground(H.At+D*Reach);
                const V Tip=Root+Scale*(D*.81+Z*(I%2?.58:.95));
                const V Knee=Ground(H.At+Reach*(D*.78+Across*.085));
                Trail(Ground(H.At+D*Reach*.54),Knee,0,Scale*.055f,Soot,Palette[VM::Void].Edge);
                Trail(Knee,Root,Scale*.055f,Scale*.11f,Palette[VM::Void].Edge,Ink.Hot);
                Shard(Root,Tip,Scale*.17f,Ink.Crust,White,Ink.Edge);
                Shard(Root,Tip-Scale*(Z*.3+Across*.48),Scale*.118f,Palette[VM::Void].Edge,Ink.Hot,Ink.Edge);
                const V Chip=Tip+Scale*(D*.35+Z*(.4-U));
                Shard(Chip,Chip+(Across+Z)*Scale*.26,Scale*.08f,Ink.Edge,White,Ink.Hot);
            }
            break;
        case VMSurge::Meteor:
            // Starfall. Comets converge on a hollow five-point stellar core.
            for(int I=0;I<5;++I)
            {
                const double A=UE_PI*.5+I*UE_TWO_PI/5-Turn*.45;
                const float Collapse=Ease(T*2.75f);
                const float Span=R*(1.39f-.86f*Collapse)+Size*.29f*Ease((T-.36f)*5);
                const V Star=H.At+Up*R*1.02+View*R*.44;
                const V Tip=Star+Radial(A)*Span;
                for(int Side:{-1,1})
                {
                    const V Joint=Star+Radial(A+Side*UE_PI/5)*Span*.47;
                    Shard(Joint,Tip,Size*.095f,Ink.Crust,White,Gold);
                    Trail(Joint+View*2,Tip+View*2,Size*.033f,0,Ink.Hot,White);
                }
                const float Ember=Size*(1-Collapse);
                if(Ember<=0) continue;
                const V Tail=Tip+(Radial(A+.25)+Z*.84)*Ember*1.76;
                Shard(Tail,Tip,.12f*Ember,Ink.Crust,Gold,Ink.Edge);
                Puff(Tip,Ember*.076f,Ink.Edge,White);
            }
            break;
        case VMSurge::Thorns:
        {
            // Lifeline. Weave a low crown of thorns with four rising hearts.
            const float Span=R*(.44f+.56f*Ease(T*4));
            auto Vine=[&](double A){return Ground(H.At+H.Ray(A)*Span)+Z*Size*(.049+.023*FMath::Sin(A*8));};
            V Last=Vine(H.Phase+Turn);
            for(int I=1;I<=40;++I)
            {
                const double A=H.Phase+Turn+I*UE_TWO_PI/40;
                const V Point=Vine(A);
                Trail(Last,Point,Size*.014f,Size*.018f,Ink.Crust,Mint);
                Last=Point;
                if(I%2) Shard(Point,Point+Size*(H.Ray(A)*.13+Z*.14),Size*.034f,Ink.Crust,Ink.Hot,Ink.Edge);
                if(I%10) continue;
                const V Hub=Point+Z*Size*.14;
                const V Face=(Viewer-Hub).GetSafeNormal();
                const V X=(Z^Face).GetSafeNormal(UE_SMALL_NUMBER,Right)*Size*.081;
                const V Y=Face^X;
                for(int Side:{-1,1})
                {
                    const V D=X*Side;
                    Batch.Card(Hub-Y,Hub+D,Hub+D*.85+Y*.66,Hub+D*.45+Y*.8,Rose,Rose,White,Rose,Face);
                    Batch.Card(Hub-Y,Hub+D*.45+Y*.8,Hub+Y*.48,Hub,Rose,Rose,White,Rose,Face);
                }
            }
            break;
        }
        case VMSurge::Bloom:
            // Winter rot. Frost petals unfold in two waves and shed spores.
            for(int I=0;I<12;++I)
            {
                const float U=Unit((T-.11f*(I%2)-.025f*(I%4))*1.28f);
                if(U<=0 || U>=1) continue;
                const double A=H.Phase+I*UE_TWO_PI/12;
                const V Root=Ground(H.At+H.Ray(A)*R*(I%2?.96:.58));
                const float Scale=Size*.14f*Ease(U*6)*Fade(U,.59f);
                const float Open=Ease(U*3);
                for(int J=0;J<6;++J)
                {
                    const V D=H.Ray(A+J*UE_PI/3);
                    const V Petal=Root+Scale*(D*Open+Z*(1.14-.76*Open+.26*(J%2)));
                    Shard(Root,Petal,Scale*.24f,Ink.Crust,Ink.Hot,J%2?Mint:Ink.Edge);
                }
                Puff(Root+Z*Scale*.4,Scale*.29f,Palette[VM::Toxic].Edge,Palette[VM::Toxic].Hot,true);
                const V Seed=Root+Scale*(Z*(.74+U)+H.Ray(A+Turn*3)*U);
                Shard(Seed-Z*Scale*.21,Seed+Z*Scale*.14,Scale*.106f,Ink.Edge,White,Mint);
            }
            break;
        case VMSurge::Vortex:
            // Thunderhead. Three widening funnels of violet wind, each with
            // a broken gold bolt following the outer edge of its helix.
            for(int I=0;I<3;++I)
            {
                V Wind=H.At,Arc=H.At;
                for(int J=0;J<=22;++J)
                {
                    const double U=J/22.;
                    const double A=H.Phase+I*UE_TWO_PI/3+U*6-Turn*6;
                    const V D=H.Ray(A);
                    const V P=H.At+R*(D*(.37+.68*U)+Z*(1.93*U-.54));
                    const V Q=P+Size*(D*(J%2?.26:.04)+Z*(.13*FMath::Sin(J*3.7+Turn*12)));
                    if(J)
                    {
                        const float W=Size*.066f*FMath::Sin(UE_PI*(J-.5f)/22);
                        Trail(Wind,P,W,W,Ink.Crust,Ink.Edge);
                        Filament(Arc,Q,W*.51f,Gold,White);
                    }
                    Wind=P;
                    Arc=Q;
                }
            }
            break;
        }
    }

    // Aim through the middle of a reaction. Give each family its own
    // silhouette, recognizable even when the motion control is at zero.
    void Reaction(const FVMLevel& Level)
    {
        const V Z=V::UpVector;
        const float Size=R*Fade(H.Age/H.Life,.48f);
        const C Gold(255,167,6,169),Mint(44,255,154,137);
        const auto& Poison=Palette[VM::Toxic];
        const auto& Ice=Palette[VM::Cold];
        switch(H.Reaction)
        {
        case VMReaction::Shatter:
            // A frozen shell fractures into a ball of faceted splinters.
            // Give each fragment a different spin and ballistic trajectory.
            for(int I=0;I<17;++I)
            {
                const float U=Unit(T*(1+.085f*(I%4)));
                if(U>=1) continue;
                const V D=H.Ray(H.Phase+I*2.4);
                const float Rise=((I*7)%17-5)*.081f;
                const V Axis=D*FMath::Sqrt(1-Rise*Rise)+Z*Rise;
                const V Tip=H.At+R*(Axis*(.29+(.75+.11*(I%4))*Ease(U*1.5))-Z*(U*U*1.38));
                const float Width=Size*Fade(U,.61f);
                const V Spin=Axis+((Z^D)+Z*.42)*(.46*FMath::Sin(I+U*8));
                const V Joint=Tip-Spin*Width*(I%2?.29:.43);
                Shard(Joint,Tip,Width*.073f,Ink.Crust,White,Ink.Edge);
                Trail(Joint-Axis*Width*.32,Joint,0,Width*.022f,Ink.Crust,Ink.Hot);
                if(I%2) Shard(Joint+D*Width*.09,Tip+D*Width*.16,Width*.024f,Ink.Crust,Gold,Ink.Hot);
            }
            break;
        case VMReaction::Wildfire:
            // Droplets burst through a crown of green fire. The narrow
            // orange tongue curls away as the heavier poison falls back.
            for(int I=0;I<10;++I)
            {
                const float U=Unit(T*1.22f-(I%3)*.081f);
                if(U<=0 || U>=1) continue;
                const V D=H.Ray(H.Phase+I*UE_TWO_PI/10);
                const V Side=Z^D;
                const float Height=Size*(.74f+.16f*(I%4))*Ease(U*7)*Fade(U,.32f);
                const V Base=H.At+R*(D*(.28+.45*Ease(U*4))-Z*.25);
                const V Bend=Base+Height*(Z*.44+D*.22+Side*.14);
                const V Top=Base+Height*(Z+D*.25+Side*(.19*FMath::Sin(U*9+I)));
                const V Lift=View*Height*.044;
                Trail(Base,Bend,Height*.16f,Height*.126f,Ink.Crust,Ink.Edge);
                Trail(Bend,Top,Height*.126f,0,Ink.Edge,Gold);
                Trail(Base+Lift,Bend+Lift,Height*.064f,Height*.057f,Poison.Edge,Poison.Hot);
                Trail(Bend+Lift,Top+Lift-Side*Height*.18,Height*.057f,0,Poison.Hot,Ink.Hot);
                const V Drop=Base+R*(D*(U*.67)+Z*(U*(3.4-3.9*U)));
                Puff(Drop,Height*.077f,Poison.Crust,Poison.Edge,true);
            }
            break;
        case VMReaction::Conduction:
        {
            // An electric circuit jumps between five golden nodes at
            // alternating depths. Each channel bends smoothly over time.
            auto Node=[&](int I){
                const double A=H.Phase+I*UE_TWO_PI/5+T*.65;
                return H.At+R*(Right*FMath::Cos(A)+Up*FMath::Sin(A)+View*(.15+.43*FMath::Sin(2*A)))
                    *(.43+.46*Ease(T*4));
            };
            for(int I=0;I<5;++I)
            {
                const V A=Node(I),B=Node(I+1),Side=(View^(B-A)).GetSafeNormal();
                V P=A;
                for(int J=1;J<=7;++J)
                {
                    const double U=J/7.;
                    const V Q=FMath::Lerp(A,B,U)+Side*R*FMath::Sin(U*UE_PI)*
                        ((J%2?.17:-.11)+.07*FMath::Sin(I*7+J+T*16));
                    Filament(P,Q,Size*.032f,Ink.Edge,Ink.Hot);
                    if(J==3)
                    {
                        const V Branch=Q+Side*(.27*R)+(Q-A)*.48;
                        Trail(Q,Branch,Size*.023f,0,Gold,Ink.Hot);
                    }
                    P=Q;
                }
                Shard(A-Z*Size*.14,A+Z*Size*.14,Size*.061f,Ink.Crust,White,Gold);
                Shard(A-Right*Size*.10,A+Right*Size*.10,Size*.033f,Ink.Crust,Gold,White);
            }
            break;
        }
        case VMReaction::Collapse:
            // Three tilted streams fold toward a dark, open eye. Carry
            // bright fragments down the spiral toward its retreating rim.
            for(int I=0;I<3;++I)
            {
                auto Arm=[&](double U){
                    const double A=H.Phase+I*UE_TWO_PI/3+U*3.22+T*3.6;
                    const double Radius=R*(1.26-.96*U)*(1-.48*T);
                    return H.At+Radius*(Right*FMath::Cos(A)+Up*FMath::Sin(A)+View*(.21+.54*FMath::Cos(A*2+I)));
                };
                V P=Arm(0);
                for(int J=1;J<=14;++J)
                {
                    const V Q=Arm(J/14.);
                    const float W=Size*(.014f+.053f*FMath::Sin(UE_PI*(J-.5f)/14));
                    Trail(P,Q,W,W,Ink.Crust,Ink.Edge);
                    Trail(P+View*W*.64,Q+View*W*.64,W*.35f,W*.28f,Ink.Edge,Ink.Hot);
                    P=Q;
                }
                for(int J=0;J<2;++J)
                {
                    const double U=.07+T*.54+J*.24;
                    Shard(Arm(U),Arm(U+.13),Size*.048f,Ink.Edge,White,Ink.Hot);
                }
            }
            break;
        case VMReaction::Steam:
            // The hot and cold fronts cross, leaving curls of vapor
            // above the leading edge. The rings open up as they cool.
            for(int Side:{-1,1})
            {
                const auto& Front=Side>0?Ice:Ink;
                const float Radius=R*(.32f+.88f*Ease(T*1.71f));
                auto Rim=[&](int I){
                    const double A=H.Phase+I*UE_TWO_PI/28+T*Side;
                    return H.At+Radius*(H.Ray(A)+Z*(Side*(.32*FMath::Sin(A)+.19*T)));
                };
                for(int I=0;I<28;++I)
                {
                    if(I%7==0) continue;
                    const V A=Rim(I),B=Rim(I+1);
                    const float W=.009f*Size*(I%7);
                    Trail(A,B,W,W*.88f,Front.Edge,Front.Hot);
                    if(I%7!=5) continue;
                    const V Vapor=A+Size*Z*(.17+.56*T);
                    Puff(Vapor,Size*.093f,Front.Edge,Ice.Hot);
                    Puff(Vapor+Size*(Z*.17+H.Ray(I+T*5)*.13),Size*.066f,Ice.Edge,White);
                }
            }
            break;
        case VMReaction::Stasis:
            // Ice shoots follow the floor up slopes and grip the edge of
            // raised cover. The barbs curl in to close around the target.
            for(int I=0;I<8;++I)
            {
                const V D=H.Ray(H.Phase+I*UE_PI/4);
                const V Side=Z^D;
                const float Reach=Size*Ease(T*6-.32f*(I%3));
                const float Height=Reach*(.62f+.29f*(I%2));
                V Base=H.Foot+D*R*.74;
                if(Level.Solids.IsValidIndex(H.Perch)) Base=Level.Solids[H.Perch].GetClosestPointTo(Base);
                else Base.Z=Level.Floor(Base);
                const V Joint=Base+Height*(D*.15+Z*.48+Side*.08);
                const V Tip=Joint+Height*(Z*.57-D*Ease(T*3)*.48+Side*.11);
                Shard(Base,Joint,Reach*.106f,Poison.Crust,Poison.Hot,Poison.Edge);
                Shard(Joint,Tip,Reach*.082f,Ink.Crust,Ink.Hot,Ink.Edge);
                Shard(Joint,Joint+Reach*(Side*.31+Z*.24),Reach*.06f,Poison.Crust,Ink.Hot,Mint);
                Trail(Base+View*Reach*.042,Joint+View*Reach*.042,Reach*.018f,Reach*.026f,Mint,White);
                Puff(Joint,Reach*.061f,Poison.Crust,Mint);
            }
            break;
        }
    }

    // Contact moves frame the crosshair. Self casts use a wider, low ring
    // around the pilot's legs. Each style has a different profile even with
    // no motion, and the insides stay hollow so the target remains visible.
    void Follow()
    {
        const auto& Move=VMFollow::Info(H.Follow);
        const auto RGB=Move.Color;
        const auto Base=FLinearColor::FromSRGBColor(C(RGB>>16,RGB>>8,RGB,255));
        C Hue=Base.ToFColor(false),Edge=(Base*Base*.24f).ToFColor(false);
        Hue.A=114;
        Edge.A=9;
        const float Size=R*Fade(H.Age/H.Life,.45f);
        const float Open=Ease(T*3.7f);
        const bool Ring=!H.Foe;
        const V Axis=Ring?V::UpVector:View;
        const V Hub=Ring?H.At:H.At+Axis*(R*.23);
        auto Ray=[&](double A){return Ring?H.Ray(A):Right*FMath::Cos(A)+Up*FMath::Sin(A);};
        // The smaller forward inset makes the bevel readable from above
        // without painting a second opaque layer over the player's aim.
        auto Bevel=[&](V A,V B,float Width)
        {
            Shard(A,B,Width,Edge,White,Hue);
            const V Offset=(Viewer-A).GetSafeNormal()*(Width*.24);
            Trail(A+Offset,B+Offset,Width*.31f,0,Hue,White);
        };
        switch(Move.Style)
        {
        case VMFollow::Impact:
            // A sharp comic impact, with bright radial seams and a broken
            // inner edge. Squash along one axis to vary the angle of attack.
            for(int I=0;I<12;++I)
            {
                const double A=H.Phase+I*UE_PI/6;
                const double Span=.49+.27*Open+.12*FMath::Cos(A*2);
                const V Root=Hub+R*(Ray(A)*Span+Axis*(.22*FMath::Sin(A*3)));
                const V Tip=Root+Size*(Ray(A+.09)*(I%2?.30:.67)+Axis*.24);
                Bevel(Root,Tip,Size*(I%2?.064f:.121f));
                const V Notch=Hub+Ray(A+UE_PI/12)*(R*(Span-.15));
                Trail(Notch,Root,Size*.007f,Size*.045f,Edge,Hue);
                const V Chip=Tip+R*(Ray(A-.07)*T*.55-Axis*T*T);
                Shard(Chip,Chip+Ray(A-.21)*Size*.22,Size*.048f,Soot,White,Hue);
            }
            break;
        case VMFollow::Wave:
            // Paired chevrons expand in sequence with short speed lines.
            for(int I=0;I<7;++I)
            {
                const double A=H.Phase+I*UE_TWO_PI/7;
                const V D=Ray(A);
                const V Side=Axis^D;
                for(int J=0;J<2;++J)
                {
                    const float U=Ease(T*2.7f-.18f*J);
                    const V Nose=Hub+R*(D*(.56+.50*U-J*.20)+Axis*(J*.12+.07*FMath::Sin(3*A+T*5)));
                    for(int Sign:{-1,1})
                    {
                        const V Tail=Nose+Size*(Side*(Sign*.26)-D*.17-Axis*.07);
                        Trail(Tail,Nose,0,Size*.062f,Edge,Hue);
                        Trail(Tail+Axis*Size*.02,Nose+Axis*Size*.02,0,Size*.019f,Hue,White);
                    }
                }
                const V Peak=Hub+Ray(A+.42)*R*(.63+.56*Ease(T*2));
                Bevel(Peak-D*Size*.38,Peak,Size*.035f);
            }
            break;
        case VMFollow::Chain:
            // Forked bolts race over four terminals at alternating depths.
            for(int I=0;I<4;++I)
            {
                const double A=H.Phase+I*UE_HALF_PI+T*.44;
                const V Root=Hub+Ray(A)*R*(.54+.29*Open);
                V P=Root;
                for(int J=1;J<=8;++J)
                {
                    const double U=J/8.;
                    const V Radial=Ray(A+U*UE_HALF_PI);
                    const double Offset=(J%2?.15:-.10)+.065*FMath::Cos(T*13+J+I);
                    const V Q=Hub+R*(Radial*(.54+.29*Open+Offset*FMath::Sin(U*UE_PI))
                        +Axis*(.18*FMath::Sin(U*UE_TWO_PI)));
                    const V Lift=(Viewer-P).GetSafeNormal()*Size*.021;
                    Trail(P,Q,Size*.042f,Size*.031f,Edge,Hue);
                    Trail(P+Lift,Q+Lift,Size*.017f,Size*.011f,Hue,White);
                    if(J==3 || J==5) Trail(Q,Q+Radial*Size*.30+(Q-P)*.8,Size*.028f,0,Hue,White);
                    P=Q;
                }
                Bevel(Root-Ray(A)*Size*.15,Root+Ray(A)*Size*.18,Size*.088f);
            }
            break;
        case VMFollow::Vortex:
            // Two opposing spirals passing in front of and behind the prey.
            for(int I=0;I<2;++I)
            {
                auto Arm=[&](double U)
                {
                    const double A=H.Phase+I*UE_PI+U*4.9+T*4.35;
                    return Hub+R*(Ray(A)*(1.31-.82*U-.15*T)+Axis*(.41*FMath::Cos(A+I*2.)));
                };
                V P=Arm(0);
                for(int J=1;J<=18;++J)
                {
                    const V Q=Arm(J/18.);
                    const float Width=Size*.095f*FMath::Sin(UE_PI*(J-.5f)/18);
                    Trail(P,Q,Width,Width,Edge,Hue);
                    Trail(P+Axis*Width*.4,Q+Axis*Width*.4,Width*.24f,Width*.15f,Hue,White);
                    P=Q;
                }
                for(int J=0;J<3;++J)
                {
                    const double U=.02+J*.21+T*.36;
                    Bevel(Arm(U)-Axis*Size*.14,Arm(U+.114)-Axis*Size*.14,Size*.07f);
                }
            }
            break;
        case VMFollow::Frost:
            // A split snowflake growing six branches with cut-glass barbs.
            for(int I=0;I<6;++I)
            {
                const double A=H.Phase+I*UE_PI/3+T*.4;
                const V D=Ray(A),Side=Axis^D;
                const V Foot=Hub+D*(R*(.45+.14*Open));
                const V Stem=Size*Open*(D*.55+Axis*.17);
                Bevel(Foot,Foot+Stem,Size*.089f);
                for(int J:{-1,1})
                {
                    Bevel(Foot+Stem*.36,Foot+Stem*.68+Side*Size*(J*.23),Size*.06f);
                    Shard(Foot+Stem*.68,Foot+Stem*.93+Side*Size*(J*.13),Size*.035f,Edge,White,Hue);
                }
                Bevel(Foot+Side*Size*.31,Foot+Side*Size*.42+Stem*.34,Size*.042f);
            }
            break;
        case VMFollow::Flame:
            // Split tongues of flame wick upward into flying cinders.
            // Let the operator's hue carry through to toxic variants too.
            for(int I=0;I<10;++I)
            {
                const double A=H.Phase+I*UE_TWO_PI/10+T*.51;
                const V D=Ray(A),Side=Axis^D;
                const V Foot=Hub+R*(D*(.51+.24*Open)-Axis*.09);
                const float Height=Size*(Ring?.76f:1.f)*(.42f+.10f*(I%3))*Ease(T*6);
                const V Bend=Foot+Height*(D*.40+Axis*.12+Side*.16);
                const V Tip=Foot+Height*(D*.72+Axis*.51+Side*(.25*FMath::Sin(6*T+I)));
                const V Lift=(Viewer-Foot).GetSafeNormal()*Height*.06;
                Trail(Foot,Bend,Height*.15f,Height*.18f,Edge,Hue);
                Trail(Bend,Tip,Height*.18f,0,Hue,White);
                Trail(Foot+Lift,Bend+Lift,Height*.10f,Height*.08f,Hue,White);
                Trail(Bend+Lift,Tip+Lift-Side*Height*.23,Height*.08f,0,White,Hue);
                Shard(Foot,Bend-Side*Height*.40,Height*.12f,Edge,White,Hue);
                const V Ember=Tip+Height*(D*T*.45+Axis*(T*.8-.1));
                Shard(Ember,Ember+Height*(D*.11+Axis*.19),Height*.058f,Edge,Hue,White);
            }
            break;
        case VMFollow::Heal:
            // Small rising crests with pairs of opening leaves beneath.
            for(int I=0;I<6;++I)
            {
                const V D=Ray(H.Phase+I*UE_PI/3+T*.58);
                const V Foot=Hub+R*(D*(.57+.26*Open)+Axis*(.058*FMath::Sin(T*5+I)));
                const V P=Foot+Size*(Axis*(.09+.13*T)+(Ring?V::UpVector:D)*.09);
                const V Face=(Viewer-P).GetSafeNormal();
                const V X=(V::UpVector^Face).GetSafeNormal(UE_SMALL_NUMBER,Right);
                const V Y=Face^X;
                const float Reach=Size*(I%2?.098f:.129f);
                for(int Sign:{-1,1})
                {
                    const V Corner=P+X*(Reach*.8*Sign)+Y*(Reach*.55);
                    Trail(P-Y*Reach,Corner,Reach*.12f,Reach*.32f,Hue,White);
                    Trail(Corner,P+Y*Reach,Reach*.32f,Reach*.22f,White,Hue);
                }
                for(int Side:{-1,1})
                {
                    const V Tip=P+Size*(X*(Side*.183)-Y*.08-Face*.03);
                    Bevel(P-Y*Size*.25,Tip,Size*.049f);
                }
            }
            break;
        case VMFollow::Shield:
            // Six hollow honeycomb plates rise and pivot into place.
            for(int I=0;I<6;++I)
            {
                const V D=Ray(H.Phase+I*UE_PI/3+T*.31);
                const V Side=Axis^D;
                const V Plate=Hub+R*(D*(.78+.16*Open)+Axis*(Open*.15-.05));
                const float Width=Size*.24f*Ease(T*7);
                auto Corner=[&](int J)
                {
                    const double A=J*UE_PI/3;
                    return Plate+Width*(Side*FMath::Sin(A)+(Axis+D*(1-Open))*FMath::Cos(A));
                };
                for(int J=0;J<6;++J)
                {
                    const V A=Corner(J),B=Corner(J+1);
                    const V Lift=(Viewer-A).GetSafeNormal()*Width*.074;
                    Trail(A,B,Width*.102f,Width*.102f,Edge,Hue);
                    Trail(A+Lift,B+Lift,Width*.043f,Width*.043f,Hue,White);
                }
                for(int SideId:{-1,1}) Shard(Plate+Side*Width*.54*SideId,Plate-Axis*Width*.35,Width*.127f,Edge,White,Hue);
            }
            break;
        }
    }

    // A follow-up still costs one slot in the four-player burst pool. Shape
    // identifies the effect, travel direction distinguishes the two branches
    // and only a fully ranked path gets a second beat of gold sparks.
    void Evolution(const VMEvolution::FInfo& Spec)
    {
        const bool Strike=H.Evolution==1, Ring=!H.Foe;
        const uint32 RGB=Spec.Color;
        const auto Linear=FLinearColor::FromSRGBColor(C(RGB>>16,RGB>>8,RGB,255));
        C Hue=Linear.ToFColor(false),Edge=(Linear*Linear*.18f).ToFColor(false);
        Hue.A=106;
        Edge.A=6;
        // At dash distance a full-sized cross can cover a second target.
        // Scale each motif separately so the circle still frames the sight.
        const float Motif=H.LocalDash?(Spec.Style==VMFollow::Heal?.32f:.56f):1.f;
        const float Size=R*Fade(H.Age/H.Life,.44f)*Motif;
        const double Snap=Ease(T*4),Travel=Ease(T*1.55f);
        const double Phase=H.Phase+(Strike?1:-1)*(.25*Snap+.22*T);
        const double Spread=Strike?.48+.29*Snap+.23*Travel:1.14-.31*Snap-.14*Travel;
        // Keep a clear hole around the hit. On self casts use the ground
        // plane, with a shallower relief so crouched shots remain visible.
        const V Axis=Ring?V::UpVector:View;
        const V Hub=H.At+(Ring?V::ZeroVector:View*(R*.19));
        const V Lift=Axis*(Ring?.50:1.);
        auto Ray=[&](double A){return Ring?H.Ray(A):Right*FMath::Cos(A)+Up*FMath::Sin(A);};
        auto Point=[&](double A,double Radius,double Height=0.)
        {
            return Hub+R*(Ray(A)*Radius+Lift*Height);
        };
        auto Ribbon=[&](V A,V B,float Start,float End)
        {
            Trail(A,B,Size*Start,Size*End,Edge,Hue);
            const V Offset=(Viewer-A).GetSafeNormal()*(Size*.012);
            Trail(A+Offset,B+Offset,Size*Start*.34f,Size*End*.34f,Hue,White);
        };
        auto Facet=[&](V A,V B,float Width)
        {
            Shard(A,B,Size*Width,Edge,White,Hue);
            const V Offset=(Viewer-A).GetSafeNormal()*(Size*.014);
            Trail(A+Offset,B+Offset,Size*Width*.39f,0,Hue,White);
        };

        switch(Spec.Style)
        {
        case VMFollow::Impact:
            if(Strike)
            {
                // Chisels rise under the blow. Small splinters break away
                // from alternate teeth and tumble down past the rim.
                for(int I=0;I<8;++I)
                {
                    const double A=Phase+I*UE_PI/4;
                    const V D=Ray(A),Side=Axis^D;
                    const V Root=Point(A,Spread-.13,.06*(I%2));
                    const V Head=Root+Size*(D*(I%2?.39:.72)+Lift*.25);
                    Facet(Root,Head,I%2?.107f:.155f);
                    Ribbon(Point(A-.34,Spread-.09),Root+D*Size*.18,0,.056f);
                    const V Chip=Head+R*(Side*(.11+T*.16)+Lift*(.12-T*T*.29));
                    Facet(Chip,Chip+Size*(D*.14-Side*.08),.046f);
                }
            }
            else
            {
                // Four curved jaws scissor inward, their tips lagging.
                for(int I=0;I<4;++I)
                {
                    const double A=Phase+I*UE_HALF_PI;
                    V P=Point(A,Spread+.48);
                    for(int J=1;J<=7;++J)
                    {
                        const double U=J/7.;
                        const V Q=Point(A+U*1.39,Spread+.48-U*.70,.28*U*U);
                        Ribbon(P,Q,.136f-.017f*J,.119f-.017f*J);
                        if(J==3) Facet(P,Q+Ray(A+U*1.39)*Size*.25,.071f);
                        P=Q;
                    }
                }
            }
            break;

        case VMFollow::Wave:
            if(Strike)
            {
                // Speed feathers fold back as the four crests accelerate.
                for(int I=0;I<4;++I)
                {
                    const double A=Phase+I*UE_HALF_PI;
                    for(int Sign:{-1,1}) for(int J=0;J<3;++J)
                    {
                        const double Span=Spread+.34-.15*J;
                        const V Tip=Point(A,Span,.30-J*.08);
                        const V Tail=Point(A+Sign*(.56-.065*J),Span-.12-.15*Travel);
                        Facet(Tail,Tip,.097f-.018f*J);
                    }
                }
            }
            else
            {
                // Rolling breakers curl into the protected center.
                for(int I=0;I<6;++I)
                {
                    const double A=Phase+I*UE_PI/3;
                    V P=Point(A,Spread+.25);
                    for(int J=1;J<=4;++J)
                    {
                        const double U=J*.25;
                        const V Q=Point(A+U,Spread+.25-.20*U,.38*U*U);
                        Ribbon(P,Q,(J-1)*.024f,J*.024f);
                        P=Q;
                    }
                    Facet(P,Point(A+1.23,Spread-.16,.18),.103f);
                }
            }
            break;

        case VMFollow::Chain:
            for(int I=0;I<6;++I)
            {
                const double A=Phase+I*UE_PI/3;
                V P=Point(A,Spread-.22);
                if(Strike)
                {
                    // The forks snap sideways while their roots hold still.
                    for(int J=1;J<=4;++J)
                    {
                        const double Zig=(J%2?.118:-.097)+.052*FMath::Sin(T*18+I+J);
                        const V Q=Point(A+Zig,Spread-.22+.18*J,.08*J);
                        Ribbon(P,Q,.066f-.006f*J,.055f-.008f*J);
                        if(J==2) Ribbon(P,Point(A+.40,Spread+.12,.18),.042f,0);
                        P=Q;
                    }
                    Shard(P,P+Ray(A)*Size*.16,Size*.054f,Hue,White,Edge);
                }
                else
                {
                    // Braided diamond links pass through a charged node.
                    const V Next=Point(A+UE_PI/3,Spread-.22);
                    for(int Sign:{-1,1})
                    {
                        const V Mid=Point(A+UE_PI/6,Spread-.04+Sign*.11,.18+Sign*.16);
                        Ribbon(P,Mid,.027f,.055f);
                        Ribbon(Mid,Next,.055f,.027f);
                    }
                    Facet(P,Point(A,Spread+.21,.21),.087f);
                }
            }
            break;

        case VMFollow::Vortex:
            // The first branch ejects three hooked wakes. The other branch
            // winds two counter-rotating ribbons through one another.
            for(int I=0;I<(Strike?3:2);++I)
            {
                auto Spiral=[&](double U)
                {
                    const double A=Strike?Phase+I*UE_TWO_PI/3+T*3+U*2.45:
                        Phase+I*UE_PI+(I?1:-1)*(U*5.96-T*3);
                    const double Depth=.31*FMath::Sin(U*UE_TWO_PI+I*UE_PI);
                    return Point(A,Strike?Spread+.49-.67*U:Spread+.10+Depth*.58,.22+Depth);
                };
                V P=Spiral(0);
                const int Segments=Strike?10:15;
                for(int J=1;J<=Segments;++J)
                {
                    const V Q=Spiral(double(J)/Segments);
                    const float W=.097f*FMath::Sin(UE_PI*(J-.5f)/Segments);
                    Ribbon(P,Q,W,W);
                    P=Q;
                }
                Facet(Spiral(.46)+Lift*Size*.09,Spiral(.64)+Lift*Size*.11,.077f);
            }
            break;
        case VMFollow::Frost:
            for(int I=0;I<6;++I)
            {
                const double A=Phase+I*UE_PI/3;
                const V D=Ray(A),Side=Axis^D;
                const V Stem=Point(A,Spread-.14);
                if(Strike)
                {
                    // A sword of ice splits into two jagged barbs.
                    const V Tip=Stem+Size*(D*(.45+.31*Snap)+Lift*.21);
                    Facet(Stem,Tip,.119f);
                    for(int Sign:{-1,1})
                    {
                        const V Joint=FMath::Lerp(Stem,Tip,Sign<0?.26:.47);
                        Facet(Joint,Joint+Size*(Side*(Sign*.20)+D*.26+Lift*.15),.064f);
                    }
                }
                else
                {
                    // Close a lattice of split crystals around the target.
                    const V Peak=Point(A,Spread+.27,.26);
                    Ribbon(Stem,Point(A+UE_PI/3,Spread-.14),.029f,.029f);
                    Facet(Stem,Peak,.091f);
                    for(int Sign:{-1,1})
                    {
                        const V Joint=Point(A+Sign*.34,Spread+.13,.08);
                        Shard(Stem,Joint,Size*.064f,Edge,Hue,White);
                        Ribbon(Joint,Peak,.034f,0);
                    }
                }
            }
            break;

        case VMFollow::Flame:
            if(Strike)
            {
                // Hot licks split off the main plume behind a flying ember.
                for(int I=0;I<8;++I)
                {
                    const double A=Phase+I*UE_PI/4;
                    const double Flicker=.14*FMath::Sin(I+9*T);
                    const V Base=Point(A,Spread-.16);
                    const V Bend=Point(A+.14,Spread+.11,.21);
                    const V Tip=Point(A+Flicker,Spread+.43+Flicker,.41);
                    Ribbon(Base,Bend,.069f,.136f);
                    Ribbon(Bend,Tip,.136f,0);
                    Facet(Base,Point(A-.18,Spread+.19,.32),.067f);
                    Shard(Tip,Tip+Size*(Lift*.12+Ray(A)*.13),Size*.041f,Edge,Hue,White);
                }
            }
            else
            {
                for(int I=0;I<4;++I)
                {
                    const double A=Phase+I*UE_HALF_PI;
                    V P=Point(A,Spread);
                    for(int J=1;J<=7;++J)
                    {
                        const double U=J/7.,Bend=FMath::Sin(U*6+T*5);
                        const V Q=Point(A+1.46*U,Spread+.21*U+.12*Bend,.37*U);
                        Ribbon(P,Q,.126f-.016f*J,.112f-.016f*J);
                        P=Q;
                    }
                    Facet(P,Point(A+1.79,Spread+.14,.29),.044f);
                }
            }
            break;

        case VMFollow::Heal:
            for(int I=0;I<5;++I)
            {
                // The small white crests always face the observer. Wings
                // fan outward for a strike, leaves cup inward for support.
                const double A=Phase+I*UE_TWO_PI/5;
                const V D=Ray(A),Side=Axis^D;
                const V P=Point(A,Spread+.07,.10+.19*Travel);
                const V Face=(Viewer-P).GetSafeNormal();
                const V X=(V::UpVector^Face).GetSafeNormal(UE_SMALL_NUMBER,Right);
                const V Y=Face^X;
                for(int Sign:{-1,1})
                {
                    // A single tapered wing on each side frames the shield tip.
                    const V Corner=P+Size*(X*(Sign*.11)+Y*.09);
                    Ribbon(P-Y*Size*.136,Corner,.018f,.049f);
                    const V Out=Side*Sign;
                    const V Stem=P+Size*(D*(Strike?-.16:.26)+Out*.12-Lift*.12);
                    Facet(Stem,P+Size*(Out*.40+D*(Strike?.21:-.21)),.090f);
                    Shard(Stem,Stem+Size*(Out*.24-D*.07),Size*.059f,Edge,White,Hue);
                }
            }
            break;

        case VMFollow::Shield:
            if(Strike)
            {
                // Pointed battlements strike outward in five directions.
                for(int I=0;I<5;++I)
                {
                    const double A=Phase+I*UE_TWO_PI/5;
                    const V Front=Point(A,Spread+.34,.31);
                    const V Foot=Point(A,Spread-.17);
                    Facet(Foot,Front,.114f);
                    for(int Sign:{-1,1})
                    {
                        const V Outer=Point(A+Sign*.41,Spread+.19,.27);
                        const V Inner=Point(A+Sign*.32,Spread-.09,.04);
                        Ribbon(Foot,Inner,.025f,.038f);
                        Ribbon(Inner,Outer,.038f,.079f);
                        Ribbon(Outer,Front,.079f,.031f);
                    }
                }
            }
            else
            {
                // Twin folding screens lock into a low, six-sided dome.
                for(int I=0;I<6;++I)
                {
                    const double A=Phase+I*UE_PI/3;
                    const V Apex=Point(A,Spread-.14,.34);
                    const V Foot=Point(A,Spread+.13);
                    for(int Sign:{-1,1})
                    {
                        const V Joint=Point(A+Sign*UE_PI/6,Spread+.06,.10);
                        Ribbon(Foot,Joint,.063f,.026f);
                        Ribbon(Joint,Apex,.026f,.056f);
                        Shard(FMath::Lerp(Foot,Apex,.48),Joint,Size*.071f,Edge,White,Hue);
                    }
                }
            }
            break;
        }

        // A late set of four gilded points marks the final rank. At zero
        // motion they are already open and share the main silhouette.
        if(H.Rank==3)
        {
            const float Bloom=Ease((T-.07f)*6);
            const C Gold(255,136,11,144);
            for(int I=0;I<4;++I)
            {
                const double A=Phase+I*UE_HALF_PI+.38+(Strike?1:-1)*Travel*.63;
                const V D=Ray(A),Side=Axis^D;
                const V P=Point(A,Strike?1.08+.34*Bloom:1.34-.12*Bloom,.26);
                const V Arm=(Strike?D:Side)*(Size*Bloom*.19);
                const V Barb=(Strike?Side:D)*(Size*Bloom*.088);
                Shard(P-Arm,P+Arm,Size*Bloom*.053f,Gold,White,Gold);
                Shard(P-Barb,P+Barb,Size*Bloom*.034f,Gold,White,Gold);
            }
        }
    }

    void Draw()
    {
        if(H.Surge!=INDEX_NONE) Surge();
        Scar();
        if(Blast) Erupt();
        switch(H.Element)
        {
        case VM::Kinetic: Shatter(); break;
        case VM::Shock: Charge(); break;
        case VM::Heat: Fire(); break;
        case VM::Cold: Ice(); break;
        case VM::Toxic: Acid(); break;
        case VM::Void: Rift(); break;
        }
    }
};
}

struct FPool
{
    FBatch Batch;
    TArray<FHit> Rounds,Blasts,Combos,Reactions,Follows;
    TWeakObjectPtr<UPointLightComponent> Lamps[2];
    FRandomStream Variation{9647};

    // Only the newest two flashes can illuminate geometry, even when
    // multiple pellets hit the same wall. Blasts have priority over rounds.
    void Illuminate(AVMState* State,int32 Index,const FHit& H,float Size,float Power)
    {
        auto& Lamp=Lamps[Index];
        if(!Lamp.IsValid())
        {
            auto* Owner=State->Arena.Get();
            if(!Owner) return;
            auto* Light=NewObject<UPointLightComponent>(Owner);
            Light->SetupAttachment(Owner->GetRootComponent());
            Light->SetMobility(EComponentMobility::Movable);
            Light->SetCastShadows(false);
            Light->SetUseInverseSquaredFalloff(false);
            Light->SetLightFalloffExponent(2.1f);
            Light->RegisterComponent();
            Lamp=Light;
        }
        const C Color=Pigment(H).Edge;
        Lamp->SetWorldLocation(H.At+H.N*Size*.47);
        Lamp->SetLightColor(FLinearColor(Color.R/255.f,Color.G/255.f,Color.B/255.f,1.f));
        Lamp->SetAttenuationRadius(Size*(H.Radius>0?2.8f:2.35f));
        Lamp->SetIntensity(Power*(H.Radius>0?18.f:13.f));
        Lamp->SetVisibility(true);
    }
};

void Spawn(AVMState* State,V Point,V Normal,int32 Element,float Radius,bool Foe)
{
    if(!IsValid(State) || State->GetNetMode()==NM_DedicatedServer ||
        Element<0 || Element>=int32(UE_ARRAY_COUNT(Palette)) || Radius<0) return;
    if(!State->ImpactPool) State->ImpactPool=MakeShared<FPool>();
    auto& Pool=*State->ImpactPool;
    const bool Blast=Radius>0;
    auto& List=Blast?Pool.Blasts:Pool.Rounds;
    const int32 Limit=Blast?MaxBlasts:MaxRounds;
    if(List.Num()>=Limit) List.RemoveAt(0,1,EAllowShrinking::No);
    auto& H=List.AddDefaulted_GetRef();
    H.Element=Element;
    H.At=Point;
    H.Foot=Point;
    H.N=Normal.GetSafeNormal(UE_SMALL_NUMBER,V::UpVector);
    H.Radius=Radius;
    H.Foe=Foe;
    H.Age=0;
    H.Life=Blast?1.55f:Foe?.57f:1.08f;
    H.Phase=Pool.Variation.FRandRange(0.f,UE_TWO_PI);
    H.Surface=false;
    if(!Foe)
    {
        FHitResult Hit;
        const FCollisionObjectQueryParams Scenery(ECC_WorldStatic);
        if(State->GetWorld()->LineTraceSingleByObjectType(Hit,Point+H.N*2,Point-H.N*(Blast?18.:8.),Scenery))
        {
            H.Foot=Hit.ImpactPoint;
            H.N=Hit.ImpactNormal;
            H.Surface=true;
        }
    }
    H.N.FindBestAxisVectors(H.X,H.Y);
    H.Y=H.N^H.X;
}

static FHit& Enqueue(FPool& Pool,TArray<FHit>& Queue,int32 Limit,V At,const FBurstStyle& Style)
{
    if(Queue.Num()>=Limit) Queue.RemoveAt(0,1,EAllowShrinking::No);
    auto& H=Queue.AddDefaulted_GetRef();
    H.Element=Style.Element;
    H.At=H.Foot=At;
    H.N=V::UpVector;
    H.X=V::ForwardVector;
    H.Y=V::RightVector;
    H.Radius=Style.Reach;
    H.Life=Style.Life;
    H.Age=0;
    H.Phase=Pool.Variation.FRandRange(0.f,UE_TWO_PI);
    H.Foe=true;
    H.Surface=false;
    return H;
}

void Combo(AVMState* State,int32 Pair,V At)
{
    if(!IsValid(State) || State->GetNetMode()==NM_DedicatedServer ||
       Pair<0 || Pair>=int32(UE_ARRAY_COUNT(Styles)) || At.ContainsNaN()) return;
    if(!State->ImpactPool) State->ImpactPool=MakeShared<FPool>();
    auto& Pool=*State->ImpactPool;
    // Preserve a finisher for each squad member even if the same action
    // generates several ordinary Surge blasts and gun impacts.
    const auto& Style=Styles[Pair];
    if(Style.Ground) At.Z=State->Level.Floor(At)+6;
    Enqueue(Pool,Pool.Combos,MaxCombos,At,Style).Pair=Pair;
}

int32 Active(AVMState* State)
{
    if(!State || !State->ImpactPool) return 0;
    auto& Pool=*State->ImpactPool;
    return Pool.Rounds.Num()+Pool.Blasts.Num()+Pool.Combos.Num()+Pool.Reactions.Num()+Pool.Follows.Num();
}

int32 Quads(AVMState* State)
{
    return State && State->ImpactPool?State->ImpactPool->Batch.Count:0;
}

void Tick(AVMState* State,float Dt)
{
    if(!State || State->GetNetMode()==NM_DedicatedServer) return;
    const bool Marked=State->Run.Stage==VM::Fight && State->Foes.ContainsByPredicate(
        [](const FVMFoe& F){return F.HP>0 && F.ElementMarks!=0;});
    // Status effects can outlive any projectile, or be set by a tactical
    // without a projectile. Flush once more when the last mark disappears.
    if(!Marked && !Active(State) && !Quads(State)) return;
    if(!State->ImpactPool) State->ImpactPool=MakeShared<FPool>();
    auto* Pilot=Cast<AVMPilot>(UGameplayStatics::GetPlayerPawn(State,0));
    if(Pilot && State->GetNetMode()==NM_Standalone && Pilot->Screen!=VM::None) return;
    auto& Pool=*State->ImpactPool;
    int32 Lights=0;
    const V Eye=Pilot?Pilot->Origin():V::ZeroVector;
    const float Motion=Pilot?Unit(Pilot->Shake):1.f;
    Pool.Batch.Begin();
    auto Advance=[&](TArray<FHit>& Hits)
    {
        for(int32 I=Hits.Num()-1;I>=0;--I)
        {
            FHit& H=Hits[I];
            H.Age+=Dt;
            if(H.Age>=H.Life)
            {
                Hits.RemoveAt(I,1,EAllowShrinking::No);
                continue;
            }
            if(!Pilot || Pool.Batch.Count>=MaxCards) continue;
            // A dash travels farther than its ring in 0.18 s. Carry the
            // pilot's own cue along while preserving the takeoff point for allies.
            if(H.LocalDash) H.At=Eye-V(0,0,84);
            const float Distance=float(V::Dist(H.At,Eye));
            const bool Blast=H.Radius>0;
            if(Distance<(Blast?60.f:8.f) || Distance>8000) continue;
            if(H.Follow!=INDEX_NONE)
            {
                const float Span=H.Foe?FMath::Min(H.Radius,Distance*(H.Evolution?.215f:.255f)):H.Radius;
                FPainter Paint(Pool.Batch,H,Eye,Span*FMath::Lerp(.84f,1.f,Motion),Motion);
                if(H.Evolution) Paint.Evolution(VMEvolution::Info(H.Follow,H.Evolution,H.Rank));
                else Paint.Follow();
                continue;
            }
            // Keep the shape legible across a long firing lane. Limit the
            // angular size close to the barrel so sights stay readable.
            const float Scale=Blast?FMath::Clamp(H.Radius*.45f,74.f,245.f):
                FMath::Clamp(Distance*.044f,H.Foe?56.f:62.f,118.f);
            const float Size=H.Reaction!=INDEX_NONE?FMath::Min(H.Radius,Distance*.218f)*FMath::Lerp(.74f,1.f,Motion):
                H.Pair==INDEX_NONE?FMath::Min(Scale,Distance*(Blast?.255f:.116f)):
                Styles[H.Pair].Ground?H.Radius:FMath::Min(H.Radius,Distance*.228f);
            // Several pellets can strike the same spot in one frame. Also
            // avoid filling the sight with a stack of full-size beam hits.
            bool Covered=false;
            for(int32 J=I+1;J<Hits.Num();++J)
            {
                const auto& Newer=Hits[J];
                if(Newer.Element!=H.Element || Newer.Foe!=H.Foe || Newer.Surge!=H.Surge ||
                   Newer.Pair!=H.Pair || Newer.Reaction!=H.Reaction) continue;
                const double Separation=Size*(Blast?.24:.31);
                if(V::DistSquared(Newer.At,H.At)<Separation*Separation) {Covered=true;break;}
            }
            if(Covered) continue;
            if(H.Reaction!=INDEX_NONE)
            {
                // The initial shot or spell already supplied its own flash.
                FPainter(Pool.Batch,H,Eye,Size,Motion).Reaction(State->Level);
                continue;
            }
            if(H.Pair!=INDEX_NONE)
            {
                // Let the original two Surges supply all the light, including
                // at reduced motion. The combo adds no camera flash.
                FPainter(Pool.Batch,H,Eye,Size,Motion).Combo(State->Level);
                continue;
            }
            // Reduce excursion near the camera and retain the characteristic
            // silhouette at zero motion. Turn off all point flashes at zero.
            const float FadeOut=Fade(H.Age/H.Life,.56f);
            // Retain individual Surge trails, but shrink their opaque cores
            // underneath a matching finisher. Keep other simultaneous powers.
            const bool UnderCombo=H.Surge>=0 && Pool.Combos.ContainsByPredicate([&](const FHit& Burst){
                return Burst.Pair==H.Surge/2 && V::DistSquared(Burst.At,H.At)<FMath::Square(380.);
            });
            const float R=Size*FMath::Lerp(.63f*FadeOut,1.f,Motion)*(UnderCombo?.54f:1.f);
            FPainter(Pool.Batch,H,Eye,R,Motion).Draw();
            const float Flash=Fade(H.Age/(Blast?.42f:.19f),.018f)*Motion;
            if(Lights<2 && Flash>.01f)
                Pool.Illuminate(State,Lights++,H,Size,Flash);
        }
    };
    Advance(Pool.Follows);
    Advance(Pool.Combos);
    Advance(Pool.Reactions);
    Advance(Pool.Blasts);
    Advance(Pool.Rounds);
    if(Marked && Pilot)
    {
        const float Time=State->GetWorld()->GetTimeSeconds();
        for(int32 I=0;I<State->Foes.Num() && Pool.Batch.Count<MaxCards-64;++I)
        {
            const FVMFoe& F=State->Foes[I];
            if(!F.ElementMarks || F.HP<=0 || !State->Puppets.IsValidIndex(I)) continue;
            const auto& Puppet=State->Puppets[I];
            if(!Puppet.Actor.IsValid()) continue;
            FHit H{};
            H.At=Puppet.Model.Core();
            const float Distance=float(V::Dist(H.At,Eye));
            if(Distance<40 || Distance>5500) continue;
            H.N=V::UpVector;
            H.X=V::ForwardVector;
            H.Y=V::RightVector;
            H.Life=1;
            H.Phase=I*2.4f;
            const float R=FMath::Min((F.Type==1?64.f:F.Type==2?48.f:42.f)*F.Size(),Distance*.23f);
            auto DrawMark=[&](int32 Element)
            {
                H.Element=Element;
                FPainter(Pool.Batch,H,Eye,R,Motion).Status(Time);
            };
            if(F.ElementMarks&3) DrawMark((F.ElementMarks&1)?VM::Heat:VM::Toxic);
            if(F.ElementMarks&12) DrawMark((F.ElementMarks&4)?VM::Cold:VM::Void);
        }
    }
    for(;Lights<2;++Lights)
        if(Pool.Lamps[Lights].IsValid()) Pool.Lamps[Lights]->SetVisibility(false);
    Pool.Batch.Flush(State);
}

void Clear(AVMState* State)
{
    if(!State || !State->ImpactPool) return;
    auto& Pool=*State->ImpactPool;
    if(Pool.Batch.Mesh.IsValid()) Pool.Batch.Mesh->DestroyComponent();
    for(auto& Lamp:Pool.Lamps) if(Lamp.IsValid()) Lamp->DestroyComponent();
    State->ImpactPool.Reset();
}
}

void VMFollow::Draw(AVMState& S,int32 Id,FVector At)
{
    using namespace VMImpact;
    if(!IsValid(&S) || S.GetNetMode()==NM_DedicatedServer || Id<0 || Id>=Count || At.ContainsNaN()) return;
    if(!S.ImpactPool) S.ImpactPool=MakeShared<FPool>();
    auto& Pool=*S.ImpactPool;
    const auto& Move=Info(Id);
    const bool Foe=AtContact(Id);
    // Anchor the ring below standing and crouching sights. Keep it attached
    // to the height at which the pilot dashed, even in midair.
    if(!Foe) At.Z-=112;
    const float Life=Move.Style==Impact?.62f:(Move.Style==Heal || Move.Style==Shield)?1.04f:.84f;
    auto& H=Enqueue(Pool,Pool.Follows,MaxFollows,At,{VM::Kinetic,Foe?168.f:226.f,Life,false});
    H.Follow=Id;
    H.Foe=Foe;
}

void VMEvolution::Draw(AVMState& S,int32 Id,int32 Choice,int32 Rank,FVector At,bool Local)
{
    using namespace VMImpact;
    if(!IsValid(&S) || S.GetNetMode()==NM_DedicatedServer || Id<0 || Id>=VMFollow::Count ||
        Choice<1 || Choice>2 || Rank<2 || Rank>3 || At.ContainsNaN()) return;
    if(!S.ImpactPool) S.ImpactPool=MakeShared<FPool>();
    auto& Pool=*S.ImpactPool;
    const bool Contact=VMFollow::AtContact(Id);
    // The bearing of a self cast is the eye point, 98 cm above the floor
    // when crouched. Keep the ring above ground and below the weapon.
    if(!Contact) At.Z-=84;
    auto& H=Enqueue(Pool,Pool.Follows,MaxFollows,At,
        {VM::Kinetic,Contact?170.f:218.f,Choice==1?.78f:.94f,false});
    H.Follow=Id;
    H.Foe=Contact;
    H.LocalDash=Local && VMFollow::Info(Id).Action==VMFollow::Dash;
    H.Evolution=uint8(Choice);
    H.Rank=uint8(Rank);
}

void VMReaction::Draw(AVMState& S,int32 Id,FVector At)
{
    using namespace VMImpact;
    if(!IsValid(&S) || S.GetNetMode()==NM_DedicatedServer ||
       Id<0 || Id>=Count || At.ContainsNaN()) return;
    if(!S.ImpactPool) S.ImpactPool=MakeShared<FPool>();
    auto& Pool=*S.ImpactPool;
    const auto& Style=ReactionStyles[Id];
    auto& H=Enqueue(Pool,Pool.Reactions,MaxReactions,At,Style);
    H.Reaction=Id;
    if(!Style.Ground) return;

    // The point in the event is the foe's center. Search for support once,
    // even if that foe has already died or moved on the receiving client.
    H.Foot.Z=S.Level.Floor(At);
    for(int I=0;I<S.Level.Solids.Num();++I)
    {
        const auto& Box=S.Level.Solids[I];
        if(Box.Max.Z>H.Foot.Z && Box.Max.Z<=At.Z && Box.IsInsideXY(At))
        {
            H.Foot.Z=Box.Max.Z;
            H.Perch=I;
        }
    }
}

#if !UE_BUILD_SHIPPING
bool VMFollow::TestArt(AVMState& S)
{
    using namespace VMImpact;
    auto* Pilot=Cast<AVMPilot>(UGameplayStatics::GetPlayerPawn(&S,0));
    if(!S.Test || S.GetNetMode()!=NM_Standalone || !Pilot) return false;
    TGuardValue<TSharedPtr<FPool>> Original(S.ImpactPool,{});
    TGuardValue<TArray<FVMFoe>> Foes(S.Foes,{});
    TGuardValue<int32> Menu(Pilot->Screen,VM::None);
    TGuardValue<float> Motion(Pilot->Shake,1);
    const V Camera=Pilot->Origin();
    int Errors=0,Peak=0,StylesSeen=0;
    auto Check=[&](bool Ok,const TCHAR* What,int Id=INDEX_NONE)
    {
        if(Ok) return;
        ++Errors;
        UE_LOG(LogTemp,Error,TEXT("VM FOLLOW ART FAIL %s path=%d motion=%.1f"),What,Id,Pilot->Shake);
    };
    Draw(S,-1,Camera);
    Draw(S,Count,Camera);
    Check(!Active(&S),TEXT("reject invalid paths"));
    for(float Move:{0.f,1.f})
    {
        Pilot->Shake=Move;
        for(int Id=0;Id<Count;++Id)
        {
            const auto& Spec=Info(Id);
            StylesSeen|=1<<Spec.Style;
            const bool Contact=AtContact(Id);
            Draw(S,Id,Contact?Camera+V(620,0,-40):Camera);
            Tick(&S,.16f);
            if(!S.ImpactPool) return false;
            const auto& Pool=*S.ImpactPool;
            const auto& Batch=Pool.Batch;
            Peak=FMath::Max(Peak,Batch.Count);
            Check(Active(&S)==1 && Batch.Count>0 && Batch.Count<=96,TEXT("geometry budget"),Id);
            Check(!Batch.Vertices.ContainsByPredicate([&](const V& P){
                return P.ContainsNaN() || (!Contact && P.Z>=Camera.Z);
            }),TEXT("finite geometry and pilot sight clearance"),Id);
            Check(!Pool.Lamps[0].IsValid() && !Pool.Lamps[1].IsValid(),TEXT("no additional lights"),Id);
            const auto First=Batch.Vertices;
            Tick(&S,.11f);
            Check((First==Batch.Vertices)==(Move==0),TEXT("motion preference"),Id);
            Tick(&S,1.2f);
            Check(!Active(&S) && !Quads(&S),TEXT("expiry"),Id);
        }
    }
    Check(StylesSeen==255,TEXT("all eight styles used"));
    Draw(S,0,Camera);
    Draw(S,0,Camera+V(9000,0,0));
    Tick(&S,.13f);
    Check(!Quads(&S),TEXT("near and far culling"));
    for(int Id=0;Id<Count;++Id) Draw(S,Id,Camera+V(820,Id*100,0));
    Tick(&S,.13f);
    Check(Active(&S)==MaxFollows && Quads(&S)>0 && Quads(&S)<=MaxFollows*96,TEXT("squad limit"));
    Clear(&S);
    Check(!Active(&S) && !Quads(&S),TEXT("pool teardown"));
    UE_LOG(LogTemp,Display,TEXT("VM FOLLOW ART paths=%d styles=%d peak_quads=%d errors=%d"),
        int(Count),int(FMath::CountBits(uint64(StylesSeen))),Peak,Errors);
    return Errors==0;
}

bool VMEvolution::TestArt(AVMState& S)
{
    using namespace VMImpact;
    auto* Pilot=Cast<AVMPilot>(UGameplayStatics::GetPlayerPawn(&S,0));
    if(!S.Test || S.GetNetMode()!=NM_Standalone || !Pilot) return false;
    TGuardValue<TSharedPtr<FPool>> Original(S.ImpactPool,{});
    TGuardValue<TArray<FVMFoe>> Foes(S.Foes,{});
    TGuardValue<int32> Menu(Pilot->Screen,VM::None);
    TGuardValue<float> Motion(Pilot->Shake,1);
    const V Eye=Pilot->Origin(),Target=Eye+V(640,0,-48);
    int Errors=0,Peak=0,Cases=0,StylesSeen=0;
    auto Check=[&](bool Ok,const TCHAR* What,int Id=INDEX_NONE,int Branch=0,int Rank=0)
    {
        if(Ok) return;
        ++Errors;
        UE_LOG(LogTemp,Error,TEXT("VM EVOLUTION ART FAIL %s path=%d branch=%d rank=%d motion=%.1f"),
            What,Id,Branch,Rank,Pilot->Shake);
    };

    // With palette, size, phase, motion and orientation all held equal,
    // no two style / branch / rank combinations may be a palette swap.
    TArray<TArray<V>> Shapes;
    for(int Style=VMFollow::Impact;Style<=VMFollow::Shield;++Style)
    for(int Branch:{1,2})
    for(int Rank:{2,3})
    {
        FBatch Batch;
        FHit H{};
        H.At=Target;
        H.Foe=true;
        H.Follow=0;
        H.Evolution=uint8(Branch);
        H.Rank=uint8(Rank);
        H.Life=1;
        FPainter(Batch,H,Eye,128,0).Evolution({TEXT(""),TEXT(""),Style,0xF47C55});
        Check(Batch.Count>0 && Batch.Count<=96 && !Shapes.Contains(Batch.Vertices),
            TEXT("different geometry at reduced motion"),Style,Branch,Rank);
        Shapes.Add(MoveTemp(Batch.Vertices));
    }

    Draw(S,-1,1,2,Target);
    Draw(S,VMFollow::Count,1,2,Target);
    Draw(S,0,0,2,Target);
    Draw(S,0,3,2,Target);
    Draw(S,0,1,1,Target);
    Draw(S,0,2,4,Target);
    Check(!Active(&S),TEXT("invalid cast ignored"));
    for(float Move:{0.f,1.f})
    for(int Id=0;Id<VMFollow::Count;++Id)
    for(int Branch:{1,2})
    for(int Rank:{2,3})
    {
        ++Cases;
        Pilot->Shake=Move;
        const auto& Spec=Info(Id,Branch,Rank);
        if(Spec.Style<VMFollow::Impact || Spec.Style>VMFollow::Shield) return false;
        StylesSeen|=1<<Spec.Style;
        const bool Contact=VMFollow::AtContact(Id);
        Draw(S,Id,Branch,Rank,Contact?Target:Eye);
        Tick(&S,.16f);
        if(!S.ImpactPool) return false;
        const auto& Pool=*S.ImpactPool;
        const auto& Batch=Pool.Batch;
        Peak=FMath::Max(Peak,Batch.Count);
        Check(Active(&S)==1 && Batch.Count>0 && Batch.Count<=96,TEXT("single burst budget"),Id,Branch,Rank);
        Check(!Pool.Lamps[0].IsValid() && !Pool.Lamps[1].IsValid(),TEXT("no flash"),Id,Branch,Rank);
        const V Axis=(Target-Eye).GetSafeNormal();
        Check(!Batch.Vertices.ContainsByPredicate([&](const V& P)
        {
            if(P.ContainsNaN()) return true;
            if(!Contact) return P.Z>=Eye.Z || V::DistSquared(P,Eye)>460.*460.;
            const V Delta=P-Target;
            return Delta.SizeSquared()>320.*320. || (Delta-Axis*(Delta|Axis)).SizeSquared()<22.*22.;
        }),TEXT("finite extent and sight clearance"),Id,Branch,Rank);
        const auto First=Batch.Vertices;
        Tick(&S,.10f);
        Check((First==Batch.Vertices)==(Move==0),TEXT("motion preference"),Id,Branch,Rank);
        Tick(&S,1.1f);
        Check(!Active(&S) && !Quads(&S),TEXT("expiry"),Id,Branch,Rank);
    }
    Check(StylesSeen==255,TEXT("all styles used"));
    const V Launch=Eye-V(360,0,0);
    Draw(S,2,2,3,Launch,true);
    Draw(S,2,2,3,Launch,false);
    Tick(&S,.23f);
    const auto& Cues=S.ImpactPool->Follows;
    Check(Cues.Num()==2 && Cues[0].At.Equals(Eye-V(0,0,84)) &&
        Cues[1].At.Equals(Launch-V(0,0,84)),TEXT("local dash and squad anchors"));
    Tick(&S,1.f);
    Draw(S,0,1,3,Eye);
    Draw(S,0,2,3,Eye+V(9000,0,0));
    Tick(&S,.13f);
    Check(!Quads(&S),TEXT("near and far culling"));
    for(int Id=0;Id<VMFollow::Count;++Id) Draw(S,Id,1+Id%2,3,Target);
    Tick(&S,.18f);
    Check(Active(&S)==MaxFollows && Quads(&S)>0 && Quads(&S)<=MaxFollows*96,TEXT("squad budget"));
    Clear(&S);
    Check(!Active(&S) && !Quads(&S),TEXT("teardown"));
    UE_LOG(LogTemp,Display,TEXT("VM EVOLUTION ART casts=%d forms=%d peak_quads=%d errors=%d"),
        Cases,Shapes.Num(),Peak,Errors);
    return Errors==0;
}

bool VMReaction::TestArt(AVMState& S)
{
    using namespace VMImpact;
    auto* Pilot=Cast<AVMPilot>(UGameplayStatics::GetPlayerPawn(&S,0));
    if(!S.Test || S.GetNetMode()!=NM_Standalone || !Pilot) return false;
    TGuardValue<TSharedPtr<FPool>> Original(S.ImpactPool,{});
    TGuardValue<TArray<FVMFoe>> Foes(S.Foes,{});
    TGuardValue<int32> Menu(Pilot->Screen,VM::None);
    TGuardValue<float> Motion(Pilot->Shake,1);
    const V Eye=Pilot->Origin(),At=Eye+V(670,0,0);
    int Errors=0,Peak=0;
    auto Check=[&](bool Ok,const TCHAR* What,int Id=INDEX_NONE)
    {
        if(Ok) return;
        ++Errors;
        UE_LOG(LogTemp,Error,TEXT("VM REACTION ART FAIL %s kind=%d motion=%.1f"),What,Id,Pilot->Shake);
    };
    Draw(S,-1,At);
    Draw(S,Count,At);
    Check(!Active(&S),TEXT("reject invalid kinds"));
    for(float Move:{1.f,0.f})
    {
        Pilot->Shake=Move;
        for(int Id=0;Id<Count;++Id)
        {
            Draw(S,Id,At);
            Tick(&S,.14f);
            if(!S.ImpactPool) return false;
            const auto& Pool=*S.ImpactPool;
            const auto& Batch=Pool.Batch;
            Peak=FMath::Max(Peak,Batch.Count);
            Check(Active(&S)==1 && Batch.Count>0 && Batch.Count<=96,TEXT("reaction geometry budget"),Id);
            Check(!Batch.Vertices.ContainsByPredicate([](const V& P){return P.ContainsNaN();}),TEXT("finite geometry"),Id);
            Check(!Pool.Lamps[0].IsValid() && !Pool.Lamps[1].IsValid(),TEXT("no additional flashes"),Id);
            const auto First=Batch.Vertices;
            Tick(&S,.08f);
            Check((First==Batch.Vertices)==(Move==0),TEXT("animate only when motion enabled"),Id);
            Tick(&S,1.2f);
            Check(!Active(&S) && !Quads(&S),TEXT("expiry"),Id);
        }
    }
    Draw(S,Steam,Eye);
    Draw(S,Shatter,Eye+V(9000,0,0));
    Tick(&S,.1f);
    Check(!Quads(&S),TEXT("near and far clipping"));
    for(int I=0;I<30;++I) Draw(S,I%Count,At+V(0,100*I,0));
    Tick(&S,.17f);
    Check(Active(&S)==MaxReactions && Quads(&S)>0 && Quads(&S)<=MaxReactions*96,TEXT("saturation"));
    Clear(&S);
    Check(!Active(&S) && !Quads(&S),TEXT("pool teardown"));
    UE_LOG(LogTemp,Display,TEXT("VM REACTION ART kinds=%d peak_quads=%d errors=%d"),int(Count),Peak,Errors);
    return Errors==0;
}
#endif

void AVMState::SurgeFX_Implementation(AVMPilot* Pilot,int32 Id,FVector_NetQuantize10 From,FVector_NetQuantize10 To,int32 Room,bool Evolved)
{
    if(Room!=Run.Serial || Id<0 || Id>=VMSurge::Count || GetNetMode()==NM_DedicatedServer) return;
    if(IsValid(Pilot) && Pilot->IsLocallyControlled())
    {
        Pilot->SurgeFlash=Id;
        Pilot->SurgeRoom=Room;
        Pilot->SurgeLinked=Evolved;
        Pilot->SurgeUntil=GetWorld()->GetTimeSeconds()+1.25;
    }
    constexpr int Elements[]={VM::Shock,VM::Heat,VM::Void,VM::Cold,VM::Heat,VM::Shock,VM::Toxic,VM::Void,
        VM::Toxic,VM::Cold,VM::Void,VM::Shock};
    constexpr float Sizes[]={185,300,300,345,225,160,183,325,360,460,410,245};
    static_assert(UE_ARRAY_COUNT(Elements)==VMSurge::Count && UE_ARRAY_COUNT(Sizes)==VMSurge::Count);
    VMImpact::Spawn(this,To,FVector::UpVector,Elements[Id],Sizes[Id],true);
    if(!ImpactPool || ImpactPool->Blasts.IsEmpty()) return;
    auto& H=ImpactPool->Blasts.Last();
    H.Surge=Id;
    H.From=From;
    H.Evolved=Evolved;
    H.Life=Evolved?.95f:.78f;
}
