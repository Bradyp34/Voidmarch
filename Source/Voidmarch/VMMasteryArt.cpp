#include "VMMasteryArt.h"
#include "VMGame.h"
#include "VMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Sound/SoundWave.h"

namespace VMMastery
{
namespace Art
{
using V=FVector;
const V X(1,0,0),Y(0,1,0),Z(0,0,1);
constexpr uint32 Ink=0x1D1631,White=0xABFFF4CD;
constexpr uint32 Gold=0xACFFB42E,Orange=0x58FF5C1E,Blue=0x513972FF,Cyan=0xAE62E6FF;
constexpr uint32 Mint=0xB167FFD3,Green=0x1B19BE86;
constexpr double Life[]={0.,.48,.42,.69};

V Radial(double Degrees)
{
    const double A=FMath::DegreesToRadians(Degrees);
    return Y*FMath::Cos(A)+Z*FMath::Sin(A);
}

// Folded two-tone blades. The local YZ plane faces the viewer. Leave a
// clear channel around X for the crosshair and the eye on a close target.
void Blade(FVMesh& M,V A,V B,double Width,uint32 Bright,uint32 Shade)
{
    const V Side=(X^(B-A)).GetSafeNormal()*Width;
    const V C=FMath::Lerp(A,B,.39),L=C-Side,R=C+Side;
    const V Peak=C-X*Width*.57;
    M.Tri(A,Peak,L,Bright); M.Tri(Peak,B,L,Bright);
    M.Tri(A,R,Peak,Shade); M.Tri(R,B,Peak,Shade);
    M.Quad(A,L,B,R,Ink);
}

void Cross(FVMesh& M,V Center,double Scale)
{
    for(int I=0;I<4;++I)
    {
        const V D=Radial(90.*I),W=(D^X)*(Scale*.33);
        M.Quad(Center-W,Center-W+D*Scale,Center+W+D*Scale,Center+W,Mint);
    }
    M.Box(Center-X,V(3,Scale*.49,Scale*.49),White,FRotator(0,0,45));
}

void Shape(FVMesh& M,int Path,int Rank,bool Accent)
{
    if(Path==1 && Accent)
    {
        // The bright core drops ahead of a broken orange contrail.
        Blade(M,Z*139.,V::ZeroVector,10.,Gold,White);
        for(int I=0;I<Rank+1;++I)
        {
            const V Tip=Z*(94.+43.*I);
            for(double Sign:{-1.,1.})
                Blade(M,Tip+Y*(Sign*23.)+Z*46.,Tip+Y*(Sign*7.),6.,Orange,Gold);
        }
        return;
    }
    if(Path==3 && Accent)
    {
        // Align the moving droplet along X, with four tapering tails.
        M.Oval(V::ZeroVector,V(13,11,11),Mint,FRotator::ZeroRotator,6,4);
        for(int I=0;I<4;++I)
        {
            const V D=Radial(I*90.);
            M.Tube(D*10.,D*19.-X*(I%2?58.:36.),3.5,0.,I%2?Green:Mint,4);
        }
        if(Rank==2) M.Tube(-X*76.,-X*8.,0.,5.,White,5);
        return;
    }
    for(double Sign:{-1.,1.})
    {
        const V Side=Y*Sign;
        if(Path==1)
        {
            // Split targeting brackets with a second row of sparks at rank 2.
            for(double H:{-1.,1.})
            {
                const V Corner=Side*67.+Z*H*26.;
                Blade(M,Side*41.+Z*H*62.,Corner,9.,Gold,Orange);
                Blade(M,Corner,Side*54.+Z*H*7.,6.,Orange,White);
                for(int I=0;I<Rank+1;++I)
                {
                    const V D=Side*(.8-.17*I)+Z*H*(.5+.23*I);
                    Blade(M,D*88.,D*(128.-I*10.),4.,I?Gold:White,Orange);
                }
            }
            Blade(M,Z*Sign*49.,Z*Sign*93.,6.,White,Gold);
        }
        else if(Path==2)
        {
            // Forward swept feather tips on two open wings. Afterimages
            // use the same silhouette in darker colors with no white core.
            const V Heel=Side*56.-Z*25.;
            Blade(M,Heel,Side*88.+Z*31.,10.,Accent?Blue:Cyan,Accent?Ink:White);
            for(int I=0;I<Rank+2;++I)
            {
                const V Tip=Side*(158.-I*18.)+Z*(73.-I*35.);
                Blade(M,Heel+Side*(24.-I*5.)+Z*(39.-I*18.),Tip,11.-I,
                    Accent?Blue:Cyan,Accent?Ink:Blue);
            }
        }
        else
        {
            const V Heart=Side*67.;
            Cross(M,Heart,16.);
            for(double H:{-1.,1.})
            {
                Blade(M,Heart+Z*H*19.,Side*16.+Z*H*67.,6.,Mint,Green);
                for(int I=0;I<Rank;++I)
                {
                    const V Root=Heart-Side*(I*14.)+Z*H*(27.+I*13.);
                    Blade(M,Root,Root+Side*12.+Z*H*31.,6.,Green,Mint);
                }
            }
        }
    }
}

struct FPart
{
    TWeakObjectPtr<UProceduralMeshComponent> Mesh;
    int Key=INDEX_NONE;
    void Hide() const
    {
        if(Mesh.IsValid() && Mesh->IsVisible()) Mesh->SetVisibility(false);
    }
    void Prepare(USceneComponent* Root,int Path,int Rank,bool Accent)
    {
        const int Model=Path*4+(Rank-1)*2+int(Accent);
        if(Mesh.IsValid() && Model==Key) return;
        FVMesh M;
        Shape(M,Path,Rank,Accent);
        if(!Mesh.IsValid()) Mesh=M.Attach(Root,false);
        else M.Apply(Mesh.Get());
        Key=Model;
        Hide();
    }
    void Set(V At,FQuat Turn,V Size) const
    {
        if(auto* P=Mesh.Get())
        {
            P->SetWorldTransform(FTransform(Turn,At,Size));
            if(!P->IsVisible()) P->SetVisibility(true);
        }
    }
};

struct FCamera
{
    V Eye,Look;
    double Motion,Zoom;
    double Weight(V At) const
    {
        const double D=(At-Eye)|Look;
        return D<86. || D>6000.?0.:FMath::Min(1.65,D*.00165)*Zoom;
    }
};

FCamera Lens(const AVMPilot& P)
{
    return {P.Origin(),P.GetControlRotation().Vector(),FMath::Clamp(double(P.Shake),0.,1.),P.Scoped || P.Aim>.5f?.61:1.};
}

struct FEvent
{
    FPart Parts[4];
    int Path=0,Rank=0,Count=0;
    double Age=0;
    V Anchor,Targets[3];
    void Stop(bool Destroy=false)
    {
        for(auto& Part:Parts)
        {
            if(Destroy && Part.Mesh.IsValid()) Part.Mesh->DestroyComponent();
            else Part.Hide();
        }
        Path=Count=0;
    }

