#include "VMEvadeArt.h"
#include "VMEvade.h"
#include "VMGame.h"
#include "VMesh.h"
#include "Camera/CameraComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"

namespace VMEvade
{
namespace Art
{
using V=FVector;
const V X(1,0,0),Y(0,1,0),Z(0,0,1);
constexpr double Life=.49;
constexpr uint32 Ink=0x211936,Foil=0x90FFF9DB;

// A folded diamond has two distinct lit faces, a fine ink silhouette
// and a dark reverse. The local X axis points away from the camera.
void Facet(FVMesh& M,V A,V B,double W,uint32 Main,uint32 Edge)
{
    const V Along=(B-A).GetSafeNormal(),Across=(X^Along).GetSafeNormal();
    const V Mid=A+(B-A)*.43;
    const V Left=Mid+Across*W,Right=Mid-Across*W;
    const V Peak=Mid-X*(W*.7+1.);
    const V Offset=X*.7,Outline=Across*1.6;
    M.Quad(A+Offset-Along*1.7,Left+Outline+Offset,B+Offset+Along*1.7,Right-Outline+Offset,Ink);
    M.Tri(A,Left,Peak,Edge);
    M.Tri(Left,B,Peak,Edge);
    M.Tri(A,Peak,Right,Main);
    M.Tri(Peak,B,Right,Main);
    M.Quad(A,Right,B,Left,Ink);
}

void Crest(FVMesh& M,int Op,int Side)
{
    const uint32 Tone=(Info(Op).Tint&0xFFFFFF)|0x93000000;
    // Accent the bevel on each side rather than mirroring normals.
    auto Shard=[&](double U,double H,double T,double K,double Size,bool Hot=false)
    {
        const V Depth=Hot?-X*3.:V::ZeroVector;
        Facet(M,Depth+Y*(U*Side)+Z*H,Depth+Y*(T*Side)+Z*K,Size,
            Hot?Foil:Tone,Hot?Tone:Ink);
    };
    auto Arc=[&](double R,double First,double Last,int Count)
    {
        auto Tip=[&](double Angle){double A=FMath::DegreesToRadians(Angle);return Z*(R*FMath::Sin(A))+Y*(Side*R*FMath::Cos(A));};
        for(int I=0;I<Count;++I)
            Facet(M,Tip(First+(Last-First)*I/Count),Tip(First+(Last-First)*(I+1)/Count),3.1,Tone,Foil);
    };
    switch(Op)
    {
    case 0: // Two angled bull horns close around the pin.
        Shard(21,29,-14,6,10); Shard(21,-29,-14,-6,10);
        Shard(29,0,-27,0,6,true);
        Shard(-15,13,-26,0,3); Shard(-15,-13,-26,0,3);
        break;
    case 1: // A field cross above two cupped hands.
        Shard(-18,9,18,9,8,true); Shard(0,-9,0,27,8,true);
        Shard(-27,8,-14,-13,4); Shard(-14,-13,0,-23,6);
        Shard(27,8,14,-13,4); Shard(14,-13,0,-23,6);
        break;
    case 2: // Swept running feathers.
        for(int I=0;I<3;++I)
            Shard(-24.+I*6.,-22.+I*9.,19.+I*8.,27.-I*11.,6.-I*.7,I==0);
        Shard(-19,-4,-33,10,3);
        break;
    case 3: // A split flame with an incandescent heart.
        Shard(6,-24,-18,16,10); Shard(-1,-24,24,21,9);
        Shard(6,-14,-4,34,11); Shard(2,-25,6,8,6,true);
        Shard(18,28,22,39,2,true);
        break;
    case 4: // Paired orbital crescents and a central charge.
        Arc(24,15,155,5); Arc(24,195,335,5);
        Shard(11,-19,32,5,5); Shard(-11,19,-32,-5,5);
        Shard(0,-13,0,13,9,true);
        break;
    case 5: // Three cartridges framed by the shield rim.
        for(int I=-1;I<=1;++I) Shard(I*11.,-8,I*11.,I?17:28,5,I==0);
        Shard(-23,16,-18,-13,4); Shard(-18,-13,0,-27,6);
        Shard(23,16,18,-13,4); Shard(18,-13,0,-27,6);
        break;
    case 6: // Interleaved forks of lightning.
        Shard(13,33,-15,-4,8); Shard(-17,-5,16,6,6,true); Shard(14,5,-14,-34,8);
        Shard(25,1,14,-21,4,true); Shard(-25,-1,-14,21,4,true);
        break;
    case 7: // A six-point crystal.
        for(int I=0;I<6;++I)
        {
            const double A=UE_PI*I/3.;
            Shard(0,0,31.*FMath::Sin(A),31.*FMath::Cos(A),6,I%3==0);
        }
        Shard(0,-9,0,9,8,true);
        break;
    case 8: // A hooked barb with a suspended drop.
        Arc(28,-82,96,6);
        Shard(18,21,-17,5,6); Shard(-17,5,-3,9,4,true);
        Shard(-4,3,-8,-23,8,true);
        break;
    case 9: // A pair of streaming pennants.
        for(int I:{-1,1})
        {
            const double U=I*11.;
            Shard(U-12,-23,U+8,1,7,I<0);
            Shard(U+8,1,U-12,24,7,I<0);
        }
        Shard(13,0,37,0,4,true);
        break;
    case 10: // Twin spore pods and a twisting vine.
        Shard(-4,-28,2,20,3,true); Shard(0,-13,-26,9,8); Shard(0,-7,25,20,9);
        Shard(-8,11,-14,26,6,true); Shard(5,16,9,31,5); Shard(10,-16,18,-4,5,true);
        break;
    case 11: // A falcon's open sight.
        Arc(17,-63,66,4); Arc(17,117,246,4);
        Shard(0,8,0,31,4); Shard(0,-8,0,-31,4);
        Shard(16,-6,35,9,5); Shard(-4,0,4,0,4,true);
        break;
    case 12: // The relay dial rewinds.
        Arc(24,-55,210,9);
        Shard(-26,7,-21,-21,5); Shard(-20,-21,-8,-4,4);
        Shard(0,-3,0,16,4,true); Shard(-2,0,11,-7,4,true);
        break;
    case 13: // Split armor plates flanking a heavy round.
        for(double U:{-1.,1.})
        {
            Shard(18*U,25,25*U,0,7); Shard(25*U,1,13*U,-22,7);
            Shard(13*U,19,11*U,-4,3,true);
        }
        Shard(0,-32,0,34,9,true);
        break;
    }
}

// A short vortex left at takeoff. Its fins run along the measured dash
// displacement, with a separate shoulder directed toward the incoming blow.
void Wake(FVMesh& M,int Op)
{
    const uint32 Tint=(Info(Op).Tint&0xFFFFFF)|0x7A000000;
    for(int I=0;I<6;++I)
    {
        const double A=UE_PI*I/3.;
        const V Ray=Y*FMath::Cos(A)+Z*FMath::Sin(A),Side=(Ray^X);
        const V Peak=Ray*33.+Side*8.;
        const V Tail=Ray*29.-X*(I%2?20.:37.)-Side*7.;
        const V Tip=Ray*22.+X*(I%2?42.:21.)+Side*6.;
        M.Tube(Tail,Peak,0,3.8,Tint,4);
        M.Tube(Peak,Tip,3.8,0,I%2?Tint:Foil,4);
        M.Tube(Ray*46.+X*9.,Ray*55.+X*28.,2.,0,Tint,4);
    }
}

struct FPart
{
    TWeakObjectPtr<UProceduralMeshComponent> Mesh;
    int Cached=INDEX_NONE;
    void Hide() const
    {
        if(Mesh.IsValid() && Mesh->IsVisible()) Mesh->SetVisibility(false);
    }
    void Prepare(USceneComponent* Parent,int Op,int Side)
    {
        if(Mesh.IsValid() && Cached==Op) return;
        FVMesh M;
        if(Side) Crest(M,Op,Side); else Wake(M,Op);
        if(!Mesh.IsValid()) Mesh=M.Attach(Parent,false);
        else M.Apply(Mesh.Get());
        Cached=Op;
        Hide();
    }
    void Place(V Center,FQuat Facing,V Scale) const
    {
        if(auto* Part=Mesh.Get())
        {
            Part->SetWorldTransform(FTransform(Facing,Center,Scale));
            if(!Part->IsVisible()) Part->SetVisibility(true);
        }
    }
};

struct FCamera
{
    V Eye;
    FQuat Facing;
    double Motion,Lens;
    bool Scoped;
};

FCamera Camera(const AVMPilot& Viewer)
{
    const auto* Eye=Viewer.Eye.Get();
    const double Fov=Eye?Eye->FieldOfView:Viewer.FOV;
    const FQuat Facing=Eye?Eye->GetComponentQuat():Viewer.GetControlRotation().Quaternion();
    const double Lens=FMath::Tan(FMath::DegreesToRadians(FMath::Clamp(Fov,30.,135.)*.5));
    return {Viewer.Origin(),Facing,FMath::Clamp(double(Viewer.Shake),0.,1.),Lens,Viewer.Scoped || Viewer.Aim>.5f};
}

struct FEvent
{
    FPart Parts[3];
    V Start,End,Attack;
    int Op=INDEX_NONE;
    double Age=0;
    bool Local=false;
    void Stop(bool Release=false)
    {
        for(auto& Part:Parts)
        {
            if(Release && Part.Mesh.IsValid()) Part.Mesh->DestroyComponent();
            else Part.Hide();
        }
        Op=INDEX_NONE;
    }
    void Pose(const FCamera& Cam) const
    {
        const V Look=Cam.Facing.GetAxisX();
        const double T=FMath::Lerp(.32,Age/Life,Cam.Motion);
        const double Open=FMath::SmoothStep(0.,.32,T);
        const double Tail=FMath::SmoothStep(.53,1.,T);
        const double Weight=(.68+.32*Open)*(1.-.91*Tail);
        const double Beat=FMath::Sin(UE_PI*T);
        const V Travel=(End-Start).GetSafeNormal(UE_SMALL_NUMBER,X);
        const V Incoming=(Attack-Start).GetSafeNormal();
        const V Break=Start+Travel*(32.*T)+Incoming*14.;
        const V Delta=Break-Cam.Eye;
        const double Depth=Delta|Look;
        // Keep air streaks out of the reticle when dashing backwards.
        const double Bound=FMath::Min(1.,Depth*.002)*FMath::Min(1.,Cam.Lens);
        const double Radius=Depth*.065*Cam.Lens+77.*Bound;
        if(Depth>100. && Depth<4100. && (Delta-Look*Depth).SizeSquared()>Radius*Radius)
        {
            const FQuat Spin=Travel.Rotation().Quaternion()*FQuat(X,.84*Open);
            Parts[2].Place(Break,Spin,V(.72+T,.7+.54*Open,.7+.54*Open)*(Bound*Weight));
        }
        else Parts[2].Hide();

        // The owner sees a pair of small crests at either edge of the
        // sights. Teammates see them flank the pilot at the dash endpoint.
        const V Anchor=Local?Cam.Eye+Look*94.:End+Z*16.;
        const V Span=Anchor-Cam.Eye;
        const double D=Span|Look;
        if(!Local && (D<=105. || D>3800.))
        {
            Parts[0].Hide(); Parts[1].Hide();
            return;
        }
        const FQuat Face=Local?Cam.Facing:Span.Rotation().Quaternion();
        const double Zoom=FMath::Min(1.,Cam.Lens);
        const double Unit=Local?94.*Cam.Lens/520.:FMath::Min(.82,D*.00168)*Zoom;
        const double Bearing=Incoming|Face.GetAxisY();
        const double Punch=.46*FMath::Sin(T*UE_TWO_PI);
        for(int I=0;I<2;++I)
        {
            const double Side=I?1.:-1.;
            const double Lead=Side*Bearing;
            // Hide the remote crest on the near side of a teammate who
            // passes across the viewer's current sightline.
            const double Spread=Local?110.+39.*Open+16.*T:88.+22.*Open;
            double Rise=0,Reach=0,Roll=0;
            switch(Op)
            {
            case 0:  Reach=27.*(1.-Open); Roll=Punch*.35; break;
            case 1:  Rise=52.*T; break;
            case 2:  Rise=32.*Beat; Reach=58.*T; Roll=-Punch; break;
            case 3:  Rise=78.*T*T; Roll=-.17*Beat; break;
            case 4:  Roll=2.9*T; Rise=Side*36.*Beat; break;
            case 5:  Rise=-20.+40.*Open; Reach=14.*Beat; break;
            case 6:  Reach=24.*Punch; Roll=.23*(1.-T); break;
            case 7:  Roll=Open*.87; break;
            case 8:  Reach=37.*(1.-T); Rise=-33.*T; Roll=-Beat*.69; break;
            case 9:  Reach=65.*T; break;
            case 10: Rise=57.*T; Roll=Punch; break;
            case 11: Reach=43.*(1.-Open); break;
            case 12: Roll=-1.55*Open; break;
            case 13: Reach=44.*(1.-Open); Rise=-18.*T; break;
            }
            const V Center=Anchor+Face.RotateVector(Y*(Side*(Spread+Reach))+Z*(Rise+12.*Lead))*Unit;
            const V To=Center-Cam.Eye;
            const double Ahead=To|Look;
            const double Size=Unit*Weight*(Local?(Cam.Scoped?.69:1.):.86)*(1.+.13*Lead);
            const double Limit=Ahead*.061*Cam.Lens+46.*Size;
            if(!Local && (Ahead<=100. || (To-Look*Ahead).SizeSquared()<Limit*Limit)) Parts[I].Hide();
            else Parts[I].Place(Center,Face*FQuat(X,Side*Roll),V(Size));
        }
    }
};
}

struct FView
{
    static constexpr int Capacity=5;
    TWeakObjectPtr<USceneComponent> Root;
    Art::FEvent Events[Capacity];
    int Room=INDEX_NONE,Live=0;
};

void Reset(AVMState& S)
{
    if(!S.EvadeView) return;
    for(auto& E:S.EvadeView->Events) E.Stop(true);
    S.EvadeView.Reset();
}

namespace Art
{
void Prune(AVMState& S)
{
    if(S.EvadeView && (!S.Arena.IsValid() || !S.EvadeView->Root.IsValid() ||
        S.EvadeView->Room!=S.Run.Serial || S.EvadeView->Root.Get()!=S.Arena->GetRootComponent()))
        Reset(S);
}

void Emit(AVMState& S,const FCamera& Cam,int Op,V Start,V End,V Attack,bool Local)
{
    if(Op<0 || Op>=int(UE_ARRAY_COUNT(VM::Ops)) || Start.ContainsNaN() || End.ContainsNaN() ||
        Attack.ContainsNaN() || (!Local && V::DistSquared(Cam.Eye,End)>FMath::Square(4300.))) return;
    Prune(S);
    if(!S.Arena.IsValid() || !S.Arena->GetRootComponent()) return;
    if(!S.EvadeView)
    {
        S.EvadeView=MakeShared<FView>();
        S.EvadeView->Room=S.Run.Serial;
        S.EvadeView->Root=S.Arena->GetRootComponent();
    }
    auto& Pool=*S.EvadeView;
    FEvent* Chosen=nullptr;
    for(auto& E:Pool.Events)
    {
        if(Local && E.Local && E.Op!=INDEX_NONE){Chosen=&E;break;}
        if(E.Op==INDEX_NONE)
        {
            if(!Chosen || Chosen->Op!=INDEX_NONE) Chosen=&E;
            continue;
        }
        if(!E.Local && (!Chosen || (Chosen->Op!=INDEX_NONE && Chosen->Age<E.Age))) Chosen=&E;
    }
    if(!Chosen) return;
    if(Chosen->Op==INDEX_NONE) ++Pool.Live;
    else Chosen->Stop();
    Chosen->Op=Op;
    Chosen->Local=Local;
    Chosen->Age=0;
    Chosen->Start=Start;
    Chosen->End=End;
    Chosen->Attack=Attack;
    for(int I=0;I<3;++I) Chosen->Parts[I].Prepare(Pool.Root.Get(),Op,I==0?-1:I==1?1:0);
    Chosen->Pose(Cam);
}

void Advance(FView& Pool,const FCamera& Cam,double Dt)
{
    for(auto& E:Pool.Events)
    {
        if(E.Op==INDEX_NONE) continue;
        E.Age+=Dt;
        if(E.Age>=Life){E.Stop();--Pool.Live;}
        else E.Pose(Cam);
    }
}
}

void Show(AVMState& S,AVMPilot& P,int Op,FVector Start,FVector End,FVector Attack)
{
    if(S.GetNetMode()==NM_DedicatedServer || !FApp::CanEverRender()) return;
    if(const auto* Viewer=Cast<AVMPilot>(UGameplayStatics::GetPlayerPawn(&S,0)))
        Art::Emit(S,Art::Camera(*Viewer),Op,Start,End,Attack,Viewer==&P);
}

void Draw(AVMState& S,float Dt)
{
    Art::Prune(S);
    if(!S.EvadeView || !S.EvadeView->Live || Dt<=0) return;
    const auto* Viewer=Cast<AVMPilot>(UGameplayStatics::GetPlayerPawn(&S,0));
    if(!Viewer || (S.GetNetMode()==NM_Standalone && Viewer->Screen!=VM::None)) return;
    Art::Advance(*S.EvadeView,Art::Camera(*Viewer),Dt);
}

#if !UE_BUILD_SHIPPING
bool ArtTest(AVMState& S)
{
    using namespace Art;
    if(!S.Test || S.GetNetMode()!=NM_Standalone || !S.Arena.IsValid() || !S.Arena->GetRootComponent()) return false;
    TGuardValue<TSharedPtr<FView>> Prior(S.EvadeView,{});
    int Checks=0,Errors=0,Peak=0;
    auto Check=[&](bool Pass,const TCHAR* What)
    {
        ++Checks;
        if(!Pass)
        {
            ++Errors;
            UE_LOG(LogTemp,Error,TEXT("VM EVADE ART FAIL %s"),What);
        }
    };
    const V Eye=S.Level.Start+Z*164.,From=Eye+X*710.+Y*226.-Z*63.,To=From+Y*295.,Attack=From+X*800.;
    const FCamera Cam{Eye,FQuat::Identity,1.,1.,false},Still{Eye,FQuat::Identity,0.,1.,false};
    const FCamera Ads{Eye,FQuat::Identity,1.,.53,true},Back{Eye,FQuat(Z,UE_PI),1.,1.,false};
    Emit(S,Cam,-1,From,To,Attack,true);
    Emit(S,Cam,int(UE_ARRAY_COUNT(VM::Ops)),From,To,Attack,true);
    Emit(S,Cam,0,From,To+X*5500.,Attack,false);
    Check(!S.EvadeView,TEXT("invalid and distant events"));
    TWeakObjectPtr<UProceduralMeshComponent> First;
    TSet<uint32> Silhouettes;
    for(int Op=0;Op<int(UE_ARRAY_COUNT(VM::Ops));++Op)
    {
        Emit(S,Cam,Op,From,To,Attack,true);
        if(!S.EvadeView) return false;
        auto& Pool=*S.EvadeView;
        auto& E=Pool.Events[0];
        Advance(Pool,Cam,.11);
        int Total=0;
        bool Clear=true,Valid=true;
        uint32 Shape=0;
        for(int I=0;I<3;++I)
        {
            auto* Piece=E.Parts[I].Mesh.Get();
            if(!Piece || !Piece->IsRegistered() || !Piece->IsVisible() || Piece->GetNumSections()!=1 ||
                Piece->GetCollisionEnabled()!=ECollisionEnabled::NoCollision ||
                Piece->GetComponentTransform().ContainsNaN()){Valid=false;continue;}
            const auto* Section=Piece->GetProcMeshSection(0);
            if(!Section){Valid=false;continue;}
            Total+=Section->ProcIndexBuffer.Num()/3;
            for(const auto& Vertex:Section->ProcVertexBuffer)
            {
                if(Vertex.Position.ContainsNaN() || Vertex.Normal.ContainsNaN()) Valid=false;
                if(!I) Shape=HashCombineFast(Shape,GetTypeHash(Vertex.Position));
                const V Relative=Piece->GetComponentTransform().TransformPosition(Vertex.Position)-Eye;
                if(Relative.X<=0 || FMath::Abs(Relative.Y)<Relative.X*.085) Clear=false;
            }
        }
        Silhouettes.Add(Shape);
        Check(Valid && Total>0 && Total<540,TEXT("valid visible components"));
        Check(Clear,TEXT("sightlines"));
        Peak=FMath::Max(Total,Peak);
        auto* Main=E.Parts[0].Mesh.Get();
        if(!Main){Reset(S);return false;}
        Check(!Op || First.Get()==Main,TEXT("mesh reuse"));
        First=Main;
        const FTransform Pose=Main->GetComponentTransform();
        E.Pose(Ads);
        Check(Main->GetComponentScale().Y<Pose.GetScale3D().Y*.5,TEXT("limited ADS flash"));
        E.Pose(Still);
        const FTransform Fixed=Main->GetComponentTransform();
        Advance(Pool,Still,.1);
        Check(Fixed.Equals(Main->GetComponentTransform()),TEXT("reduced motion"));
        E.Pose(Cam);
        Check(!Pose.Equals(Main->GetComponentTransform()),TEXT("operator motion"));
        Advance(Pool,Cam,Life);
        Check(!Pool.Live && !Main->IsVisible(),TEXT("expiry"));
        Emit(S,Cam,Op,From,To,Attack,false);
        Check(Main->IsVisible() && V::DistSquared(Main->GetComponentLocation(),To)<160.*160.,TEXT("ally placement"));
        E.Pose(Back);
        for(const auto& Part:E.Parts)
            Check(Part.Mesh.IsValid() && !Part.Mesh->IsVisible(),TEXT("offscreen culling"));
        Advance(Pool,Back,Life);
    }
    Check(Silhouettes.Num()==int(UE_ARRAY_COUNT(VM::Ops)),TEXT("different silhouettes"));
    Emit(S,Cam,1,From,To,Attack,true);
    for(int I=0;I<FView::Capacity*2;++I) Emit(S,Cam,2,From,To,Attack,false);
    Check(S.EvadeView->Live==FView::Capacity && S.EvadeView->Events[0].Local,TEXT("bounded pool preserves local feedback"));
    S.EvadeView->Room=S.Run.Serial?0:1;
    Draw(S,.02f);
    Check(!S.EvadeView && (!First.IsValid() || !First->IsRegistered()),TEXT("room teardown"));
    UE_LOG(LogTemp,Display,TEXT("VM EVADE ART operators=%d checks=%d peak_triangles=%d errors=%d"),
        Silhouettes.Num(),Checks,Peak,Errors);
    Reset(S);
    return !Errors;
}
#endif
}
