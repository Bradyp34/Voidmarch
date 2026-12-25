#include "VMLinkFX.h"
#include "VMGame.h"
#include "VMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"

// Two animated layers for each impact, plus a reusable bridge for lightning.
// The pool belongs to the local arena so co-op shots share the same budget.
struct FVMLinkEffects
{
    using FPart=TWeakObjectPtr<UProceduralMeshComponent>;
    struct FImpact
    {
        FPart Shell,Trail,Bolt;
        FVector At=FVector::ZeroVector,End=FVector::ZeroVector;
        float Age=0,Life=0;
        int32 Element=INDEX_NONE;
    };
    static constexpr int32 Limit=6;
    int32 Room=INDEX_NONE;
    TArray<FImpact,TInlineAllocator<Limit>> Pool;
};

namespace VMLinkFX
{
namespace Art
{
using V=FVector;
using FPart=FVMLinkEffects::FPart;
using FImpact=FVMLinkEffects::FImpact;
const V X(1,0,0),Y(0,1,0),Z(0,0,1);
constexpr uint32 Ink=0x15112A,Foil=0xCAFFF7D7;

V Ray(double Angle)
{
    const double A=FMath::DegreesToRadians(Angle);
    return Y*FMath::Cos(A)+Z*FMath::Sin(A);
}

// A ridge with one polished bevel and an inked edge. The local X axis
// points away from each viewer. All arcs leave room for the enemy's eye.
void Fold(FVMesh& M,V A,V B,double W,double Tip,uint32 Face,uint32 Light=Foil)
{
    const V Side=(X^(B-A)).GetSafeNormal();
    const V L=Side*W,R=Side*Tip;
    const V U=A-X*(.7*W)-L*.3,T=B-X*(.7*Tip)-R*.3;
    M.Quad(A+L,B+R,T,U,Face);
    M.Quad(U,T,B-R*.76,A-L*.76,Light);
    M.Quad(A-L*.76,B-R*.76,B-R,A-L,Ink);
    M.Quad(A-L,B-R,B+R,A+L,Ink);
    M.Tri(A+L,U,A-L,Face);
    M.Tri(B-R,T,B+R,Light);
}

void Spike(FVMesh& M,V A,V B,double Width,uint32 Face,uint32 Edge=Foil)
{
    const V Neck=FMath::Lerp(A,B,.31)-X*Width;
    Fold(M,A,Neck,.4,Width,Face,Edge);
    Fold(M,Neck,B,Width,.3,Face,Edge);
}

void Forge(int32 Element,FVMesh& Shell,FVMesh& Trail)
{
    const uint32 Tint=0xAF000000|VM::Tints[Element];
    switch(Element)
    {
    case VM::Kinetic:
        // Broad pressure ridges split along the lines of eight ejected slugs.
        for(int I=0;I<8;++I)
        {
            const double A=I*45.;
            const V D=Ray(A);
            const V Peak=D*84-X*12.;
            Fold(Shell,Ray(A-20)*70.,Peak,1.,8.,Tint);
            Fold(Shell,Peak,Ray(A+20)*70.,8.,1.,Tint);
            Fold(Shell,Ray(A-13)*55.,Ray(A+13)*55.,2.,2.,0xBA91D3FF);
            Spike(Trail,D*82.,D*(I%2?119.:146.)+X*18.,I%2?4.:8.,Tint);
            const V F=Ray(A+9);
            Fold(Trail,F*91.,F*113.,2.7,.3,Foil,Tint);
        }
        break;
    case VM::Shock:
        for(int I=0;I<5;++I)
        {
            const V D=Ray(90.+I*72),T=X^D;
            const V A=D*41.+T*5.,B=D*77.-T*18.-X*8.,C=D*72.+T*10.-X*9.;
            Fold(Shell,A,B,3.,8.,Tint);
            Fold(Shell,B,C,7.,5.,0xffED991A);
            Fold(Shell,C,D*(I%2?133.:111.)-T*10.,8.,.25,Tint);
            Fold(Trail,B,B-T*20.+D*9.,3.,2.,Tint);
            Fold(Trail,B-T*20.+D*9.,B-T*22.+D*30.,2.,.3,Foil,Tint);
            Spike(Trail,C+T*18.,C+T*31.+D*21.,3.5,0xDBFF9F16);
        }
        break;
    case VM::Heat:
        // The flames bend back toward the updraft. Embers lift independently.
        for(double S:{-1.,1.})
        {
            const V Side=Y*S;
            for(int I=0;I<3;++I)
            {
                const V Base=Side*(54.+I*23.)-Z*(67.-I*7.)+X*(I*10.);
                const V Bend=Base+Side*15.+Z*(46.+I*8.)-X*15.;
                const V Waist=Bend-Side*17.+Z*28.;
                const V Tip=Waist+Side*(I==1?21.:10.)+Z*(95.-I*24.+6.*S);
                Fold(Shell,Base,Bend,2.,17.,0xC0DA3036,0xFFF98819);
                Fold(Shell,Bend,Waist,17.,12.,Tint,0xFFFFCB57);
                Fold(Shell,Waist,Tip,12.,.4,Tint,Foil);
                Spike(Trail,Tip-Z*18.+Side*7.,Tip+Z*(14.+11.*I),4.,0xFFFFBA26);
                Spike(Trail,Bend+Side*18.,Bend+Side*29.+Z*26.,3.7,Tint);
            }
            Fold(Shell,Side*6.-Z*69.,Side*60.-Z*47.,.45,6.,Tint);
        }
        break;
    case VM::Cold:
        // Alternating spear lengths and paired facet branches form a crown.
        for(int I=0;I<7;++I)
        {
            const V D=Ray(90.+I*360./7.),T=X^D;
            const double Length=!I?148.:(I%2?105.:125.);
            const V Base=D*47.,Tip=D*Length+X*(I%2?18.:-9.);
            Spike(Shell,Base,Tip,12.,0xA355B4F9,Tint);
            for(double S:{-1.,1.})
                Spike(Shell,D*68.-X*8.,D*(Length*.75)+T*(S*20.),5.3,Tint);
            Spike(Trail,D*74.+T*31.,D*93.+T*48.,4.2,0xE5EAFFFF,Tint);
        }
        break;
    case VM::Toxic:
        // Hooked pods open around the target, shedding sap and healing motes.
        for(int I=0;I<5;++I)
        {
            const V D=Ray(90.+I*72.),T=X^D;
            const V Base=D*49.,C=D*89.-X*10.;
            for(double S:{-1.,1.})
            {
                const V Bend=C+T*(S*21.);
                Fold(Shell,Base,Bend,1.,10.,0x7458CC5D,Tint);
                Fold(Shell,Bend,D*119.+T*9.,10.,.4,Tint);
                Spike(Shell,Bend,Bend+T*(S*15.)+D*17.,4.,Tint);
            }
            Spike(Shell,C-D*17.,C+D*12.,7.,0x8CC4F628);
            Spike(Trail,D*113.-T*40.,D*125.-T*42.,4.5,Tint);
        }
        for(double S:{-1.,1.})
        {
            const V Hub=Y*(109.*S)+Z*38.;
            Fold(Trail,Hub-Z*16.,Hub+Z*16.,4.6,4.6,Tint);
            Fold(Trail,Hub-Y*16.-X,Hub+Y*16.-X,4.6,4.6,Tint);
        }
        break;
    case VM::Void:
        // Three curved arms spiral into the dark central opening. Alternating
        // bright and shaded bevels keep the rotation visible in silhouette.
        for(int I=0;I<3;++I)
        {
            const double Angle=I*120.;
            V Prev=Ray(Angle)*155.+X*23.;
            for(int J=1;J<=11;++J)
            {
                const V Next=Ray(Angle+J*14.)*(155.-J*10.)+X*(23.-J*4.);
                const double W=.4+J*1.03;
                Fold(Shell,Prev,Next,W-1.,W,J<7?0x947F3DD8:Tint,J<7?Tint:0xDEFFE8FF);
                Prev=Next;
            }
            Spike(Trail,Ray(Angle+10.)*114.,Ray(Angle+39.)*86.,6.,Tint);
            Spike(Trail,Ray(Angle+51.)*127.,Ray(Angle+78.)*114.,3.5,0xBCD982FF);
            Spike(Trail,Ray(Angle+86.)*81.,Ray(Angle+117.)*61.,4.,0xE96A66FF);
        }
        break;
    }
}

// The local X extent is 100. Scale just that axis to connect moving views
// of the exact world-space contacts without stretching the bolt thickness.
void Lightning(FVMesh& Bolt)
{
    V P=V::ZeroVector;
    for(int I=1;I<=10;++I)
    {
        const double S=(I%2)?1.:-1.;
        const V Q=I==10?X*100.:X*(I*10.)+Y*(S*(5.+I%3))+Z*((I*7)%13-6);
        Bolt.Tube(P,Q,3.2,2.3,0xFBFFBE1F,4);
        Bolt.Tube(P+Z*2.,Q+Z*2.,1.7,1.1,Foil,4);
        if(I==3 || I==6)
        {
            const V Fork=Q+Y*(11.*S)+X*10.;
            Bolt.Tube(Q,Fork,2.,1.4,0xFFFBDC42,4);
            Bolt.Tube(Fork,Fork+X*16.-Y*(6.*S),1.4,0,Foil,4);
        }
        P=Q;
    }
}

struct FView
{
    V Eye,Forward;
    double Motion;
    bool ADS;
};

FView Camera(AVMState& S)
{
    const auto* P=Cast<AVMPilot>(UGameplayStatics::GetPlayerPawn(&S,0));
    if(P) return {P->Origin(),P->GetControlRotation().Vector(),FMath::Clamp(double(P->Shake),0.,1.),P->Scoped};
    return {S.Level.Start,X,1.,false};
}

void Show(const FPart& Part,bool bOn)
{
    if(Part.IsValid() && Part->IsVisible()!=bOn) Part->SetVisibility(bOn);
}

void Bridge(const FImpact& Hit,const FView& View,double T)
{
    if(!Hit.Bolt.IsValid()) return;
    V A=Hit.At,B=Hit.End;
    const double DA=((A-View.Eye)|View.Forward)-145.,DB=((B-View.Eye)|View.Forward)-145.;
    if(DA<0 && DB>0) A=FMath::Lerp(A,B,-DA/(DB-DA));
    if(DB<0 && DA>0) B=FMath::Lerp(B,A,-DB/(DA-DB));
    const double Span=V::Dist(A,B);
    const bool On=Hit.Element==VM::Shock && (DA>0 || DB>0) && Span>15 && Span<3000;
    Show(Hit.Bolt,On);
    if(!On) return;
    const double Depth=FMath::Min(V::Dist(A,View.Eye),V::Dist(B,View.Eye));
    const double Width=FMath::Clamp(Depth*.0015,.26,1.9)*FMath::Min(1.,Span/130.)*(1.-.77*T);
    const FQuat Axis=(B-A).Rotation().Quaternion()*FQuat(X,.5*FMath::Sin(16.*T));
    Hit.Bolt->SetWorldTransform(FTransform(Axis,A,V(Span*.01,Width,Width)));
}

void Pose(FImpact& Hit,const FView& View)
{
    const V Delta=Hit.At-View.Eye;
    const double T=FMath::Lerp(.36,double(Hit.Age/Hit.Life),View.Motion);
    const double Dist=Delta.Size();
    const bool Visible=(Delta|View.Forward)>128. && Dist<11000.;
    Show(Hit.Shell,Visible);
    Show(Hit.Trail,Visible);
    Bridge(Hit,View,T);
    if(!Visible) return;
    const FQuat Aim=Delta.Rotation().Quaternion();
    const V Center=Hit.At-Aim.GetAxisX()*FMath::Min(69.,Dist*.21);
    const double Ease=T*(2.-T),Rise=FMath::SmoothStep(0.,.33,T),Fade=FMath::SmoothStep(.68,1.,T);
    // Cap angular size for close impacts, especially through a magnified sight.
    const double Size=FMath::Min(Dist*(View.ADS?.00062:.00112),FMath::Clamp(Dist*.00057,.76,1.44));
    double Body=1.,Trail=1.,Twist=0.,Spin=0.,Height=1.,Lift=0.;
    switch(Hit.Element)
    {
    case VM::Kinetic:
        Body=.52+1.07*Ease; Trail=.57+1.09*Rise; Height=.68+.27*Rise; break;
    case VM::Shock:
        Body=.73+.38*Rise; Trail=.75+.55*Ease; Twist=.31*Ease; Spin=-.68*Ease; break;
    case VM::Heat:
        Body=.74+.39*Rise; Trail=.76+.26*Ease; Height=.47+.62*Ease; Lift=T*77.; break;
    case VM::Cold:
        Body=.64+.48*Rise; Trail=.8+.52*Ease; Twist=.35*(1.-Rise); Spin=.68*Ease; break;
    case VM::Toxic:
        Body=.52+.49*Rise; Trail=.72+.34*Ease; Twist=-.48*Ease; Lift=T*66.; break;
    case VM::Void:
        Body=1.3-.6*Ease; Trail=1.54-.96*Ease; Twist=2.21*Ease; Spin=3.79*Ease; break;
    }
    const double Scale=Size*(1.-.21*Fade);
    Hit.Shell->SetWorldTransform(FTransform(Aim*FQuat(X,Twist),Center,V(1.,1.,Height)*(Scale*Body)));
    const V Hub=Center+(Aim.GetAxisZ()*Lift-Aim.GetAxisX()*15.)*Scale;
    Hit.Trail->SetWorldTransform(FTransform(Aim*FQuat(X,Spin),Hub,V(Scale*Trail)));
}

bool Start(AVMState& S,int32 Element,V At,V End,const FView& View)
{
    if(Element<VM::Kinetic || Element>VM::Void || At.ContainsNaN() || End.ContainsNaN() ||
       !S.Arena.IsValid() || !S.Arena->GetRootComponent()) return false;
    if(S.LinkEffects && S.LinkEffects->Room!=S.Run.Serial) Reset(S);
    if(!S.LinkEffects)
    {
        S.LinkEffects=MakeShared<FVMLinkEffects>();
        S.LinkEffects->Room=S.Run.Serial;
    }
    auto& Pool=S.LinkEffects->Pool;
    auto* Hit=Pool.FindByPredicate([Element](const FImpact& H){return H.Life<=0 && H.Element==Element;});
    if(!Hit) Hit=Pool.FindByPredicate([](const FImpact& H){return H.Life<=0;});
    if(!Hit)
    {
        if(Pool.Num()==FVMLinkEffects::Limit) return false;
        Hit=&Pool.AddDefaulted_GetRef();
    }
    auto* Root=S.Arena->GetRootComponent();
    if(Hit->Element!=Element || !Hit->Shell.IsValid() || !Hit->Trail.IsValid())
    {
        FVMesh Shell,Trail;
        Forge(Element,Shell,Trail);
        auto Mount=[&](FPart& Part,FVMesh& Model)
        {
            if(Part.IsValid()) Model.Apply(Part.Get());
            else Part=Model.Attach(Root,false);
        };
        Mount(Hit->Shell,Shell);
        Mount(Hit->Trail,Trail);
    }
    if(Element==VM::Shock && !Hit->Bolt.IsValid() && !At.Equals(End,15.))
    {
        FVMesh Bolt;
        Lightning(Bolt);
        Hit->Bolt=Bolt.Attach(Root,false);
    }
    constexpr float Durations[]={.37f,.32f,.53f,.48f,.56f,.49f};
    static_assert(UE_ARRAY_COUNT(Durations)==UE_ARRAY_COUNT(VM::Tints));
    Hit->At=At;
    Hit->End=End;
    Hit->Element=Element;
    Hit->Life=Durations[Element];
    Hit->Age=0;
    Pose(*Hit,View);
    return true;
}
}

void Spawn(AVMState& S,int32 Element,FVector At,FVector End)
{
    if(S.GetNetMode()==NM_DedicatedServer || !FApp::CanEverRender()) return;
    Art::Start(S,Element,At,End,Art::Camera(S));
}

void Reset(AVMState& S)
{
    if(!S.LinkEffects) return;
    for(auto& Hit:S.LinkEffects->Pool)
        for(const auto& Part:{Hit.Shell,Hit.Trail,Hit.Bolt}) if(Part.IsValid()) Part->DestroyComponent();
    S.LinkEffects.Reset();
}

void Tick(AVMState& S,float Dt)
{
    if(!S.LinkEffects) return;
    if(!S.Arena.IsValid() || S.Run.Serial!=S.LinkEffects->Room) {Reset(S);return;}
    if(Dt<=0) return;
    const auto View=Art::Camera(S);
    for(auto& Hit:S.LinkEffects->Pool)
    {
        if(Hit.Life<=0) continue;
        Hit.Age+=Dt;
        if(Hit.Age>=Hit.Life || !Hit.Shell.IsValid() || !Hit.Trail.IsValid())
        {
            Hit.Life=0;
            for(const auto& Part:{Hit.Shell,Hit.Trail,Hit.Bolt}) Art::Show(Part,false);
        }
        else Art::Pose(Hit,View);
    }
}

#if !UE_BUILD_SHIPPING
float VisibleAge(const AVMState& S,int32 Element)
{
    if(S.LinkEffects)
        for(const auto& Hit:S.LinkEffects->Pool)
            if(Hit.Element==Element && Hit.Shell.IsValid() && Hit.Shell->IsRegistered() && Hit.Shell->IsVisible() &&
               Hit.Trail.IsValid() && Hit.Trail->IsRegistered() && Hit.Trail->IsVisible()) return Hit.Age;
    return -1.f;
}

bool Test(AVMState& S)
{
    using namespace Art;
    if(!S.Test || S.GetNetMode()!=NM_Standalone || !S.Arena.IsValid()) return false;
    TGuardValue<TSharedPtr<FVMLinkEffects>> Saved(S.LinkEffects,TSharedPtr<FVMLinkEffects>());
    const V Eye=S.Level.Start+Z*151.,At=Eye+X*1350.,End=At+Y*310.+Z*17.;
    const FView View{Eye,X,1.,false};
    int32 Checks=0,Errors=0,Peak=0;
    auto Check=[&](bool Pass,int32 Id,const TCHAR* Reason)
    {
        ++Checks;
        if(Pass) return;
        ++Errors;
        UE_LOG(LogTemp,Error,TEXT("VM LINK FX FAIL element=%d %s"),Id,Reason);
    };
    auto Triangles=[](const FPart& Part,bool Hollow)
    {
        if(!Part.IsValid() || !Part->IsRegistered() || !Part->IsVisible() || Part->GetNumSections()!=1 ||
           Part->GetCollisionEnabled()!=ECollisionEnabled::NoCollision || Part->GetComponentTransform().ContainsNaN()) return 0;
        const auto* Section=Part->GetProcMeshSection(0);
        if(!Section) return 0;
        for(const auto& Vertex:Section->ProcVertexBuffer)
        {
            const auto& P=Vertex.Position;
            if(P.ContainsNaN() || Vertex.Normal.ContainsNaN() || (Hollow && P.Y*P.Y+P.Z*P.Z<32.*32.)) return 0;
        }
        return Section->ProcIndexBuffer.Num()/3;
    };
    Check(!Start(S,-1,At,At,View) && !Start(S,VM::Void+1,At,At,View) && !S.LinkEffects,-1,TEXT("invalid elements"));
    FPart Shell,Trail,Bolt;
    for(int32 Id=VM::Kinetic;Id<=VM::Void;++Id)
    {
        const bool Chain=Id==VM::Shock;
        if(!Start(S,Id,At,Chain?End:At,View)){Check(false,Id,TEXT("create"));break;}
        auto& Hit=S.LinkEffects->Pool[0];
        if(Id) Check(Hit.Shell==Shell && Hit.Trail==Trail,Id,TEXT("reuse"));
        Shell=Hit.Shell;
        Trail=Hit.Trail;
        Bolt=Hit.Bolt;
        const int32 Body=Triangles(Shell,true),Sparks=Triangles(Trail,true),Arc=Triangles(Bolt,false);
        Check(Body>0 && Sparks>0 && (Chain?Arc>0:Arc==0),Id,TEXT("registered hollow meshes"));
        Peak=FMath::Max(Peak,Body+Sparks+Arc);
        if(!Shell.IsValid() || !Trail.IsValid()) break;
        const auto Before=Shell->GetComponentTransform();
        Hit.Age=Hit.Life*.46f;
        Pose(Hit,View);
        Check(!Before.Equals(Shell->GetComponentTransform()),Id,TEXT("animates"));
        if(Chain && Bolt.IsValid())
        {
            Check(Bolt->GetComponentLocation().Equals(At,.1) &&
                Bolt->GetComponentTransform().TransformPosition(X*100.).Equals(End,.1),Id,TEXT("bolt endpoints"));
            Pose(Hit,{At,Y,1.,false});
            Check(Bolt->IsVisible() && Bolt->GetComponentLocation().Y>=At.Y+144.,Id,TEXT("near-plane clipping"));
        }
        const FView Still{Eye,X,0.,true};
        Pose(Hit,Still);
        const auto Fixed=Shell->GetComponentTransform(),FixedTrail=Trail->GetComponentTransform();
        Hit.Age=Hit.Life*.8f;
        Pose(Hit,Still);
        Check(Fixed.Equals(Shell->GetComponentTransform()) && FixedTrail.Equals(Trail->GetComponentTransform()),
            Id,TEXT("reduced motion"));
        Pose(Hit,{At,X,1.,true});
        Check(!Shell->IsVisible() && !Trail->IsVisible() && (!Bolt.IsValid() || !Bolt->IsVisible()),Id,TEXT("point blank"));
        Pose(Hit,View);
        Tick(S,1.f);
        Check(!Shell->IsVisible() && !Trail->IsVisible() && (!Bolt.IsValid() || !Bolt->IsVisible()) && Hit.Life<=0,Id,TEXT("expiry"));
    }
    Check(Peak>0 && Peak<=800,-1,TEXT("triangle budget"));
    for(int I=0;I<FVMLinkEffects::Limit;++I)
        Check(Start(S,VM::Shock,At,At,View),I,TEXT("simultaneous shots"));
    Check(!Start(S,VM::Cold,At,At,View) && (!Bolt.IsValid() || !Bolt->IsVisible()),-1,TEXT("pool limit and single hit"));
    if(S.LinkEffects) S.LinkEffects->Room=S.Run.Serial?0:1;
    Tick(S,0);
    Check(!S.LinkEffects && (!Shell.IsValid() || !Shell->IsRegistered()) &&
        (!Bolt.IsValid() || !Bolt->IsRegistered()),-1,TEXT("room cleanup"));
    Reset(S);
    UE_LOG(LogTemp,Display,TEXT("VM LINK FX elements=6 checks=%d peak_triangles=%d errors=%d"),Checks,Peak,Errors);
    return !Errors;
}
#endif
}