    void Pose(const FCamera& Cam) const
    {
        const V Span=Anchor-Cam.Eye;
        const V Center=Anchor-Span.GetSafeNormal()*FMath::Min(48.,Span.Size()*.16);
        const double Size=Cam.Weight(Center);
        if(Size<=0){for(const auto& Part:Parts) Part.Hide();return;}
        const double T=FMath::Lerp(.37,Age/Life[Path],Cam.Motion);
        const double Width=Size*(1.-.62*FMath::SmoothStep(.56,1.,T));
        const FQuat Face=Span.Rotation().Quaternion();
        if(Path==1)
        {
            // A split impact moves out from the center. Keep the falling
            // prongs out of the sight even at the bottom of their stroke.
            const double Drop=1.-FMath::SmoothStep(.04,.43,T);
            Parts[0].Set(Center,Face,V(Width*(1.12-.42*Drop+.1*T)));
            for(int I=0;I<Count;++I)
            {
                const V Offset=Y*(Rank==1?0.:I?40.:-40.)+Z*(52.+184.*Drop);
                const double Height=1.-.98*FMath::SmoothStep(.43,.76,T);
                Parts[1+I].Set(Center+Face.RotateVector(Offset*Size),Face,V(Width,Width,Size*Height));
            }
        }
        else if(Path==2)
        {
            const double Spread=.8+.48*FMath::SmoothStep(0.,.62,T);
            for(int I=0;I<=Count;++I)
            {
                const double Trail=I*(12.+40.*T);
                const V Offset=X*Trail-Z*Trail*.69;
                const double W=Width*(1.-.12*I);
                Parts[I].Set(Center+Face.RotateVector(Offset*Size),Face,V(W,W*Spread,W));
            }
        }
        else
        {
            Parts[0].Set(Center,Face,V(Width*(1.+.23*FMath::Sin(T*UE_PI))));
            for(int I=0;I<Count;++I)
            {
                const double U=FMath::SmoothStep(I*.065,.85+I*.06,T);
                const double Sign=((Targets[I]-Center)|Face.GetAxisY())<0?-1.:1.;
                const V End=Center+Face.GetAxisY()*(Sign*67.*Size);
                const V Travel=End-Targets[I];
                const V Bend=(Face.GetAxisY()*(Sign*110.)+Z*(45.+I*23.))*FMath::Min(1.,Travel.Size()*.002);
                const V Point=Targets[I]+Travel*U+Bend*(4.*U*(1.-U));
                const double Scale=Cam.Weight(Point)*(1.-U*.66);
                if(Scale<=0) Parts[I+1].Hide();
                else Parts[I+1].Set(Point,(Travel+Bend*(4.-8.*U)).Rotation().Quaternion(),V(Scale));
            }
        }
    }
};
}

struct FView
{
    static constexpr int Capacity=6;
    TWeakObjectPtr<USceneComponent> Root;
    Art::FEvent Events[Capacity];
    int Room=INDEX_NONE,Live=0;
};

void Reset(AVMState& S)
{
    if(!S.MasteryView) return;
    for(auto& E:S.MasteryView->Events) E.Stop(true);
    S.MasteryView.Reset();
}

namespace Art
{
void Prune(AVMState& S)
{
    if(S.MasteryView && (!S.Arena.IsValid() || !S.MasteryView->Root.IsValid() ||
        S.MasteryView->Room!=S.Run.Serial || S.MasteryView->Root.Get()!=S.Arena->GetRootComponent()))
        Reset(S);
}

bool Valid(int Path,int Rank,V From,V At,const TArray<V>& Targets)
{
    if(Path<1 || Path>3 || Rank<1 || Rank>2 || From.ContainsNaN() || At.ContainsNaN()) return false;
    if(Path==1?Targets.Num()!=1:Path==2?!Targets.IsEmpty():Targets.IsEmpty() || Targets.Num()>3) return false;
    for(const V& T:Targets) if(T.ContainsNaN()) return false;
    return true;
}

void Start(AVMState& S,int Path,int Rank,V From,const TArray<V>& Targets,const FCamera& Cam,bool Self)
{
    Prune(S);
    if(!S.Arena.IsValid() || !S.Arena->GetRootComponent()) return;
    if(!S.MasteryView)
    {
        S.MasteryView=MakeShared<FView>();
        S.MasteryView->Room=S.Run.Serial;
        S.MasteryView->Root=S.Arena->GetRootComponent();
    }
    auto& Pool=*S.MasteryView;
    auto* Slot=&Pool.Events[0];
    for(auto& E:Pool.Events)
    {
        if(!E.Path){Slot=&E;break;}
        if(E.Age>Slot->Age) Slot=&E;
    }
    auto& E=*Slot;
    if(!E.Path) ++Pool.Live;
    else E.Stop();
    E.Path=Path;
    E.Rank=Rank;
    E.Count=Path==3?Targets.Num():Rank;
    E.Age=0;
    // Anchor at activation. The viewer can turn away from a local aura.
    E.Anchor=Path==1?Targets[0]:Self?Cam.Eye+Cam.Look*216.:From+Z*24.;
    if(Path==3)
        for(int I=0;I<E.Count;++I) E.Targets[I]=Targets[I];
    for(int I=0;I<=E.Count;++I) E.Parts[I].Prepare(Pool.Root.Get(),Path,Rank,I>0);
    E.Pose(Cam);
}

void Advance(FView& Pool,const FCamera& Cam,double Dt)
{
    for(auto& E:Pool.Events)
    {
        if(!E.Path) continue;
        E.Age+=Dt;
        if(E.Age>=Life[E.Path]){E.Stop();--Pool.Live;}
        else E.Pose(Cam);
    }
}
}

void Draw(AVMState& S,float Dt)
{
    Art::Prune(S);
    if(!S.MasteryView || !S.MasteryView->Live || Dt<=0) return;
    auto* Viewer=Cast<AVMPilot>(UGameplayStatics::GetPlayerPawn(&S,0));
    if(!Viewer || (S.GetNetMode()==NM_Standalone && Viewer->Screen!=VM::None)) return;
    Art::Advance(*S.MasteryView,Art::Lens(*Viewer),Dt);
}

#if !UE_BUILD_SHIPPING
bool TestArt(AVMState& S)
{
    using namespace Art;
    if(!S.Test || S.GetNetMode()!=NM_Standalone || !S.Arena.IsValid() ||
        !S.Arena->GetRootComponent()) return false;
    TGuardValue<TSharedPtr<FView>> Prior(S.MasteryView,{});
    int Checks=0,Errors=0,Peak=0;
    auto Check=[&](bool Pass,const TCHAR* Name)
    {
        ++Checks;
        if(!Pass)
        {
            ++Errors;
            UE_LOG(LogTemp,Error,TEXT("VM MASTERY ART FAIL %s"),Name);
        }
    };
    const V Eye=S.Level.Start+Z*162.,From=Eye-Z*64.,At=Eye+X*800.-Z*44.;
    const FCamera Cam{Eye,X,1.,1.},Still{Eye,X,0.,1.},Ads{Eye,X,1.,.61},Back{Eye,-X,1.,1.};
    TWeakObjectPtr<UProceduralMeshComponent> First;
    Check(S.MasterySounds.Num()==3 && !S.MasterySounds.Contains(nullptr),TEXT("loaded mastery sounds"));
    Check(!Valid(0,1,From,At,{}) && !Valid(2,3,From,At,{}) && !Valid(1,1,From,At,{}) &&
        !Valid(3,1,From,At,{At,At,At,At}),TEXT("invalid visual requests"));
    for(int Path=1;Path<=3;++Path)
    for(int Rank=1;Rank<=2;++Rank)
    {
        TArray<V> Targets;
        if(Path!=2) Targets.Add(At);
        if(Path==3){Targets.Add(At-Y*160.); Targets.Add(At+Y*160.);}
        Check(Valid(Path,Rank,From,At,Targets),TEXT("accepted power"));
        Start(S,Path,Rank,From,Targets,Cam,true);
        auto& Pool=*S.MasteryView;
        auto& E=Pool.Events[0];
        Advance(Pool,Cam,Life[Path]*.26);
        int Total=0;
        bool Clear=true,Visible=true;
        for(int I=0;I<=E.Count;++I)
        {
            auto* Mesh=E.Parts[I].Mesh.Get();
            if(!Mesh || !Mesh->IsRegistered() || !Mesh->IsVisible() || Mesh->GetNumSections()!=1 ||
                Mesh->GetCollisionEnabled()!=ECollisionEnabled::NoCollision ||
                Mesh->GetComponentTransform().ContainsNaN()){Visible=false;continue;}
            const auto* Section=Mesh->GetProcMeshSection(0);
            if(!Section){Visible=false;continue;}
            Total+=Section->ProcIndexBuffer.Num()/3;
            for(const auto& Vertex:Section->ProcVertexBuffer)
            {
                if(Vertex.Position.ContainsNaN() || Vertex.Normal.ContainsNaN()) Visible=false;
                if(!I && FMath::Square(Vertex.Position.Y)+FMath::Square(Vertex.Position.Z)<35.*35.) Clear=false;
            }
        }
        Peak=FMath::Max(Total,Peak);
        Check(Visible && Total>0 && Total<1200,TEXT("visible and collision free"));
        Check(Clear,TEXT("open reticle"));
        auto* Main=E.Parts[0].Mesh.Get();
        if(!Main){Reset(S);return false;}
        Check((Path==1 && Rank==1) || First.Get()==Main,TEXT("pool reuse"));
        First=Main;
        const auto Active=Main->GetComponentTransform();
        E.Pose(Ads);
        Check(Main->GetComponentScale().Y<Active.GetScale3D().Y,TEXT("ADS"));
        E.Pose(Still);
        const auto Frozen=Main->GetComponentTransform();
        Advance(Pool,Still,.04);
        Check(Frozen.Equals(Main->GetComponentTransform()),TEXT("reduced motion"));
        E.Pose(Cam);
        Check(!Active.Equals(Main->GetComponentTransform()),TEXT("animated pose"));
        E.Pose(Back);
        for(int I=0;I<=E.Count;++I) Check(!E.Parts[I].Mesh.IsValid() ||
            !E.Parts[I].Mesh->IsVisible(),TEXT("behind viewer"));
        Advance(Pool,Cam,1.);
        Check(!Pool.Live && !Main->IsVisible(),TEXT("expiry"));
        Start(S,Path,Rank,At,Targets,Cam,false);
        Check(E.Anchor.Equals(Path==1?At:At+Z*24.) && Main->IsVisible(),TEXT("remote location"));
        Advance(Pool,Cam,1.);
    }
    for(int I=0;I<2*FView::Capacity;++I) Start(S,2,2,From,{},Cam,true);
    Check(S.MasteryView->Live==FView::Capacity,TEXT("squad cap"));
    S.MasteryView->Room=S.Run.Serial?0:1;
    Draw(S,.02f);
    Check(!S.MasteryView && (!First.IsValid() || !First->IsRegistered()),TEXT("room teardown"));
    UE_LOG(LogTemp,Display,TEXT("VM MASTERY ART paths=3 ranks=2 checks=%d peak_triangles=%d errors=%d"),
        Checks,Peak,Errors);
    Reset(S);
    return !Errors;
}
#endif
}

