#include "VMRedlineFX.h"
#include "VMRedline.h"
#include "VMGame.h"
#include "VMesh.h"
#include "Engine/Engine.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Sound/SoundWave.h"
#include "Sound/SoundAttenuation.h"

// Two independent animations per impact. Linear shot effects also get
// a limited number of world-space trails to the actual secondary targets.
struct FVMRedlineEffects
{
    static constexpr int Limit=8,MaxLines=4;
    using FPart=TWeakObjectPtr<UProceduralMeshComponent>;
    struct FLine
    {
        FPart Part;
        int Id=0;
        FVector From=FVector::ZeroVector,To=FVector::ZeroVector;
    };
    struct FImpact
    {
        FPart Body,Bits;
        FQuat Ground=FQuat::Identity;
        FLine Lines[MaxLines];
        FVector At=FVector::ZeroVector;
        int Id=0,NumLines=0;
        float Age=0,Life=0;
    };
    TWeakObjectPtr<USoundAttenuation> Pan;
    int32 Room=INDEX_NONE;
    TArray<FImpact,TInlineAllocator<Limit>> Pool;
};

namespace VMRedlineFX
{
namespace Art
{
using V=FVector;
using FPart=FVMRedlineEffects::FPart;
using FImpact=FVMRedlineEffects::FImpact;
const V X(1,0,0),Y(0,1,0),Z(0,0,1);
constexpr uint32 Ivory=0xDEFFF9D9,Frost=0xCCF1FFFF,Shade=0x27204B;
V Ray(double Degrees,bool Flat=false)
{
    const double A=FMath::DegreesToRadians(Degrees);
    return (Flat?X:Y)*FMath::Cos(A)+(Flat?Y:Z)*FMath::Sin(A);
}

// A narrow asymmetric octahedron with two bright facets.
void Shard(FVMesh& M,V A,V B,double Width,uint32 Tint,uint32 Glint=Ivory)
{
    const V Axis=(B-A).GetSafeNormal();
    const V Right=((FMath::Abs(Axis.X)<.92?X:Z)^Axis).GetSafeNormal();
    const V Normal=Axis^Right;
    const V Middle=FMath::Lerp(A,B,.3);
    const V L=Middle+Right*Width,R=Middle-Right*Width;
    const V H=Middle+Normal*Width*.61,D=Middle-Normal*Width*.61;
    M.Tri(B,L,H,Glint); M.Tri(B,H,R,Tint); M.Tri(B,R,D,Tint); M.Tri(B,D,L,Tint);
    M.Tri(A,H,L,Tint); M.Tri(A,R,H,Shade); M.Tri(A,D,R,Shade); M.Tri(A,L,D,Tint);
}

void Forge(int Id,FVMesh& Body,FVMesh& Bits)
{
    const uint32 Tint=0xB3000000|VMRedline::Color(Id);
    switch(Id)
    {
    case VMRedline::Deadeye:
        // Split rifling around the point of penetration.
        for(int I=0;I<4;++I)
        {
            const double Angle=I*90.;
            for(int J=0;J<6;++J)
            {
                const double A=Angle+J*11.;
                Body.Tube(Ray(A)*65.+X*J*6.,Ray(A+11.)*65.+X*(J+1)*6.,4.5f-J*.55f,3.95f-J*.55f,J<2?Frost:Tint,4);
            }
            const V D=Ray(Angle-13.);
            Shard(Bits,D*58.,D*130.-X*38.,6.,Tint,Frost);
            Shard(Bits,D*81.+Ray(Angle+77.)*12.,D*103.+Ray(Angle+77.)*12.,3.,Tint);
        }
        break;
    case VMRedline::Splitstream:
        // Pairs of gilded arrowheads fan away from the first hit.
        for(int I=0;I<4;++I)
        {
            const V D=Ray(I*90.+45.),N=X^D;
            for(double Sign:{-1.,1.}) Shard(Body,D*55.+N*Sign*19.,D*91.,6.,Tint);
            Shard(Bits,D*76.,D*146.,6.,Tint);
            Shard(Bits,D*92.+N*18.,D*118.+N*23.,4.,0xCAFF7C33);
        }
        break;
    case VMRedline::Faultbreaker:
        // A broken basalt ring with a hot edge and ejecta.
        for(int I=0;I<14;++I)
        {
            const double A=I*360./14.;
            const V D=Ray(A,true),N=Ray(A+21.,true);
            Body.Tube(D*204.,N*204.,9.f,3.f,Tint,4);
            Shard(Body,D*86.,D*223.+Z*7.,9.,Tint);
            Shard(Body,D*157.,N*179.,5.,0xC9FF5722);
            const V Rock=D*(105.+(I*37)%92)+Z*(24.+(I*53)%81);
            Shard(Bits,Rock,Rock+D*19.+Z*26.,11.,0x713339,Tint);
            Shard(Bits,Rock+Z*46.,Rock+Z*61.,4.,Tint);
        }
        break;
    case VMRedline::LastEmber:
        // A scalloped fireball. Embers lift off the upper rim.
        for(int I=0;I<11;++I)
        {
            const V D=Ray(I*360./11.),N=X^D;
            const V Knee=D*85.+N*18.;
            Shard(Body,D*53.,Knee,13.,Tint,0xE9FFAA1B);
            Shard(Body,Knee-D*10.,D*(112.+I%3*14.)-N*3.,8.,Tint,0xD3FF892E);
            const V Spark=Ray(10.+I*16.)*(77.+(I*23)%48);
            Shard(Bits,Spark,Spark+Z*(31.+(I*21)%41)+Y*12.,6.,Tint);
            Shard(Bits,Spark-Y*18.,Spark-Y*18.+Z*14.,3.,0xCBFFAA44);
        }
        break;
    case VMRedline::Rimeburst:
        // Six branching crystal axes and a shattering ice halo.
        for(int I=0;I<6;++I)
        {
            const V D=Ray(30.+I*60.),N=X^D;
            Shard(Body,D*53.,D*121.,7.,Tint,Frost);
            for(double Sign:{-1.,1.}) Shard(Body,D*76.,D*94.+N*Sign*23.,4.5,Tint,Frost);
            Shard(Bits,Ray(I*60.-12.)*79.,Ray(I*60.+12.)*79.,6.,Tint,Frost);
            Shard(Bits,Ray(I*60.)*94.,Ray(I*60.)*119.,5.,0xB556EAFF,Frost);
        }
        break;
    case VMRedline::SkyVolley:
        // Three descending plasma lances and a triangular targeting iris.
        for(int I=0;I<3;++I)
        {
            const double A=90.+I*120.;
            const V D=Ray(A),N=X^D;
            Shard(Bits,D*102.+N*48.,D*68.,7.,Tint);
            Shard(Bits,D*102.-N*48.,D*68.,7.,Tint);
            const V Entry=I==0?Z*59.:Y*(I==1?75.:-75.)-Z*45.;
            const V Top=Entry+Z*(I==0?612.:432.);
            Body.Tube(Top,Entry,1.2f,6.5f,Tint,5);
            Shard(Body,Entry+Z*142.,Entry,9.,0xCD8555FE,Frost);
            Shard(Body,Entry+Y*15.+Z*255.,Entry+Y*15.+Z*66.,3.,Tint);
        }
        break;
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

void Show(const FPart& Part,bool On)
{
    if(Part.IsValid() && Part->IsVisible()!=On) Part->SetVisibility(On);
}

void Hide(FImpact& Hit)
{
    Show(Hit.Body,false);
    Show(Hit.Bits,false);
    for(auto& Line:Hit.Lines) Show(Line.Part,false);
    Hit.Life=0;
}

void LinePose(const FVMRedlineEffects::FLine& Line,const FView& View,double T)
{
    if(!Line.Part.IsValid()) return;
    V A=Line.From,B=Line.To;
    // Clip to the viewer's near plane before stretching. In particular
    // a teammate can step through a piercing ray without seeing a flash.
    const double Near=View.ADS?240.:142.;
    const double DA=((A-View.Eye)|View.Forward)-Near,DB=((B-View.Eye)|View.Forward)-Near;
    if(DA<0 && DB>0) A=FMath::Lerp(A,B,-DA/(DB-DA));
    if(DB<0 && DA>0) B=FMath::Lerp(B,A,-DB/(DA-DB));
    const double Span=V::Dist(A,B);
    const bool On=(DA>0 || DB>0) && Span>24. && Span<12000. && T<.83;
    Show(Line.Part,On);
    if(!On) return;
    const double Depth=FMath::Min(V::Dist(A,View.Eye),V::Dist(B,View.Eye));
    const double Width=FMath::Clamp(Depth*(View.ADS?.00083:.0018),.25,1.8)*(1.-1.13*T);
    Line.Part->SetWorldTransform(FTransform((B-A).Rotation().Quaternion(),A,V(Span*.01,Width,Width)));
}

void Pose(FImpact& Hit,const FView& View)
{
    const V Delta=Hit.At-View.Eye;
    const double Dist=Delta.Size();
    const double T=FMath::Lerp(.34,double(Hit.Age/Hit.Life),View.Motion);
    const bool Visible=(Delta|View.Forward)>118. && Dist<11000.;
    Show(Hit.Body,Visible);
    Show(Hit.Bits,Visible);
    for(int I=0;I<Hit.NumLines;++I) LinePose(Hit.Lines[I],View,T);
    if(!Visible) return;

    const double Ease=T*(2.-T),Pop=FMath::SmoothStep(.0,.32,T),Fade=FMath::SmoothStep(.65,1.,T);
    if(Hit.Id==VMRedline::Faultbreaker)
    {
        // World anchored, even if the shooter looks down or moves away.
        const double Radius=FMath::Min(1.,Dist/286.)*(.13+Ease*.91);
        const double Height=.56+.85*(4.*T*(1.-T));
        Hit.Body->SetWorldTransform(FTransform(Hit.Ground,Hit.At,V(Radius,Radius,1.-Fade*.93)));
        Hit.Bits->SetWorldTransform(FTransform(Hit.Ground*FQuat(Z,.19*T),Hit.At,V(Radius,Radius,Height*(1.-Fade*.92))));
        return;
    }

    const FQuat Aim=Delta.Rotation().Quaternion();
    const V Center=Hit.At-Aim.GetAxisX()*FMath::Min(68.,Dist*.21);
    const double Size=FMath::Min(Dist*(View.ADS?.00059:.00108),FMath::Clamp(Dist*.0006,.78,1.55));
    double Scale=1.,BurstScale=1.,Twist=0.,Spin=0.,Height=1.,Lift=0.,Offset=0.;
    switch(Hit.Id)
    {
    case VMRedline::Deadeye:
        Scale=.68+.41*Pop; Twist=Ease*1.64; BurstScale=.71+.61*Ease; Spin=Ease*.26; break;
    case VMRedline::Splitstream:
        Scale=.78+.46*Ease; BurstScale=.63+.61*Pop; Spin=Ease*.19; break;
    case VMRedline::LastEmber:
        Scale=.51+.61*Pop; Twist=-Ease*.77; BurstScale=.74+.52*Ease; Lift=T*123.; break;
    case VMRedline::Rimeburst:
        Scale=.72+.43*Pop; Twist=(1.-Pop)*.44; BurstScale=.72+.79*Ease; Spin=-Ease*1.18; break;
    case VMRedline::SkyVolley:
        Offset=243.*(1.-Pop); Height=1.-.88*FMath::SmoothStep(.28,.93,T);
        BurstScale=1.28-.43*Pop+.47*Fade; Spin=1.05*Ease; break;
    }
    const double Unit=Size*(1.-.3*Fade);
    Hit.Body->SetWorldTransform(FTransform(Aim*FQuat(X,Twist),Center+Aim.GetAxisZ()*(Offset*Size),
        V(1.,1.,Height)*(Unit*Scale)));
    Hit.Bits->SetWorldTransform(FTransform(Aim*FQuat(X,Spin),Center+(Aim.GetAxisZ()*Lift-Aim.GetAxisX()*12.)*Unit,
        V(Unit*BurstScale)));
}

bool Start(AVMState& S,int Id,V From,V At,const TArray<V>& Contacts,const FView& View)
{
    if(Id<1 || Id>VMRedline::Count || At.ContainsNaN() || From.ContainsNaN() ||
        !S.Arena.IsValid() || !S.Arena->GetRootComponent()) return false;
    if(S.RedlineEffects && S.RedlineEffects->Room!=S.Run.Serial) Reset(S);
    if(!S.RedlineEffects)
    {
        S.RedlineEffects=MakeShared<FVMRedlineEffects>();
        S.RedlineEffects->Room=S.Run.Serial;
    }
    auto& Pool=S.RedlineEffects->Pool;
    FImpact* Hit=Pool.FindByPredicate([Id](const FImpact& H){return H.Life<=0 && H.Id==Id;});
    if(!Hit) Hit=Pool.FindByPredicate([](const FImpact& H){return H.Life<=0;});
    if(!Hit)
    {
        if(Pool.Num()>=FVMRedlineEffects::Limit) return false;
        Hit=&Pool.AddDefaulted_GetRef();
    }
    auto* Root=S.Arena->GetRootComponent();
    auto Mount=[Root](FPart& Part,const FVMesh& M)
    {
        if(Part.IsValid()) M.Apply(Part.Get());
        else Part=M.Attach(Root,false);
    };
    if(Hit->Id!=Id || !Hit->Body.IsValid() || !Hit->Bits.IsValid())
    {
        FVMesh Body,Bits;
        Forge(Id,Body,Bits);
        Mount(Hit->Body,Body);
        Mount(Hit->Bits,Bits);
    }
    Hit->NumLines=0;
    auto Line=[&](V A,V B)
    {
        if(B.ContainsNaN() || V::DistSquared(A,B)<24.*24. || Hit->NumLines>=FVMRedlineEffects::MaxLines) return;
        auto& Shot=Hit->Lines[Hit->NumLines++];
        if(Shot.Id!=Id || !Shot.Part.IsValid())
        {
            FVMesh Beam;
            const uint32 Tint=0xBE000000|VMRedline::Color(Id);
            Beam.Tube(V::ZeroVector,X*100.,.75f,1.42f,Tint,4);
            Shard(Beam,X*65.,X*100.,3.,Tint);
            if(Id==VMRedline::Splitstream)
            {
                Shard(Beam,X*86.+Z*9.,X*100.,2.,Tint);
                Shard(Beam,X*86.-Z*9.,X*100.,2.,Tint);
            }
            else Beam.Tube(X*11.+Z*3.,X*88.+Z*3.,.33f,.78f,Frost,3);
            Mount(Shot.Part,Beam);
            Shot.Id=Id;
        }
        Shot.From=A;
        Shot.To=B;
    };
    if(Id==VMRedline::Deadeye)
    {
        // Project contacts onto the shot so grazing enemies never kink the rail.
        const V Axis=(At-From).GetSafeNormal();
        double Depth=0;
        for(const V& Point:Contacts)
            if(!Point.ContainsNaN()) Depth=FMath::Max(Depth,(Point-At)|Axis);
        Line(From,At+Axis*(Depth+87.));
    }
    if(Id==VMRedline::Splitstream)
    {
        // Contacts are in chain order. A bounce can turn around cover.
        V Previous=At;
        for(const V& Point:Contacts)
        {
            if(Point.ContainsNaN()) continue;
            Line(Previous,Point);
            Previous=Point;
        }
    }
    if(Id==VMRedline::Faultbreaker)
    {
        At.Z=S.Level.Floor(At)+13.;
        Hit->Ground=FQuat::FindBetweenNormals(Z,S.Level.FloorNormal(At));
    }
    constexpr float Seconds[]={0.f,.33f,.35f,.5f,.49f,.46f,.51f};
    static_assert(UE_ARRAY_COUNT(Seconds)==VMRedline::Count+1);
    Hit->At=At;
    Hit->Id=Id;
    Hit->Age=0;
    Hit->Life=Seconds[Id];
    Pose(*Hit,View);
    return true;
}

struct FCue
{
    USoundWave* Wave;
    float Pitch,Gain;
};

FCue Cue(const AVMState& S,int Id)
{
    auto Clip=[](const TArray<TObjectPtr<USoundWave>>& Bank,int I)->USoundWave*
    {
        return Bank.IsValidIndex(I)?Bank[I].Get():nullptr;
    };
    switch(Id)
    {
    case VMRedline::Deadeye:      return {Clip(S.MasterySounds,0),1.29f,.46f};
    case VMRedline::Splitstream:  return {Clip(S.EvadeSounds,2),1.18f,.36f};
    case VMRedline::Faultbreaker: return {Clip(S.FollowSounds,2),.84f,.51f};
    case VMRedline::LastEmber:    return {Clip(S.AwakeSounds,3),.91f,.44f};
    case VMRedline::Rimeburst:    return {Clip(S.FieldSounds,3),1.17f,.47f};
    case VMRedline::SkyVolley:    return {Clip(S.FollowSounds,4),.78f,.48f};
    default: return {};
    }
}

void Sound(AVMState& S,const AVMPilot& Shooter,int Id,V At)
{
    if(!GEngine || !GEngine->UseSound()) return;
    const auto C=Cue(S,Id);
    const auto* Listener=Cast<AVMPilot>(UGameplayStatics::GetPlayerPawn(&S,0));
    if(!Listener || Listener->Volume<=0 || !IsValid(C.Wave)) return;
    auto& FX=*S.RedlineEffects;
    const bool Own=Listener==&Shooter;
    const double D=V::Dist(Listener->Origin(),At);
    const float Level=Listener->Volume*C.Gain*(Own?1.f:.49f*(1.f-FMath::SmoothStep(400.f,3150.f,float(D))));
    if(Level<.005f) return;
    if(Own)
    {
        UGameplayStatics::PlaySound2D(&S,C.Wave,Level,C.Pitch);
        return;
    }
    if(!FX.Pan.IsValid())
    {
        FX.Pan=NewObject<USoundAttenuation>(&S);
        auto& A=FX.Pan->Attenuation;
        A.bSpatialize=true;
        A.bAttenuate=false;
        A.StereoSpread=24;
        A.bApplyNormalizationToStereoSounds=true;
    }
    UGameplayStatics::SpawnSoundAtLocation(&S,C.Wave,At,FRotator::ZeroRotator,Level,C.Pitch,0,FX.Pan.Get());
}
}

void Burst(AVMPilot& P,int Id,FVector At,const TArray<FVector>& OtherTargets)
{
    if(!P.HasAuthority() || !P.State || Id<1 || Id>VMRedline::Count || At.ContainsNaN()) return;
    TArray<FVector> Points;
    if(Id==VMRedline::Splitstream || Id==VMRedline::Deadeye)
    {
        for(const FVector& End:OtherTargets)
        {
            if(!End.ContainsNaN()) Points.Add(End);
            if(Points.Num()>=FVMRedlineEffects::MaxLines) break;
        }
    }
    P.State->RedlineBurst(&P,P.State->Run.Serial,uint8(Id),P.Origin(),At,Points);
}

void Reset(AVMState& S)
{
    if(!S.RedlineEffects) return;
    for(auto& H:S.RedlineEffects->Pool)
    {
        if(H.Body.IsValid()) H.Body->DestroyComponent();
        if(H.Bits.IsValid()) H.Bits->DestroyComponent();
        for(auto& L:H.Lines) if(L.Part.IsValid()) L.Part->DestroyComponent();
    }
    S.RedlineEffects.Reset();
}

void Tick(AVMState& S,float Dt)
{
    if(!S.RedlineEffects) return;
    if(!S.Arena.IsValid() || S.RedlineEffects->Room!=S.Run.Serial) {Reset(S);return;}
    if(Dt<=0) return;
    const auto View=Art::Camera(S);
    for(auto& H:S.RedlineEffects->Pool)
    {
        if(H.Life<=0) continue;
        H.Age+=Dt;
        if(H.Age>=H.Life || !H.Body.IsValid() || !H.Bits.IsValid()) Art::Hide(H);
        else Art::Pose(H,View);
    }
}

#if !UE_BUILD_SHIPPING
float VisibleAge(const AVMState& S,int Id)
{
    if(S.RedlineEffects) for(const auto& H:S.RedlineEffects->Pool)
        if(H.Id==Id && H.Life>0 && H.Body.IsValid() && H.Bits.IsValid() && H.Body->IsRegistered() &&
            H.Body->IsVisible() && H.Bits->IsRegistered() && H.Bits->IsVisible()) return H.Age;
    return -1.f;
}

bool Test(AVMState& S,AVMPilot& P)
{
    using namespace Art;
    if(!S.Test || S.GetNetMode()!=NM_Standalone || !S.Arena.IsValid()) return false;
    TGuardValue<TSharedPtr<FVMRedlineEffects>> Saved(S.RedlineEffects,TSharedPtr<FVMRedlineEffects>());
    const V Eye=P.Origin(),At=Eye+X*1300.;
    const TArray<V> Targets={At+X*350.,At+Y*260.,At-Y*270.};
    const FView View{Eye,X,1.,false};
    int Checks=0,Errors=0,Peak=0;
    auto Check=[&](bool Pass,int Id,const TCHAR* Why)
    {
        ++Checks;
        if(Pass) return;
        ++Errors;
        UE_LOG(LogTemp,Error,TEXT("VM REDLINE FX FAIL module=%d %s"),Id,Why);
    };
    auto Triangles=[](const FPart& Mesh)
    {
        if(!Mesh.IsValid() || !Mesh->IsRegistered() || !Mesh->IsVisible() || Mesh->GetNumSections()!=1 ||
            Mesh->GetCollisionEnabled()!=ECollisionEnabled::NoCollision || Mesh->GetComponentTransform().ContainsNaN()) return 0;
        const auto* Section=Mesh->GetProcMeshSection(0);
        if(!Section) return 0;
        for(const auto& Vertex:Section->ProcVertexBuffer)
            if(Vertex.Position.ContainsNaN() || Vertex.Normal.ContainsNaN()) return 0;
        return Section->ProcIndexBuffer.Num()/3;
    };
    TSet<USoundWave*> Waves;
    Check(!Start(S,0,Eye,At,Targets,View) && !S.RedlineEffects,0,TEXT("invalid ID"));
    FPart Body,Trail;
    for(int Id=1;Id<=VMRedline::Count;++Id)
    {
        const auto SoundSpec=Cue(S,Id);
        Check(IsValid(SoundSpec.Wave) && SoundSpec.Gain>0 && SoundSpec.Pitch>0,Id,TEXT("sound asset"));
        Waves.Add(SoundSpec.Wave);
        if(!Start(S,Id,Eye,At,Targets,View)) {Check(false,Id,TEXT("spawn"));break;}
        auto& H=S.RedlineEffects->Pool[0];
        if(Id>1) Check(Body==H.Body,Id,TEXT("pool reuse"));
        Body=H.Body;
        const int Shell=Triangles(H.Body),Bits=Triangles(H.Bits);
        Check(Shell>0 && Bits>0 && VisibleAge(S,Id)==0,Id,TEXT("non-colliding visible meshes"));
        const int Expected=Id==VMRedline::Deadeye?1:Id==VMRedline::Splitstream?Targets.Num():0;
        Check(H.NumLines==Expected,Id,TEXT("trail count"));
        int Total=Shell+Bits;
        for(int I=0;I<H.NumLines;++I)
        {
            Trail=H.Lines[I].Part;
            const int Tris=Triangles(Trail);
            Check(Tris>0 && Trail->GetComponentTransform().TransformPosition(X*100.).Equals(H.Lines[I].To,.01),Id,TEXT("trail endpoints"));
            Total+=Tris;
        }
        if(Id==VMRedline::Splitstream && H.NumLines==Targets.Num())
            Check(H.Lines[1].From.Equals(Targets[0]) && H.Lines[2].From.Equals(Targets[1]),Id,TEXT("bounce order"));
        Peak=FMath::Max(Peak,Total);
        if(!Body.IsValid()) break;
        if(Id==VMRedline::Faultbreaker)
            Check(FMath::IsNearlyEqual(H.At.Z,S.Level.Floor(At)+13.),Id,TEXT("grounded"));
        const auto Initial=Body->GetComponentTransform();
        H.Age=H.Life*.43f;
        Pose(H,View);
        Check(!Initial.Equals(Body->GetComponentTransform()),Id,TEXT("animation"));
        const FView Still{Eye,X,0.,true};
        Pose(H,Still);
        const auto Fixed=Body->GetComponentTransform();
        H.Age=H.Life*.67f;
        Pose(H,Still);
        Check(Fixed.Equals(Body->GetComponentTransform()),Id,TEXT("reduced motion"));
        Pose(H,{At,-X,1.,true});
        Check(VisibleAge(S,Id)<0,Id,TEXT("point blank"));
        Pose(H,View);
        Tick(S,1.f);
        Check(VisibleAge(S,Id)<0 && (!Trail.IsValid() || !Trail->IsVisible()),Id,TEXT("expiry"));
    }
    Check(Waves.Num()==VMRedline::Count && Peak>0 && Peak<900,0,TEXT("distinct audio and triangle budget"));
    for(int I=0;I<FVMRedlineEffects::Limit;++I)
        Check(Start(S,VMRedline::Splitstream,Eye,At,Targets,View),I,TEXT("simultaneous impacts"));
    Check(!Start(S,VMRedline::Deadeye,Eye,At,Targets,View),0,TEXT("pool limit"));
    if(S.RedlineEffects) S.RedlineEffects->Room=S.Run.Serial+1;
    Tick(S,0.f);
    Check(!S.RedlineEffects && (!Body.IsValid() || !Body->IsRegistered()) &&
        (!Trail.IsValid() || !Trail->IsRegistered()),0,TEXT("room cleanup"));
    Reset(S);
    UE_LOG(LogTemp,Display,TEXT("VM REDLINE FX modules=%d checks=%d peak_triangles=%d errors=%d"),
        VMRedline::Count,Checks,Peak,Errors);
    return !Errors;
}
#endif
}

void AVMState::RedlineBurst_Implementation(AVMPilot* Shooter,int32 Room,uint8 Id,
    FVector_NetQuantize10 From,FVector_NetQuantize10 At,const TArray<FVector>& Targets)
{
    if(Room!=Run.Serial || !IsValid(Shooter) || GetNetMode()==NM_DedicatedServer || !FApp::CanEverRender()) return;
    FVector Start=From;
    if(Id==VMRedline::Deadeye && !Shooter->IsLocallyControlled())
    {
        const FVector Barrel=Shooter->Body.Muzzle();
        if(!Barrel.IsNearlyZero() && FVector::Dist(Barrel,From)<235.) Start=Barrel;
    }
    if(VMRedlineFX::Art::Start(*this,Id,Start,At,Targets,VMRedlineFX::Art::Camera(*this)))
        VMRedlineFX::Art::Sound(*this,*Shooter,Id,At);
}
