#include "VMBlade.h"
#include "VMGame.h"
#include "VMReaction.h"
#include "VMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"

namespace VMBlade
{
namespace BladeArt
{
using V=FVector;
const V X(1,0,0),Y(0,1,0),Z(0,0,1);
constexpr uint32 Ink=0x140D28,White=0xffFFFBDE;
enum ETheme : int32 { Reap,Quake,Wire,Frost,Sever,BladeCount };
static_assert(BladeCount==UE_ARRAY_COUNT(VM::Blades));
constexpr uint32 Glow[]={0xffFF4533,0xffFFA728,0xff45ACFF,0xff50F9FF,0xffB251FF};
constexpr uint32 Edge[]={0xffFFAC44,0xffFFE457,0xffFFF157,0xffE4FFFF,0xffFF88F8};

V Ray(double Angle)
{
    const double A=FMath::DegreesToRadians(Angle);
    return Y*FMath::Cos(A)+Z*FMath::Sin(A);
}

// Split each shard along a bright ridge. Dark facets read against the sky.
void Shard(FVMesh& M,V A,V B,V Normal,double Width,uint32 Color,uint32 Highlight=White)
{
    const V Along=(B-A).GetSafeNormal();
    const V Side=(Normal^Along).GetSafeNormal();
    const V Ridge=Along^Side,Center=FMath::Lerp(A,B,.35);
    const V L=Center-Side*Width,R=Center+Side*Width;
    const V F=Center+Ridge*(Width*.63),H=Center-Ridge*(Width*.63);
    M.Tri(A,L,F,Color); M.Tri(F,L,B,Color);
    M.Tri(A,F,R,Highlight); M.Tri(R,F,B,Highlight);
    M.Tri(A,H,L,Ink); M.Tri(L,H,B,Ink);
    M.Tri(A,R,H,Color); M.Tri(H,R,B,Color);
}

void Clash(FVMesh& M,uint32 Hue)
{
    // Split guard with a hollow center and two outstretched quillons.
    for(double D:{0.,180.})
    {
        const V Arm=Ray(D)*75;
        for(double Side:{-1.,1.})
        {
            Shard(M,Ray(D+Side*57)*40,Arm,-X,6,Hue);
            Shard(M,Ray(D+Side*30)*59,Ray(D+Side*15)*102,-X,2.8,White,Hue);
            Shard(M,Ray(D+Side*76)*45,Ray(D+Side*71)*83,-X,3.2,Hue);
        }
        Shard(M,Ray(D)*38,Ray(D)*135,-X,4.8,Hue);
    }
}

// Both trails span 100 local units. Stretch just the longitudinal axis
// so short hops and long returns have the same silhouette and thickness.
void Trail(FVMesh& M,uint32 Hue,bool Arc)
{
    if(!Arc)
    {
        Shard(M,V::ZeroVector,X*100,Y,2.3,Hue);
        for(int I=0;I<3;++I)
        {
            const V D=Ray(I*120);
            Shard(M,X*65+D*14,X*100,D,3.4,Hue);
            Shard(M,X*24+D*9,X*60+D*5,D,1.8,Hue);
        }
        return;
    }
    V A=V::ZeroVector;
    for(int I=1;I<=8;++I)
    {
        const V D=Ray(127*I);
        const V B=X*(I*12.5)+(I==8?V::ZeroVector:D*(I%2?10.:6.));
        M.Tube(A,B,2.2f,1.7f,I%3?Hue:White,4);
        if(I==2 || I==5)
        {
            const V Bend=B+X*9+D*15;
            Shard(M,B,Bend,X,2.2,Edge[Wire]);
            Shard(M,Bend,B+X*26+D*22,D,1.3,Edge[Wire]);
        }
        A=B;
    }
}

void Strike(FVMesh& M,int Blade)
{
    const uint32 Hue=Glow[Blade],Tip=Edge[Blade];
    if(Blade==Reap)
    {
        // Three hooked scythes spiral inward around the victim.
        for(int I=0;I<3;++I)
        {
            const double D=I*120.;
            V Last=Ray(D)*94;
            for(int J=1;J<=6;++J)
            {
                const V Next=Ray(D+J*16)*(94-J*7)-X*(J*3.);
                const double Width=J==6?1.:9.-J;
                Shard(M,Last,Next,-X,Width,Hue,Tip);
                if(J%2) Shard(M,Last,Next*.69,-X,Width*.8,Hue);
                Last=Next;
            }
        }
    }
    else if(Blade==Quake)
    {
        // Horizontal impact. Two broken shock fronts and radial fractures.
        for(int I=0;I<20;++I)
        {
            const V A=Ray(I*18),B=Ray(I*18+16);
            Shard(M,A*100,B*100,X,2.8,Hue,White);
            Shard(M,B*75+X*5,A*75+X*5,X,1.8,Tip,Hue);
            if(I%2==0)
            {
                Shard(M,A*38,B*68,X,2.5,Hue,Tip);
                Shard(M,B*68,B*95,X,1.4,Tip);
            }
        }
    }
    else if(Blade==Wire)
    {
        for(int I=0;I<6;++I)
        {
            const V A=Ray(I*60),B=Ray(I*60+25);
            Shard(M,A*30,B*64,-X,5,Hue);
            Shard(M,B*64,A*57,-X,3,Tip);
            Shard(M,A*57,B*91,-X,4,Hue,Tip);
        }
    }
    else if(Blade==Frost)
    {
        // Local X is up. Alternate full and split crystal tips.
        for(int I=0;I<12;++I)
        {
            const V D=Ray(I*30);
            const V Base=D*39-X*8,Peak=D*(I%2?88:65)+X*(I%2?69:123);
            Shard(M,Base,Peak,D,14,Hue,Tip);
            Shard(M,Base+D*18,Peak*.64+D*51,D,6,0xff3277FF,Hue);
            if(I%2==0) Shard(M,Peak+X*8,Peak+X*27,D,5,Hue);
        }
    }
    else
    {
        // Opposed cuts leave a dark seam between their bright edges.
        for(double D:{34.,214.})
        {
            const V A=Ray(D),B=Ray(D+90);
            Shard(M,A*23,A*167,-X,11,Ink,Tip);
            Shard(M,A*34+B*16,A*124+B*8,-X,4,Hue);
            Shard(M,B*35,B*96,-X,5,Hue,Tip);
            for(int I=0;I<5;++I)
                Shard(M,A*(38+I*15)+B*23,A*(31+I*17)+B*(41+I%2*21),-X,3,Hue);
        }
    }
}

void Contact(FVMesh& M,int Blade)
{
    if(Blade==Wire) Trail(M,Glow[Wire],true);
    else if(Blade==Reap)
    {
        Shard(M,-X*31,X*11,Y,8,Glow[Reap],Edge[Reap]);
        for(int I=0;I<3;++I)
        {
            const V D=Ray(I*120);
            Shard(M,-X*(39+I*9)+D*18,D*10,D,3,Glow[Reap]);
        }
    }
    else if(Blade==Frost) Strike(M,Frost);
    else if(Blade==Quake)
    {
        for(int I=0;I<7;++I)
        {
            const V D=Ray(I*51.43);
            const V Base=D*38+X*(I%3*10);
            Shard(M,Base,Base+D*17+X*39,D,10,Ink,Edge[Quake]);
            Shard(M,Base+D*12,Base+D*45+X*26,D,4,Glow[Quake]);
        }
    }
}

struct FPart
{
    TWeakObjectPtr<UProceduralMeshComponent> Mesh;
    int32 Theme=INDEX_NONE;