void AVMState::MasteryBurst_Implementation(int32 Room,AVMPilot* Pilot,int32 Path,int32 Rank,
    FVector_NetQuantize10 From,FVector_NetQuantize10 At,const TArray<FVector>& Targets)
{
    if(!Pilot || Room!=Run.Serial || Run.Stage!=VM::Fight || GetNetMode()==NM_DedicatedServer ||
        !VMMastery::Art::Valid(Path,Rank,From,At,Targets)) return;
    const bool Local=Pilot->IsLocallyControlled();
    if(Local)
    {
        Pilot->MasteryLast=Path;
        Pilot->MasteryFlash=1.35f;
        // Wake can consume and refund a dash in the same server frame.
        // A zero-to-zero property cannot correct the owner's predicted timer.
        if(Path==2) Pilot->DashCooldown=0;
    }
    const auto* Viewer=Cast<AVMPilot>(UGameplayStatics::GetPlayerPawn(this,0));
    if(!Viewer) return;
    const auto Cam=VMMastery::Art::Lens(*Viewer);
    // Soul tether's recipient may be another pilot. Only the caster gets the
    // trigger receipt, but the recipient sees their own healing brackets.
    const bool Self=Path==2?Local:Path==3 && FVector::DistSquared(From,Viewer->GetActorLocation())<100.*100.;
    if(FApp::CanEverRender())
        VMMastery::Art::Start(*this,Path,Rank,From,Targets,Cam,Self);
    if(Viewer->Volume>0 && MasterySounds.IsValidIndex(Path-1) && MasterySounds[Path-1])
    {
        const FVector Delta=(Path==1?Targets[0]:FVector(From))-Cam.Eye;
        const float Nearby=FMath::Clamp(1.f-float(Delta.Size())/2200.f,0.f,1.f);
        const float Gain=Local?.52f:Self?.38f:Nearby*((Delta.GetSafeNormal()|Cam.Look)>.48?.22f:.11f);
        if(Gain>.01f) UGameplayStatics::PlaySound2D(this,MasterySounds[Path-1],Viewer->Volume*Gain);
    }
}
