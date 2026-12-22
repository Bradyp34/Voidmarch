#include "VMImpact.h"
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
constexpr int32 MaxRounds=24,MaxBlasts=8,MaxCards=4096;

// Linear vertex colors. M_Composite takes emissive strength from alpha.
// Each family has a hot core, a saturated edge and a cool outer crust.
struct FInk {C Hot,Edge,Crust;};
const FInk Palette[]={
    {{255,207,106,255},{255,88,10,202},{47,26,15,0}},
    {{142,240,255,255},{12,86,255,252},{3,8,71,18}},
    {{255,176,13,254},{248,23,1,178},{74,5,1,2}},
    {{202,253,255,181},{27,194,245,105},{8,43,118,16}},
    {{220,255,40,192},{68,190,1,72},{9,50,2,2}},
    {{250,124,255,227},{118,13,247,181},{21,3,52,5}}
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
    V Ray(double Angle) const {return X*FMath::Cos(Angle)+Y*FMath::Sin(Angle);}
};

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
    const V View,Right,Up;
    const float R,T,Motion;
    FPainter(FBatch& B,const FHit& Hit,V Eye,float Size,float Move)
        : Batch(B),H(Hit),Ink(Palette[H.Element]),Blast(H.Radius>0),
        View((Eye-H.At).GetSafeNormal()),Right(((FMath::Abs(View.Z)<.97?V::UpVector:V::ForwardVector)^View).GetSafeNormal()),
        Up(View^Right),R(Size),T(FMath::Lerp(.23f,H.Age/H.Life,Move)),Motion(Move) {}

    // The trail moves through world space. Only the cross section turns
    // toward the viewer, so a spark is still visible edge-on.
    void Trail(V A,V B,float W,float End,C Tail,C Head)
    {
        const V Cross=(View^(B-A)).GetSafeNormal();
        Batch.Card(A-Cross*W,B-Cross*End,B+Cross*End,A+Cross*W,Tail,Head,Head,Tail,View);
    }

    // A cut shard with differently lit faces along its long ridge.
    void Shard(V A,V B,float W,C Base,C Tip,C Facet)
    {
        const V Cross=(View^(B-A)).GetSafeNormal()*W;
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
        const float Size=R*(Blast?.36f:.22f)*Fade(T,.67f);
        const bool Acid=H.Element==VM::Toxic;
        const C Fill=Acid?Ink.Crust:Soot;
        const V P=H.Foot+H.N*.75;
        constexpr int32 N=12;
        V A=P+H.X*Size;
        for(int32 I=1;I<=N;++I)
        {
            const V B=P+H.Ray(UE_TWO_PI*I/N)*(Size*(I%2?.70:1.));
            Batch.Card(P,A,B,P,Fill,Ink.Crust,Ink.Crust,Fill,H.N);
            if(I%3==0 && T<.67f)
            {
                const V Tip=FMath::Lerp(A,B,.57);
                const V Lift=H.N*.28;
                const C Hot=T<.33f?Ink.Hot:Ink.Edge;
                Batch.Card(P+Lift,FMath::Lerp(A,Tip,.43)+Lift,P+(Tip-P)*1.91+Lift,Tip+Lift,Fill,Hot,Ink.Crust,Ink.Edge,H.N);
            }
            A=B;
        }
    }

    // Eject sparks into the hemisphere above the contact plane. Sample the
    // same ballistic arc twice to form a moving, tapered incandescent streak.
    void Sparks(int32 Count,float Fall,bool Debris)
    {
        const float S=T*1.55f;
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
            const V A=Point(FMath::Max(0.f,Age-.11f)),B=Point(Age+.04f);
            const float W=Size*(Blast?.014f:.029f);
            Trail(A,B,.02f,W,Ink.Edge,Ink.Hot);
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
        Sparks(Blast?38:13,1.1f,true);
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
            const float Width=Reach*(Blast?.018f:.034f);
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
            const float Width=Length*(Blast?.066f:.106f);
            Shard(Base,Tip,Width,Ink.Crust,Ink.Hot,Ink.Edge);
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
                const float W=Size*.022f;
                Trail(P,B,W*(J-1)/14,W*J/14,J<6?Ink.Crust:Ink.Edge,J<12?Ink.Edge:Ink.Hot);
                if(J==3+(I*3)%9)
                    Shard(P,B,W*1.9f,Ink.Edge,Ink.Hot,Ink.Crust);
                P=B;
            }
        }
        const V Front=H.At+View*Size*.16;
        Puff(Front,Size*.23f,Ink.Edge,Ink.Hot);
        Puff(Front+View*Size*.025,Size*.177f,C(1,0,3,0),Soot);
    }

    void Draw()
    {
        Scar();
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
    TArray<FHit> Rounds,Blasts;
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
        const C Color=Palette[H.Element].Edge;
        Lamp->SetWorldLocation(H.At+H.N*Size*.47);
        Lamp->SetLightColor(FLinearColor(Color.R/255.f,Color.G/255.f,Color.B/255.f,1.f));
        Lamp->SetAttenuationRadius(Size*3.25f);
        Lamp->SetIntensity(Power*(H.Radius>0?16.f:10.f));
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
    H.Life=Blast?1.36f:Foe?.37f:.66f;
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

int32 Active(AVMState* State)
{
    return State && State->ImpactPool?State->ImpactPool->Rounds.Num()+State->ImpactPool->Blasts.Num():0;
}

int32 Quads(AVMState* State)
{
    return State && State->ImpactPool?State->ImpactPool->Batch.Count:0;
}

void Tick(AVMState* State,float Dt)
{
    if(!Active(State)) return;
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
            if(!Pilot) continue;
            const float Distance=float(V::Dist(H.At,Eye));
            const bool Blast=H.Radius>0;
            if(Distance<(Blast?60.f:8.f) || Distance>8000) continue;
            const float Scale=Blast?FMath::Clamp(H.Radius*.37f,57.f,208.f):H.Foe?39.f:43.f;
            const float Size=FMath::Min(Scale,Distance*(Blast?.22f:.092f));
            // Reduce excursion near the camera and retain the characteristic
            // silhouette at zero motion. Turn off all point flashes at zero.
            const float FadeOut=Fade(H.Age/H.Life,.56f);
            const float R=Size*FMath::Lerp(.63f*FadeOut,1.f,Motion);
            FPainter(Pool.Batch,H,Eye,R,Motion).Draw();
            const float Flash=Fade(H.Age/(Blast?.31f:.13f),.018f)*Motion;
            if(Lights<2 && Flash>.01f)
                Pool.Illuminate(State,Lights++,H,Size,Flash);
        }
    };
    Advance(Pool.Blasts);
    Advance(Pool.Rounds);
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