    // The slot always serves the same role. Upload only when its blade changes.
    void Prepare(USceneComponent* Root,int Blade,void (*Draw)(FVMesh&,int))
    {
        if(Theme==Blade && Mesh.IsValid()) return;
        FVMesh M;
        Draw(M,Blade);
        if(Mesh.IsValid()) M.Apply(Mesh.Get());
        else Mesh=M.Attach(Root,false);
        Theme=Blade;
        Hide();
    }

    void Hide() const
    {
        if(auto* P=Mesh.Get(); P && P->IsVisible()) P->SetVisibility(false);
    }

    void Place(V At,FQuat Turn,V Scale) const
    {
        if(auto* P=Mesh.Get())
        {
            P->SetWorldTransform(FTransform(Turn,At,Scale));
            if(!P->IsVisible()) P->SetVisibility(true);
        }
    }
};

struct FHit
{
    FPart Part;
    V A=V::ZeroVector,B=V::ZeroVector;
};

struct FFlash
{
    FPart Block,Beam,Burst;
    TArray<FHit,TInlineAllocator<8>> Hits;
    V From=V::ZeroVector,At=V::ZeroVector,Anchor=V::ZeroVector;
    FQuat Ground=FQuat::Identity;
    int32 Blade=0,Count=0;
    float Age=0,Life=0;
    bool Parry=false,Art=false;

