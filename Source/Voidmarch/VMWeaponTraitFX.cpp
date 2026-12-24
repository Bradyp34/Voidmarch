#include "VMWeaponTraitFX.h"
#include "VMWeaponTrait.h"
#include "VMGame.h"
#include "VMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"

// One pool per visible arena, shared by all pilots. Repeated shots reuse the
// same two mesh sections. Only transforms change during an animation.
struct FVMTraitEffects
{
    struct FPulse
    {
        TWeakObjectPtr<UProceduralMeshComponent> Core,Accent;
        FVector At=FVector::ZeroVector,End=FVector::ZeroVector;
        int32 Gun=INDEX_NONE;
        float Age=0,Life=0;
    };
    static constexpr int32 Limit=8;
    TArray<FPulse,TInlineAllocator<Limit>> Pool;
    int32 Room=INDEX_NONE;
};

namespace VMWeaponTraitFX
{
namespace Art
{
using V=FVector;
using E=VMWeaponTrait::EEffect;
using FPulse=FVMTraitEffects::FPulse;
constexpr uint32 Dark=0x101029,White=0xffFFF6CF;
const V X(1,0,0),Y(0,1,0),Z(0,0,1);

V Ray(double Degrees)
{
    const double A=FMath::DegreesToRadians(Degrees);
    return Y*FMath::Cos(A)+Z*FMath::Sin(A);
}

// A folded brush stroke, with a luminous facet and a dark cut edge. The
// face of the fold looks down -X. Keep the center clear for the next shot.
void Stroke(FVMesh& M,V A,V B,double W,double Tip,uint32 Color,uint32 Rim=White)
{
    const V Across=(X^(B-A)).GetSafeNormal();
    const V L=Across*W,R=Across*Tip;
    const V U=A-X*(W*.52),T=B-X*(Tip*.52);
    const V P=A-L*.55,Q=B-R*.55;
    M.Quad(A+L,B+R,T,U,Color);
    M.Quad(U,T,Q,P,Rim);
    M.Quad(P,Q,B-R,A-L,Dark);
    M.Quad(A-L,B-R,B+R,A+L,Dark);
    M.Tri(A+L,U,A-L,Color);
    M.Tri(B-R,T,B+R,Color);
}

void Chip(FVMesh& M,V A,V B,double W,uint32 Color)
{
    const V Bend=FMath::Lerp(A,B,.32);
    Stroke(M,A,Bend,.2,W,Color);
    Stroke(M,Bend,B,W,.2,Color);
}

// The conductor has a local length of 100. Its X scale is always the real
// distance between contacts, independent of the animated fork thickness.
void Conductor(FVMesh& M,int Gun,uint32 Hue)
{
    V Last=V::ZeroVector;
    for(int J=1;J<=8;++J)
    {
        const double Sign=((J+Gun)&1)?-1.:1.;
        const V Next=J==8?X*100:X*(12.5*J)+Y*(Sign*(6+J%4))+Z*((J*Gun)%7-3);
        M.Tube(Last,Next,2.8,2.1,Hue,5);
        M.Tube(Last+Z*2,Next+Z*2,1.4,1.,White,4);
        if(J==2 || J==5)
        {
            const V Fork=Next+Y*(12*Sign)+X*6;
            M.Tube(Next,Fork,2.3,1.7,Hue,4);
            M.Tube(Fork,Fork+X*14-Y*(7*Sign),1.7,0,White,4);
        }
        Last=Next;
    }
}

void Carve(int Gun,FVMesh& M,FVMesh& Accent)
{
    const auto& Card=VMWeaponTrait::Info(Gun);
    const uint32 Hue=Card.Color|0xdd000000u,Edge=VM::Tints[VM::Guns[Gun].Element]|0x9f000000u;
    const int Spokes=5+Gun%3;
    const int Hooks=Card.Limit+(Card.Trigger==VMWeaponTrait::ETrigger::Hip?2:1);
    const int Prongs=Card.Limit==1?3:Card.Limit;
    const int Curls=2+VM::Guns[Gun].Family/2;
    const int Crystals=Card.Limit==1?6:(Card.Trigger==VMWeaponTrait::ETrigger::Moving?8:4);
    const double Phase=(Gun*13)%45;
    switch(Card.Effect)
    {
    case E::Burst:
        // Bomb petals and the sparks outrunning them.
        for(int I=0;I<Spokes;++I)
        {
            const V D=Ray(I*360./Spokes+Phase),Side=X^D;
            const double Size=85+((I*7+Gun)%4)*10;
            Chip(M,D*52,D*Size+Side*12,10,Hue);
            Stroke(M,D*65-Side*5,D*82-Side*19,4,.15,Edge);
            Chip(Accent,Ray(I*360./Spokes+Phase+24)*71,D*103+Side*38,3.8,Hue);
        }
        break;
    case E::Chain:
        // Hooked electrodes. The bolt itself spans the two world points.
        for(int I=0;I<Hooks;++I)
        {
            const V D=Ray(360.*I/Hooks+Phase),Side=X^D;
            const V Elbow=D*72+Side*12;
            Stroke(M,D*49-Side*4,Elbow,2,8,Hue);
            Stroke(M,Elbow,Elbow-Side*24,5,4,White,Hue);
            Stroke(M,Elbow-Side*24,D*100+Side*7,7,.2,Hue);
        }
        Conductor(Accent,Gun,Hue);
        break;
    case E::Pin:
        // Inward harpoons, then a second set of jaws closes on the barbs.
        for(int I=0;I<Prongs;++I)
        {
            const V D=Ray(45.+I*360./Prongs),Side=X^D;
            const V Hook=D*52;
            Stroke(M,D*(103+Gun%7),Hook,3,5,Hue);
            for(double S:{-1.,1.})
            {
                Stroke(M,D*71+Side*(S*16),Hook,.4,6,Edge);
                Stroke(Accent,D*93,D*80+Side*(S*31),6,2,Hue);
            }
        }
        break;
    case E::Pull:
        // Tapered curls, with fragments spiralling down the funnel.
        for(int I=0;I<Curls;++I)
        {
            const double Start=I*360./Curls+Phase;
            V Last=Ray(Start)*118;
            for(int J=1;J<=8;++J)
            {
                const V Next=Ray(Start+J*42./Curls)*(118-J*8.)-X*J;
                Stroke(M,Last,Next,.35+J,.75+J,Hue,J<5?Edge:White);
                Last=Next;
            }
            Chip(Accent,Ray(Start+14)*82,Ray(Start+47)*61,5,Edge);
            Chip(Accent,Ray(Start+40)*107,Ray(Start+50)*104,3,Hue);
        }
        break;
    case E::Shove:
        // Two broad waves separate horizontally, leaving broken speed lines.
        for(double S:{-1.,1.})
        {
            const V D=Y*S;
            for(double H:{-1.,1.})
            {
                Stroke(M,D*51+Z*(H*46),D*83,2,11,Hue);
                Stroke(Accent,D*77+Z*(H*38),D*104,1,7,Edge);
                Stroke(M,D*46+Z*(H*18),D*66+Z*(H*18),.3,3,Hue);
            }
            Chip(Accent,D*100,D*(121+Gun%9),3,Hue);
        }
        break;
    case E::Supply:
        // A fan of cartridges lifts above the enemy. Two plus marks follow.
        for(int I=-1;I<=1;++I)
        {
            const V D=Ray(90+I*(21.+Gun%5));
            const V P=D*(I?55.:66.);
            M.Tube(P,P+D*5,9,9,Edge,6);
            M.Tube(P+D*8,P+D*28,7,7,Hue,6);
            M.Tube(P+D*28,P+D*40,7,0,White,6);
        }
        for(double S:{-1.,1.})
        {
            const V C=Y*(S*65)+Z*44;
            Stroke(Accent,C-Z*13,C+Z*13,3,3,Hue);
            Stroke(Accent,C-Y*12-X,C+Y*12-X,3,3,Hue);
            Chip(Accent,Y*(S*78)+Z*2,Y*(S*82)+Z*35,2.6,Edge);
        }
        break;
    case E::Strike:
        // A long paired cut followed by a shorter crossing cut.
        for(double S:{-1.,1.})
        {
            const V A=Ray(43.+Gun%13)*S,B=X^A;
            Stroke(M,A*42,A*124+B*16,9,.2,Hue);
            Stroke(M,A*59-B*9,A*97-B*13,3,.3,Edge);
            Chip(Accent,B*42,B*98-A*16,7,Edge);
            const V C=A*89+B*5;
            Chip(Accent,C-B*18,C+B*17,3,Hue);
        }
        break;
    case E::Freeze:
        // A lone frost lance, a moving hailstorm and a close scatter shot
        // leave different crystal silhouettes, even with the same palette.
        for(int I=0;I<Crystals;++I)
        {
            const V D=Ray(360.*I/Crystals+30),Side=X^D;
            Chip(M,D*46,D*(I%2?87.:102.),6,Hue);
            for(double S:{-1.,1.}) Stroke(M,D*62,D*77+Side*(S*16),3.7,.2,Edge);
            Stroke(Accent,D*54,Ray(360.*(I+1)/Crystals+25)*54,3,1,Hue);
            Chip(Accent,D*103,D*(116+Gun%7),3.8,Hue);
        }
        break;
    }
}

struct FView
{
    V Eye,Forward;
    double Motion;
    bool Scoped;
};

FView Camera(AVMState& S)
{
    const auto* P=Cast<AVMPilot>(UGameplayStatics::GetPlayerPawn(&S,0));
    if(P) return {P->Origin(),P->GetControlRotation().Vector(),FMath::Clamp(double(P->Shake),0.,1.),P->Scoped};
    return {S.Level.Start,X,1.,false};
}

void Show(UProceduralMeshComponent* Part,bool Visible)
{
    if(Part && Part->IsVisible()!=Visible) Part->SetVisibility(Visible);
}

void Hide(FPulse& Shot)
{
    Show(Shot.Core.Get(),false);
    Show(Shot.Accent.Get(),false);
}

void Pose(FPulse& Shot,const FView& Cam)
{
    using namespace VMWeaponTrait;
    const E Kind=Info(Shot.Gun).Effect;
    const V Delta=Shot.At-Cam.Eye;
    const double Distance=Delta.Size();
    // Suppress close contact and off-camera markers. In particular a dash
    // through the hit point must never carry the facets across the lens.
    const bool Visible=(Delta|Cam.Forward)>98 && Distance<=10500;
    auto* Core=Shot.Core.Get();
    auto* Accent=Shot.Accent.Get();
    Show(Core,Visible);
    const double Age=Shot.Age/Shot.Life;
    const double T=FMath::Lerp(.34,Age,Cam.Motion);
    const double Ease=T*(2.-T);
    const double Attack=FMath::Min(T*3.,1.);
    const double Tail=FMath::SmoothStep(.62,1.,T);
    if(Visible)
    {
        const FQuat Facing=Delta.Rotation().Quaternion();
        // The replicated impact is the creature center, as much as 64 cm
        // inside a bulwark. Lift the stroke to the camera-facing shell.
        const V Center=Shot.At-Facing.GetAxisX()*FMath::Min(62.,Distance*.21);
        const double Scale=FMath::Min(Distance*(Cam.Scoped?.00068:.00094),FMath::Clamp(Distance*.0005,.59,1.45));
        double A=1.,B=1.,Rot=0.,Twist=0.,Lift=0.;
        switch(Kind)
        {
        case E::Burst: A=.68+.48*Ease; B=.84+.62*Ease; Rot=.16*Ease; break;
        case E::Chain: A=.75+.41*Attack-.28*Tail; Rot=-.39*Ease; break;
        case E::Pin: A=1.23-.34*Attack; B=1.36-.48*Ease; Twist=.25*(1.-Attack); break;
        case E::Pull: A=1.33-.49*Ease; B=1.42-.69*Ease; Rot=1.54*Ease; Twist=2.35*Ease; break;
        case E::Shove: A=.74+.54*Ease; B=.77+.68*Ease; break;
        case E::Supply: A=.91+.1*Attack; B=.85+.28*Ease; Lift=54*Ease; break;
        case E::Strike: A=.67+.55*Attack; B=.85+.33*Ease; Rot=.26*(1.-Attack); Twist=.65*(1.-Ease); break;
        case E::Freeze: A=.7+.36*Attack; B=.62+.49*Ease; Twist=.52*(1.-Attack); break;
        }
        const V Hub=Center+Facing.GetAxisZ()*(Lift*Scale);
        const double Size=Scale*(1.-.17*Tail);
        Core->SetWorldTransform(FTransform(Facing*FQuat(X,Rot),Hub,V(Size*A)));
        if(Kind!=E::Chain)
        {
            Show(Accent,true);
            Accent->SetWorldTransform(FTransform(Facing*FQuat(X,Twist),Hub-Facing.GetAxisX()*(7*Size),V(Size*B)));
        }
    }
    if(Kind!=E::Chain)
    {
        if(!Visible) Show(Accent,false);
        return;
    }
    // Keep both ends fixed even as the viewer strafes. Clip lightning at
    // the near plane if a player runs between the two enemies.
    V A=Shot.At,B=Shot.End;
    const double NearA=((A-Cam.Eye)|Cam.Forward)-112.,NearB=((B-Cam.Eye)|Cam.Forward)-112.;
    if(NearA<0 && NearB>0) A+=(B-A)*(-NearA/(NearB-NearA));
    if(NearB<0 && NearA>0) B+=(A-B)*(-NearB/(NearA-NearB));
    const double Length=(B-A).Size();
    const bool Bridge=(NearA>0 || NearB>0) && Length>18 && Length<2200 && Distance<10500;
    Show(Accent,Bridge);
    if(!Bridge) return;
    const double Width=FMath::Clamp(FMath::Min(V::Dist(Cam.Eye,A),V::Dist(Cam.Eye,B))*.0016,.31,1.8)*
        (1.-.77*T)*FMath::Min(1.,Length/150.);
    const FQuat Axis=(B-A).Rotation().Quaternion();
    Accent->SetWorldTransform(FTransform(Axis*FQuat(X,.45*FMath::Sin(T*14.)),A,V(Length*.01,Width,Width)));
}

bool Start(AVMState& S,int32 Gun,V At,V End,const FView& View)
{
    if(Gun<0 || Gun>=int32(UE_ARRAY_COUNT(VM::Guns)) || At.ContainsNaN() || End.ContainsNaN() ||
        !S.Arena.IsValid() || !S.Arena->GetRootComponent()) return false;
    if(S.TraitEffects && S.TraitEffects->Room!=S.Run.Serial) Reset(S);
    if(!S.TraitEffects)
    {
        S.TraitEffects=MakeShared<FVMTraitEffects>();
        S.TraitEffects->Room=S.Run.Serial;
    }
    auto& Pool=S.TraitEffects->Pool;
    auto* Slot=Pool.FindByPredicate([Gun](const FPulse& Item){return Item.Life<=0 && Item.Gun==Gun;});
    if(!Slot) Slot=Pool.FindByPredicate([](const FPulse& Item){return Item.Life<=0;});
    if(!Slot)
    {
        if(Pool.Num()==FVMTraitEffects::Limit) return false;
        Slot=&Pool.AddDefaulted_GetRef();
    }
    if(Slot->Gun!=Gun || !Slot->Core.IsValid() || !Slot->Accent.IsValid())
    {
        FVMesh Main,Detail;
        Carve(Gun,Main,Detail);
        auto Install=[&](FVMesh& Geometry,TWeakObjectPtr<UProceduralMeshComponent>& Part)
        {
            if(!Part.IsValid()) Part=Geometry.Attach(S.Arena->GetRootComponent(),false);
            else Geometry.Apply(Part.Get());
        };
        Install(Main,Slot->Core);
        Install(Detail,Slot->Accent);
    }
    Slot->Gun=Gun;
    Slot->At=At;
    Slot->End=End;
    Slot->Age=0;
    const auto Kind=VMWeaponTrait::Info(Gun).Effect;
    Slot->Life=Kind==E::Chain?.24f:Kind==E::Freeze || Kind==E::Supply?.45f:.34f;
    Pose(*Slot,View);
    return true;
}
}

void Spawn(AVMState& S,int32 Gun,FVector At,FVector End)
{
    if(S.GetNetMode()==NM_DedicatedServer || !FApp::CanEverRender()) return;
    Art::Start(S,Gun,At,End,Art::Camera(S));
}

void Reset(AVMState& S)
{
    if(!S.TraitEffects) return;
    for(auto& Shot:S.TraitEffects->Pool)
        for(auto Part:{Shot.Core,Shot.Accent}) if(Part.IsValid()) Part->DestroyComponent();
    S.TraitEffects.Reset();
}

void Tick(AVMState& S,float Dt)
{
    if(!S.TraitEffects) return;
    if(S.Run.Serial!=S.TraitEffects->Room || !S.Arena.IsValid())
    {
        Reset(S);
        return;
    }
    if(Dt<=0) return;
    const auto Cam=Art::Camera(S);
    for(auto& Shot:S.TraitEffects->Pool)
    {
        if(Shot.Life<=0) continue;
        Shot.Age+=Dt;
        if(Shot.Age>=Shot.Life || !Shot.Core.IsValid() || !Shot.Accent.IsValid())
        {
            Art::Hide(Shot);
            Shot.Life=0;
        }
        else Art::Pose(Shot,Cam);
    }
}

#if !UE_BUILD_SHIPPING
bool Test(AVMState& S)
{
    using namespace Art;
    if(!S.Test || S.GetNetMode()!=NM_Standalone || !S.Arena.IsValid()) return false;
    TGuardValue<TSharedPtr<FVMTraitEffects>> Saved(S.TraitEffects,TSharedPtr<FVMTraitEffects>());
    int Checks=0,Errors=0,Peak=0,Mask=0;
    const V Origin=S.Level.Start+V(0,0,145),At=Origin+X*1100,End=At+V(61,213,40);
    const FView View{Origin,X,1.,false};
    auto Check=[&](bool Ok,int Id,const TCHAR* What)
    {
        ++Checks;
        if(Ok) return;
        ++Errors;
        UE_LOG(LogTemp,Error,TEXT("VM WEAPON FX FAIL gun=%d %s"),Id,What);
    };
    auto Triangles=[](UProceduralMeshComponent* Part,bool Hollow)
    {
        if(!Part || !Part->IsRegistered() || Part->GetCollisionEnabled()!=ECollisionEnabled::NoCollision ||
            !Part->IsVisible() || Part->GetNumSections()!=1 || Part->GetComponentTransform().ContainsNaN()) return 0;
        const auto* Section=Part->GetProcMeshSection(0);
        if(!Section) return 0;
        for(const auto& Vertex:Section->ProcVertexBuffer)
        {
            const auto& P=Vertex.Position;
            if(P.ContainsNaN() || Vertex.Normal.ContainsNaN() ||
                (Hollow && P.Y*P.Y+P.Z*P.Z<32.*32.)) return 0;
        }
        return Section->ProcIndexBuffer.Num()/3;
    };
    constexpr int Count=UE_ARRAY_COUNT(VM::Guns);
    Check(!Start(S,-1,At,End,View) && !Start(S,Count,At,End,View) && !S.TraitEffects,-1,TEXT("invalid id"));
    TWeakObjectPtr<UProceduralMeshComponent> Core,Accent;
    for(int Gun=0;Gun<Count;++Gun)
    {
        const E Kind=VMWeaponTrait::Info(Gun).Effect;
        Mask|=1<<int(Kind);
        const bool Chain=Kind==E::Chain;
        if(!Start(S,Gun,At,Chain?End:At,View)){Check(false,Gun,TEXT("start"));break;}
        auto& Shot=S.TraitEffects->Pool[0];
        if(!Shot.Core.IsValid() || !Shot.Accent.IsValid()){Check(false,Gun,TEXT("mesh"));break;}
        if(Gun) Check(Core==Shot.Core && Accent==Shot.Accent,Gun,TEXT("component reuse"));
        Core=Shot.Core;
        Accent=Shot.Accent;
        const int Main=Triangles(Core.Get(),true),Detail=Triangles(Accent.Get(),!Chain);
        Check(Main>0 && Detail>0,Gun,TEXT("hollow and collision free"));
        Peak=FMath::Max(Peak,Main+Detail);
        const FTransform Before=Core->GetComponentTransform();
        Shot.Age=Shot.Life*.48f;
        Pose(Shot,View);
        Check(!Before.Equals(Core->GetComponentTransform()),Gun,TEXT("animation"));
        if(Chain)
        {
            Check(Accent->GetComponentLocation().Equals(At,.1) &&
                Accent->GetComponentTransform().TransformPosition(X*100).Equals(End,.1),Gun,TEXT("chain anchors"));
            Pose(Shot,{At,Y,1.,false});
            Check(Accent->IsVisible() && Accent->GetComponentLocation().Y>=At.Y+111.,Gun,TEXT("clipped conductor"));
        }
        const FView Still{Origin,X,0.,true};
        Pose(Shot,Still);
        const auto Frozen=Core->GetComponentTransform(),Fixed=Accent->GetComponentTransform();
        Shot.Age=Shot.Life*.85f;
        Pose(Shot,Still);
        Check(Frozen.Equals(Core->GetComponentTransform()) && Fixed.Equals(Accent->GetComponentTransform()),
            Gun,TEXT("reduced motion"));
        Pose(Shot,{End,X,1.,false});
        Check(!Core->IsVisible() && !Accent->IsVisible(),Gun,TEXT("near plane"));
        Pose(Shot,View);
        Tick(S,.6f);
        Check(Shot.Life<=0 && !Core->IsVisible() && !Accent->IsVisible(),Gun,TEXT("expiry"));
    }
    Check(Mask==255 && Peak>0 && Peak<=620,-1,TEXT("effect coverage and geometry budget"));
    for(int Id=0;Id<FVMTraitEffects::Limit;++Id) Check(Start(S,Id,At,End,View),Id,TEXT("active pool"));
    Check(!Start(S,Count-1,At,End,View),-1,TEXT("overflow"));
    if(S.TraitEffects) S.TraitEffects->Room=S.Run.Serial?0:1;
    Tick(S,.01f);
    Check(!S.TraitEffects && (!Core.IsValid() || !Core->IsRegistered()),-1,TEXT("room change"));
    Reset(S);
    UE_LOG(LogTemp,Display,TEXT("VM WEAPON FX guns=%d checks=%d peak_triangles=%d errors=%d"),Count,Checks,Peak,Errors);
    return !Errors;
}
#endif
}