    void Stop(bool Destroy=false)
    {
        auto Clean=[Destroy](const FPart& Part)
        {
            if(Destroy && Part.Mesh.IsValid()) Part.Mesh->DestroyComponent();
            else Part.Hide();
        };
        Clean(Block);
        Clean(Beam);
        Clean(Burst);
        for(const auto& H:Hits) Clean(H.Part);
        Life=0;
        Count=0;
    }
};

struct FView
{
    V Eye,Look;
    double Motion,Size;
    FView(V At,V Direction,double Movement,double Width) : Eye(At),Look(Direction),Motion(Movement),Size(Width) {}
    explicit FView(const AVMPilot& P)
        : Eye(P.Origin()),Look(P.GetControlRotation().Vector()),
          Motion(FMath::Clamp(double(P.Shake),0.,1.)),Size((P.Scoped || P.Aim>.5f)?.64:1.) {}

    double Depth(V Point) const { return (Point-Eye)|Look; }
    double Scale(V Point) const
    {
        const double D=Depth(Point);
        return D>54?FMath::Min(1.5,D*.00142)*Size:0.;
    }
};

void Beam(const FPart& Part,const FView& View,V A,V B,double T,bool Arc)
{
    if(T<0 || T>=1){Part.Hide();return;}
    const V Span=B-A;
    B=A+Span*FMath::SmoothStep(0.,Arc?.15:.34,T);
    A+=Span*FMath::SmoothStep(Arc?.80:.44,1.,T);
    // Clip in eye space before scaling. A return can start beside the
    // viewer's hand or fly behind another player's camera in co-op.
    const double NearA=View.Depth(A)-95.,NearB=View.Depth(B)-95.;
    if(NearA<=0 && NearB<=0){Part.Hide();return;}
    if(NearA<0) A+=(B-A)*(-NearA/(NearB-NearA));
    else if(NearB<0) B+=(A-B)*(-NearB/(NearA-NearB));
    const double Length=(B-A).Size();
    if(Length<8 || Length>24000){Part.Hide();return;}
    const double Width=FMath::Min(1.55,FMath::Min(Length*.009,.43+View.Depth((A+B)*.5)*.001))*
        View.Size*(1.-.78*FMath::SmoothStep(.40,1.,T));
    const double Spin=Arc?.29*FMath::Sin(T*24):T*2.;
    Part.Place(A,(B-A).Rotation().Quaternion()*FQuat(X,Spin),V(Length*.01,Width,Width));
}

void Hit(const FHit& H,int Blade,int Index,const FView& View,double T)
{
    const double U=(T-Index*(Blade==Wire?.085:.018))/(Blade==Wire?.63:.86);
    if(U<0 || U>=1){H.Part.Hide();return;}
    if(Blade==Wire){Beam(H.Part,View,H.A,H.B,U,true);return;}
    const double Rise=4.*U*(1.-U);
    if(Blade==Reap)
    {
        const V Pos=FMath::Lerp(H.A,H.B,U*U)+Z*(67*Rise);
        const double Scale=View.Scale(Pos)*(.5+Rise);
        if(Scale<=0){H.Part.Hide();return;}
        H.Part.Place(Pos,(H.B-H.A).Rotation().Quaternion()*FQuat(X,U*4.),V(Scale));
        return;
    }
    const double Scale=Blade==Frost?FMath::Min(1.12,View.Scale(H.A)*1.85):View.Scale(H.A);
    if(Scale<=0){H.Part.Hide();return;}
    const double Height=Blade==Frost?FMath::SmoothStep(0.,.21,U)*(1.-FMath::SmoothStep(.62,1.,U)):Rise;
    const V Offset=Blade==Quake?Z*(78.*Rise*Scale):V::ZeroVector;
    H.Part.Place(H.A+Offset,FQuat(Z,U*(Blade==Quake?1.3:.12))*FQuat(Y,-UE_HALF_PI),
        V(FMath::Max(.02,Height)*Scale,Scale*(.62+.48*U),Scale*(.62+.48*U)));
}

void Pose(const FFlash& F,const FView& View)
{
    // At minimum motion, leave the peak silhouette visible for the same
    // duration without rotation, moving trails or camera motion.
    const double Age=FMath::Lerp(.16,double(F.Age),View.Motion);
    if(F.Parry)
    {
        const double T=Age/.30;
        const double Scale=View.Scale(F.From);
        if(Scale>0 && T<1)
            F.Block.Place(F.From,(F.From-View.Eye).Rotation().Quaternion()*FQuat(X,.22*T),
                V(Scale*(.38+.78*FMath::SmoothStep(0.,.50,T))*(1.-.76*FMath::SmoothStep(.55,1.,T))));
        else F.Block.Hide();
        Beam(F.Beam,View,F.From,F.At,Age/.33,false);
    }
    const double Delay=F.Parry?.10:0.;
    const double T=FMath::Lerp(.38,(F.Age-Delay)/(F.Life-Delay),View.Motion);
    if(T<0) return;
    const double Ease=T*(2.-T);
    const double Scale=View.Scale(F.Anchor);
    if(Scale<=0) F.Burst.Hide();
    else if(F.Art && (F.Blade==Quake || F.Blade==Frost))
    {
        if(F.Blade==Quake)
        {
            const double Limit=FMath::Min(6.,View.Depth(F.Anchor)*.0074*View.Size);
            const double Width=Limit*(.13+.87*Ease);
            F.Burst.Place(F.Anchor,F.Ground,V(Scale*(1.-.93*FMath::SmoothStep(.63,1.,T)),Width,Width));
        }
        else
        {
            const double Height=(.10+.90*FMath::SmoothStep(0.,.26,T))*(1.-.98*FMath::SmoothStep(.68,1.,T));
            // Spread the crown around the feet instead of burying the tips
            // inside the target's body at melee reach.
            const double Reach=FMath::Min(1.35,Scale*2.25);
            const double Width=(.74+.55*Ease)*Reach;
            F.Burst.Place(F.Anchor,F.Ground,V(Height*Reach*1.14,Width,Width));
        }
    }
    else
    {
        const bool Drain=F.Art && F.Blade==Reap,Cut=F.Art && F.Blade==Sever;
        // Contacts are creature centers. Pull the cut toward the visible
        // surface and keep its angular size stable at point-blank range.
        const V Direction=F.Anchor-View.Eye;
        const double Lift=FMath::Min(.47,68./Direction.Size());
        const double Size=Scale*(1.-Lift)*(Drain?1.5-1.32*Ease:.38+.95*Ease);
        const double Turn=Drain?1.83*Ease:Cut?-.12*Ease:.35*Ease;
        const FQuat Face=Direction.Rotation().Quaternion()*FQuat(X,Turn);
        const double Thin=1.-.96*FMath::SmoothStep(.48,1.,T);
        F.Burst.Place(F.Anchor-Direction*Lift,Face,Cut?V(Size,Size,Size*Thin):V(Size*Thin));
    }
    for(int I=0;I<F.Count;++I) Hit(F.Hits[I],F.Blade,I,View,T);
}
}

struct FPool
{
    static constexpr int Limit=6;
    TArray<BladeArt::FFlash,TInlineAllocator<Limit>> Slots;
    int32 Room=INDEX_NONE;
    TWeakObjectPtr<USceneComponent> Root;
    TWeakObjectPtr<USoundAttenuation> Pan;
};

namespace BladeArt
{
void ClearStale(AVMState& S)
{
    if(!S.BladeFX) return;
    if(S.BladeFX->Room==S.Run.Serial && S.Arena.IsValid() && S.BladeFX->Root.IsValid() &&
       S.Arena->GetRootComponent()==S.BladeFX->Root.Get()) return;
    for(auto& F:S.BladeFX->Slots) F.Stop(true);
    S.BladeFX.Reset();
}

void Sound(AVMState& S,const AVMPilot& Player,int Blade,bool Parry,V Point)
{
    constexpr int Clips[]={VMReaction::Wildfire,VMReaction::Shatter,VMReaction::Conduction,
                           VMReaction::Stasis,VMReaction::Collapse};
    const int Id=Parry?int(VMReaction::Shatter):Clips[Blade];
    const double D=V::Dist(Player.Origin(),Point);
    if(Player.Volume<=0 || D>=3000 || !S.ReactionSounds.IsValidIndex(Id)) return;
    auto* Clip=S.ReactionSounds[Id].Get();
    if(!Clip) return;
    auto& Pan=S.BladeFX->Pan;
    if(!Pan.IsValid())
    {
        Pan=NewObject<USoundAttenuation>(&S);
        Pan->Attenuation.bSpatialize=true;
        Pan->Attenuation.bAttenuate=false;
    }
    const float Gain=Player.Volume*(Parry?.46f:.34f)*float(1.-FMath::SmoothStep(250.,3000.,D))*
        (S.Clear(Player.Origin(),Point)?1.f:.38f);
    if(Gain>.003f)
        UGameplayStatics::PlaySoundAtLocation(&S,Clip,Point,Gain,Parry?1.23f:.92f,0.f,Pan.Get());
}

bool Start(AVMState& S,int Blade,bool Parry,bool Art,V From,V At,const TArray<V>& Targets,const FView& View)
{
    if((!Parry && !Art) || Blade<0 || Blade>=BladeCount || From.ContainsNaN() || At.ContainsNaN()) return false;
    ClearStale(S);
    auto* Root=S.Arena.IsValid()?S.Arena->GetRootComponent():nullptr;
    if(!Root) return false;
    if(!S.BladeFX)
    {
        S.BladeFX=MakeShared<FPool>();
        S.BladeFX->Room=S.Run.Serial;
        S.BladeFX->Root=Root;
    }
    auto& Slots=S.BladeFX->Slots;
    auto* Slot=Slots.FindByPredicate([Blade](const FFlash& F){return F.Life<=0 && F.Blade==Blade;});
    if(!Slot) Slot=Slots.FindByPredicate([](const FFlash& F){return F.Life<=0;});
    if(!Slot)
    {
        if(Slots.Num()==FPool::Limit)
        {
            // Never suppress parry feedback for a fourth player joining a flurry.
            if(!Parry) return false;
            Slot=&Slots[0];
            for(auto& F:Slots)
                if((Slot->Parry && !F.Parry) || (Slot->Parry==F.Parry && Slot->Life-Slot->Age>F.Life-F.Age)) Slot=&F;
            Slot->Stop();
        }
        else Slot=&Slots.AddDefaulted_GetRef();
    }
    auto& F=*Slot;
    F.From=From;
    F.At=At;
    F.Anchor=At;
    F.Blade=Blade;
    F.Parry=Parry;
    F.Art=Art;
    F.Age=0;
    F.Life=(Parry?.1f:0.f)+(!Art?.29f:Blade==Frost?.69f:Blade==Sever?.36f:.52f);
    if(Parry)
    {
        F.Block.Prepare(Root,Blade,[](FVMesh& M,int B){Clash(M,Edge[B]);});
        F.Beam.Prepare(Root,Blade,[](FVMesh& M,int B){Trail(M,Glow[B],false);});
    }
    if(Art)
    {
        F.Burst.Prepare(Root,Blade,Strike);
        if(Blade==Sever && !Targets.IsEmpty() && !Targets[0].ContainsNaN()) F.Anchor=Targets[0];
        auto Foot=[&S](V P)
        {
            P.Z=FMath::Max(S.Level.Floor(P)+5.,P.Z-120.);
            return P;
        };
        if(Blade==Quake || Blade==Frost)
        {
            F.Anchor=Foot(At);
            F.Ground=FQuat::FindBetweenNormals(X,S.Level.FloorNormal(At));
        }
        V Prev=At;
        for(int I=0;I<FMath::Min(8,Targets.Num()) && Blade!=Sever;++I)
        {
            const V To=Targets[I];
            if(To.ContainsNaN()) continue;
            if((Blade==Wire && To.Equals(Prev,5.)) || (Blade==Frost && To.Equals(At,12.))) continue;
            if(F.Count==F.Hits.Num()) F.Hits.AddDefaulted();
            auto& H=F.Hits[F.Count++];
            H.Part.Prepare(Root,Blade,Contact);
            H.A=Blade==Wire?Prev:Blade==Reap?To:Foot(To);
            H.B=Blade==Reap?From:To;
            Prev=To;
        }
    }
    else F.Burst.Prepare(Root,Blade+BladeCount,[](FVMesh& M,int B){Clash(M,Glow[B-BladeCount]);});
    Pose(F,View);
    return true;
}
void Advance(FFlash& F,const FView& View,float Dt)
{
    F.Age+=Dt;
    if(F.Age>=F.Life || !F.Burst.Mesh.IsValid()) F.Stop();
    else Pose(F,View);
}
}

void Flash(AVMState& S,int32 Blade,bool Parry,bool Art,FVector From,FVector At,const TArray<FVector>& Targets)
{
    if(!FApp::CanEverRender() || S.GetNetMode()==NM_DedicatedServer) return;
    auto* Player=Cast<AVMPilot>(UGameplayStatics::GetPlayerPawn(&S,0));
    if(Player && BladeArt::Start(S,Blade,Parry,Art,From,At,Targets,BladeArt::FView(*Player)))
        BladeArt::Sound(S,*Player,Blade,Parry,Parry?From:At);
}

void Visuals(AVMState& S,float Dt)
{
    BladeArt::ClearStale(S);
    if(!S.BladeFX || Dt<=0) return;
    TOptional<BladeArt::FView> View;
    for(auto& F:S.BladeFX->Slots) if(F.Life>0)
    {
        if(!View.IsSet())
        {
            auto* Player=Cast<AVMPilot>(UGameplayStatics::GetPlayerPawn(&S,0));
            if(!Player || (S.GetNetMode()==NM_Standalone && Player->Screen!=VM::None)) return;
            View.Emplace(*Player);
        }
        BladeArt::Advance(F,*View,Dt);
    }
}

#if !UE_BUILD_SHIPPING
bool TestArt(AVMState& S)
{
    using namespace BladeArt;
    if(!S.Test || S.GetNetMode()!=NM_Standalone || !S.Arena.IsValid()) return false;
    TGuardValue<TSharedPtr<FPool>> Saved(S.BladeFX,TSharedPtr<FPool>());
    const V Eye=S.Level.Start+Z*145,From=Eye+X*180,At=Eye+X*890;
    const FView View(Eye,X,1.,1.),Still(Eye,X,0.,.64);
    const TArray<V> Targets={At,At+Y*220,At-Y*145,At-X*120,At+X*220};
    int Checks=0,Errors=0,Peak=0;
    auto Check=[&](bool Ok,const TCHAR* What)
    {
        ++Checks;
        if(Ok) return;
        ++Errors;
        UE_LOG(LogTemp,Error,TEXT("VM BLADE FX FAIL %s"),What);
    };
    auto Triangles=[](const FPart& P)
    {
        auto* M=P.Mesh.Get();
        if(!M || !M->IsVisible() || !M->IsRegistered() || M->GetCollisionEnabled()!=ECollisionEnabled::NoCollision ||
            M->GetComponentTransform().ContainsNaN() || M->GetNumSections()!=1) return 0;
        const auto* Section=M->GetProcMeshSection(0);
        if(!Section) return 0;
        for(const auto& Vertex:Section->ProcVertexBuffer)
            if(Vertex.Position.ContainsNaN() || Vertex.Normal.ContainsNaN()) return 0;
        return Section->ProcIndexBuffer.Num()/3;
    };
    Check(!Start(S,-1,true,false,From,At,Targets,View) &&
          !Start(S,BladeCount,false,true,From,At,Targets,View) &&
          !Start(S,0,false,false,From,At,Targets,View) && !S.BladeFX,TEXT("invalid event"));
    TWeakObjectPtr<UProceduralMeshComponent> Burst;
    for(int Id=0;Id<BladeCount;++Id)
    {
        for(int Mode=1;Mode<=3;++Mode)
        {
            const bool Parry=(Mode&1)!=0,Art=(Mode&2)!=0;
            if(!Start(S,Id,Parry,Art,From,At,Targets,View)){Check(false,TEXT("start"));break;}
            auto& F=S.BladeFX->Slots[0];
            if(!F.Burst.Mesh.IsValid()){Check(false,TEXT("impact mesh"));break;}
            if(Id || Mode>1) Check(Burst==F.Burst.Mesh,TEXT("component reuse"));
            Burst=F.Burst.Mesh;
            Advance(F,View,.16f);
            const int Base=Triangles(F.Burst),Block=Triangles(F.Block),Bolt=Triangles(F.Beam);
            Check(Base>0 && (Parry?(Block>0 && Bolt>0):(!Block && !Bolt)),TEXT("impact and parry geometry"));
            const int Expected=!Art || Id==Sever?0:Id==Wire || Id==Frost?4:5;
            Check(F.Count==Expected,TEXT("contact count"));
            Pose(F,Still);
            const auto Fixed=Burst->GetComponentTransform();
            Advance(F,Still,.1f);
            Check(Fixed.Equals(Burst->GetComponentTransform()),TEXT("reduced motion"));
            Pose(F,View);
            Check(!Fixed.Equals(Burst->GetComponentTransform()),TEXT("animation"));
            int Detail=0;
            for(int I=0;I<F.Count;++I) Detail+=Triangles(F.Hits[I].Part);
            if(Expected) Check(Detail>0,TEXT("secondary targets"));
            Peak=FMath::Max(Peak,Base+Block+Bolt+Detail);
            Pose(F,FView(Eye+X*1800,X,1.,1.));
            Check(!Triangles(F.Block) && !Triangles(F.Beam) && !Triangles(F.Burst),TEXT("near plane"));
            Advance(F,View,1.f);
            Check(F.Life<=0 && !F.Count && !Burst->IsVisible(),TEXT("expiry"));
        }
    }
    Check(Peak>0 && Peak<2200,TEXT("geometry budget"));
    for(int I=0;I<FPool::Limit;++I)
        Check(Start(S,I%BladeCount,false,true,From,At,Targets,View),TEXT("pool fill"));
    Check(!Start(S,0,false,true,From,At,Targets,View) && Start(S,1,true,false,From,At,Targets,View) &&
          S.BladeFX && S.BladeFX->Slots.Num()==FPool::Limit,TEXT("bounded pool and parry priority"));
    if(S.BladeFX) S.BladeFX->Room=S.Run.Serial?0:1;
    Visuals(S,.01f);
    Check(!S.BladeFX && (!Burst.IsValid() || !Burst->IsRegistered()),TEXT("room reset"));
    UE_LOG(LogTemp,Display,TEXT("VM BLADE FX checks=%d peak_triangles=%d errors=%d"),Checks,Peak,Errors);
    return !Errors;
}
#endif
}
