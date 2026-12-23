#include "VMConversionArt.h"

#include "VMGame.h"
#include "VMConversion.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

// The room actor owns one mesh for the whole squad. The event list and
// scratch arrays have fixed upper bounds, even for a full squad using Fork.
struct FVMConversionView
{
    struct FCue
    {
        FVector From,To;
        TWeakObjectPtr<AVMPilot> Pilot;
        int32 Mode,Index,Generation;
        bool Hit,Weak;
        float Age,Life;
    };
    static constexpr int32 MaxCues=24,MaxQuads=1024;
    TArray<FCue,TInlineAllocator<MaxCues>> Cues;
    TWeakObjectPtr<UProceduralMeshComponent> Mesh;
    TArray<FVector> Points,Normals;
    TArray<FColor> Colors;
    int32 Room=INDEX_NONE,Capacity=0;

    void Quad(FVector A,FVector B,FVector C,FVector D,FVector N,FColor First,FColor Mid,FColor Last,FColor End)
    {
        if(Points.Num()>=4*MaxQuads) return;
        Points.Append({A,B,C,D});
        Normals.Append({N,N,N,N});
        Colors.Append({First,Mid,Last,End});
    }

    void Flush(AActor& Owner)
    {
        if(Points.IsEmpty())
        {
            if(Mesh.IsValid()) Mesh->SetVisibility(false);
            return;
        }
        if(!Mesh.IsValid())
        {
            auto* Part=NewObject<UProceduralMeshComponent>(&Owner);
            Part->SetupAttachment(Owner.GetRootComponent());
            Part->SetCanEverAffectNavigation(false);
            Part->SetGenerateOverlapEvents(false);
            Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Part->SetCastShadow(false);
            Part->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Surface/M_Composite.M_Composite")));
            Part->RegisterComponent();
            Mesh=Part;
            Capacity=0;
        }
        Mesh->SetVisibility(true);
        const int Count=Points.Num()/4;
        const bool Grow=Count>Capacity;
        if(Grow) Capacity=FMath::RoundUpToPowerOfTwo(uint32(FMath::Max(128,Count)));
        // Inactive quads collapse onto a live vertex so the bounds never
        // stretch to the world origin. Reuse the index buffer between shots.
        const FVector Pad=Points[0];
        while(Points.Num()<4*Capacity)
        {
            Points.Add(Pad);
            Normals.Add(FVector::UpVector);
            Colors.Add(FColor::Black);
        }
        if(Grow)
        {
            TArray<int32> Indices;
            Indices.Reserve(Capacity*6);
            for(int I=0;I<Capacity*4;I+=4) Indices.Append({I,I+2,I+1,I,I+3,I+2});
            Mesh->CreateMeshSection(0,Points,Indices,Normals,{},Colors,{},false);
        }
        else Mesh->UpdateMeshSection(0,Points,Normals,{},Colors,{});
        Points.Reset();
        Normals.Reset();
        Colors.Reset();
    }
};

namespace VMConversionArt
{
namespace
{
using V=FVector;
using C=FColor;
using FCue=FVMConversionView::FCue;
constexpr int32 Prime=VMConversion::Mark;
const C White(255,239,197,230);
const C Ink(4,3,12,0);

float Unit(float N){return FMath::Clamp(N,0.f,1.f);}

// The composite material reads linear RGB and treats alpha as emission.
struct FPalette
{
    C Core,Edge,Shade;
    explicit FPalette(int Mode)
    {
        const uint32 RGB=VMConversion::Color(Mode==Prime?VMConversion::Delay:Mode);
        const FLinearColor Base=FLinearColor::FromSRGBColor(C(RGB>>16,RGB>>8,RGB,255));
        Core=Base.ToFColor(false);
        Core.A=162;
        Edge=(Base*Base*.82f).ToFColor(false);
        Edge.A=107;
        Shade=(Base*Base*.34f).ToFColor(false);
        Shade.A=15;
    }
};

// A strip only rotates across its short axis. Its two ends stay on the
// server's exact contact line under camera roll, strafe and spectator views.
struct FBrush
{
    FVMConversionView& View;
    const V Eye,Aim;
    const float Motion;

    void Band(V A,V B,float W0,float W1,C Color0,C Color1) const
    {
        const V N=(Eye-A).GetSafeNormal();
        const V Across=(N^(B-A)).GetSafeNormal();
        View.Quad(A-Across*W0,B-Across*W1,B+Across*W1,A+Across*W0,N,Color0,Color1,Color1,Color0);
    }

    void Gem(V A,V B,float Width,C Shade,C Color,C Tip) const
    {
        const V N=(Eye-A).GetSafeNormal();
        const V W=(N^(B-A)).GetSafeNormal()*Width;
        const V Joint=A+(B-A)*.38;
        View.Quad(A,Joint-W,B,Joint,N,Shade,Color,Tip,Tip);
        View.Quad(A,Joint,B,Joint+W,N,Shade,Tip,Tip,Shade);
    }

    bool Visible(V P) const {return ((P-Eye)|Aim)>55 && V::DistSquared(P,Eye)<10000.*10000.;}

    // Secondary rays can cross the shooter's near plane. Clip their visible
    // length instead of ever drawing a ribbon across the entire screen.
    bool Clip(V& A,V& B) const
    {
        const double Start=((A-Eye)|Aim)-65;
        const double End=((B-Eye)|Aim)-65;
        if(Start<=0 && End<=0) return false;
        if(Start<0) A+=(B-A)*(-Start/(End-Start));
        if(End<0) B+=(A-B)*(-End/(Start-End));
        return V::DistSquared(A,B)>12.*12.;
    }

    void Tracer(const FCue& E,const FPalette& Paint,float T,float Fade) const
    {
        V A=E.From,B=E.To;
        if(!Clip(A,B)) return;
        const bool Bank=E.Mode==VMConversion::Bank;
        const V Flight=B-A;
        const V Front=(Eye-A).GetSafeNormal();
        const V Axis=Flight.GetSafeNormal();
        const V Across=(Front^Axis).GetSafeNormal();
        const float Width=FMath::Clamp(float(V::Dist(A,Eye))*.0021f,.55f,5.5f)*Fade*(Bank?1.15f:1.18f);
        const float Move=FMath::Lerp(.4f,T,Motion);
        const V Tail=A+Flight*(Move*Move*.9);
        // Dark edges keep the bright center readable against pale terrain.
        Band(Tail,B,Width*1.64f,Width*.74f,Ink,Paint.Shade);
        const V Lift=Front*(Width*.48f);
        Band(Tail+Lift,B+Lift,Width*1.08f,Width*.44f,Paint.Edge,Paint.Core);
        const float Speed=1.f-FMath::Square(1.f-Move);
        const V Point=A+Flight*Speed+Lift*2;
        if(Bank)
        {
            // Twin cyan rails diverge after reflection and converge at impact.
            for(int Side:{-1,1})
            {
                const V Mid=Point+Across*(Side*Width*6);
                Band(Tail,Mid,0,Width*.62f,Paint.Shade,Paint.Core);
                Band(Mid,B,Width*.62f,0,Paint.Core,Paint.Edge);
            }
            Gem(Point-Flight*FMath::Min(.13f,Speed),Point,Width*2.5f,Paint.Edge,Paint.Core,White);
        }
        else
        {
            // A staggered trio of gold arrowheads on each arm of the split.
            for(int I=0;I<3;++I)
            {
                const float U=(.36f+.29f*I)*Speed;
                const V Head=A+Flight*U+Lift*2;
                const double Long=FMath::Min(Flight.Size()*.065,Width*(11.+2*I));
                for(int Side:{-1,1})
                    Band(Head-Axis*Long+Across*(Width*Side*4.),Head,Width*.38f,Width*1.25f,Paint.Edge,White);
            }
        }
    }

    void Contact(V P,const FPalette& Paint,bool Bank,bool Hit,float T,float Fade) const
    {
        if(!Visible(P)) return;
        const V N=(Eye-P).GetSafeNormal();
        const V X=((FMath::Abs(N.Z)>.97?V::ForwardVector:V::UpVector)^N).GetSafeNormal();
        const V Y=N^X;
        const double Radius=FMath::Min(54.,V::Dist(Eye,P)*.042)*(Hit?1.:.75);
        const V Center=P+N*FMath::Min(12.,Radius*.29);
        const int Count=Bank?4:3;
        const double Phase=FMath::Lerp(.42f,T,Motion);
        for(int J=0;J<Count;++J)
        {
            const double Angle=UE_TWO_PI*J/Count+(Bank?.785:1.57)+Phase*(Bank?-.42:.65);
            const V Dir=X*FMath::Cos(Angle)+Y*FMath::Sin(Angle);
            const V A=Center+Dir*(Radius*(.28+.55*Phase));
            const V B=Center+Dir*(Radius*(.9+.45*Phase));
            Gem(A,B,Radius*.145*Fade,Paint.Shade,Paint.Core,Hit?White:Paint.Edge);
            if(Hit)
            {
                const V Flare=(N^Dir)*Radius*.35;
                Band(A-Flare,A,0,Radius*.069*Fade,Paint.Edge,White);
                Band(A,A+Flare,Radius*.069*Fade,0,White,Paint.Edge);
            }
        }
    }

    // Negative space in the center leaves the eye or torso available for
    // the follow-up shot. The pips count down even at zero camera motion.
    void Dial(V P,const FPalette& Paint,double Radius,bool Weak,float T) const
    {
        if(!Visible(P)) return;
        const V N=(Eye-P).GetSafeNormal();
        const V X=((FMath::Abs(N.Z)>.97?V::ForwardVector:V::UpVector)^N).GetSafeNormal();
        const V Y=N^X;
        const double R=FMath::Min(V::Dist(P,Eye)*.135,Radius);
        const V Center=P+N*(R*.42);
        const float Width=FMath::Clamp(float(R*.048),.85f,3.5f);
        const double Angle=Weak?0.:UE_DOUBLE_PI*.25;
        const double Offset=(1.-Unit(T*6))*Motion;
        auto Radial=[&](double A){return X*FMath::Cos(A)+Y*FMath::Sin(A);};
        for(int I=0;I<4;++I)
        {
            const V D=Radial(Angle+I*UE_DOUBLE_PI*.5);
            const V Tangent=N^D;
            const V Corner=Center+D*(R*(1.+Offset*.23));
            const V Start=Corner-D*(R*(Weak?.25:.12));
            for(int Sign:{-1,1})
            {
                const V Far=Start+Tangent*(R*Sign*(Weak?.25:.34));
                Band(Far,Corner,Width,Width*1.9f,Ink,Paint.Edge);
                Band(Far+N,Corner+N,Width*.5f,Width,Paint.Core,White);
            }
        }
        for(int I=0;I<12;++I)
        {
            if(I>=12*(1.f-T)) break;
            const V D=Radial(UE_DOUBLE_PI*(.5+I/6.));
            const V A=Center+D*(1.22*R);
            Gem(A,A+D*((I%3?.11:.2)*R),Width*1.26f,Paint.Shade,Paint.Core,White);
        }
    }

    void Detonate(V P,const FPalette& Paint,float T,float Fade) const
    {
        if(!Visible(P)) return;
        const V N=(Eye-P).GetSafeNormal();
        const V X=((FMath::Abs(N.Z)>.97?V::ForwardVector:V::UpVector)^N).GetSafeNormal();
        const V Y=N^X;
        const float Ease=FMath::Lerp(.49f,1-FMath::Square(1-T),Motion);
        const double Radius=FMath::Min(FMath::Clamp(V::Dist(Eye,P)*.058,64.,154.),V::Dist(Eye,P)*.15);
        const V Center=P+N*(.31*Radius);
        // Shattered clock face. Two nested hexagons counter-rotate while
        // the cut crystal hands fan out through their missing corners.
        for(int I=0;I<12;++I)
        {
            const double Spin=I%2?-.68:.68;
            const double A=I*UE_DOUBLE_PI/6+Spin*Ease;
            const V D=X*FMath::Cos(A)+Y*FMath::Sin(A);
            const V Side=N^D;
            const V Root=Center+D*Radius*((I%2?.24:.35)+Ease*.39);
            const V Tip=Root+D*Radius*(I%2?.32:.72)+Side*Radius*.11;
            Gem(Root,Tip,Radius*Fade*(I%2?.046:.097),Paint.Shade,Paint.Core,White);
            const V Crown=Center+D*Radius*((I%2?.3:.15)+Ease*.57);
            const V Turn=D*.5+Side*.866;
            const V End=Center+Turn*Radius*((I%2?.3:.15)+Ease*.57);
            Band(FMath::Lerp(Crown,End,.13),FMath::Lerp(Crown,End,.87),
                Radius*.025*Fade,Radius*.012*Fade,Paint.Core,Paint.Edge);
        }
    }

    void Draw(const FCue& E) const
    {
        const FPalette Paint(E.Mode);
        const float T=Unit(E.Age/E.Life);
        const float Fade=1-FMath::SmoothStep(.4f,1.f,T);
        if(E.Mode==VMConversion::Delay)
        {
            Detonate(E.To,Paint,T,Fade);
            return;
        }
        const bool Bank=E.Mode==VMConversion::Bank;
        Tracer(E,Paint,T,Fade);
        if(Bank) Contact(E.From,Paint,true,false,T,Fade);
        if(E.Hit) Contact(E.To,Paint,Bank,true,T,Fade);
    }
};

bool CanRender(const AVMState& S)
{
    return S.GetNetMode()!=NM_DedicatedServer && FApp::CanEverRender() && S.Arena.IsValid();
}

void Queue(AVMState& S,AVMPilot* Pilot,int32 Mode,V From,V To,bool Hit,int32 Index,bool Weak)
{
    if(!S.ConversionView || S.ConversionView->Room!=S.Run.Serial)
    {
        S.ConversionView=MakeShared<FVMConversionView>();
        S.ConversionView->Room=S.Run.Serial;
    }
    auto& Cues=S.ConversionView->Cues;
    if(Mode==Prime)
    {
        // Only the owner sees the full timing dial. A teammate's next hit
        // cannot complete this pair and must not resemble a fresh mark.
        Cues.RemoveAll([&](const FCue& E){return E.Mode==Prime && E.Pilot.Get()==Pilot;});
    }
    if(Cues.Num()>=FVMConversionView::MaxCues)
    {
        const int Oldest=Cues.IndexOfByPredicate([](const FCue& E){return E.Mode!=Prime;});
        if(Oldest==INDEX_NONE) return;
        Cues.RemoveAt(Oldest,1,EAllowShrinking::No);
    }
    const int32 Generation=S.Foes.IsValidIndex(Index)?S.Foes[Index].Reinforcement:INDEX_NONE;
    const float Life=Mode==VMConversion::Delay?.44f:Mode==Prime?VMConversion::PairTime:.235f;
    Cues.Add(FCue{From,To,Pilot,Mode,Index,Generation,Hit,Weak,0.f,Life});
}

bool DrawPrime(const FBrush& Brush,const AVMState& S,const FCue& E)
{
    const auto* P=E.Pilot.Get();
    if(!P || !S.Foes.IsValidIndex(E.Index)) return false;
    const auto& F=S.Foes[E.Index];
    if(F.Reinforcement!=E.Generation || F.HP<=0) return false;
    const FPalette Paint(Prime);
    if(!P->IsLocallyControlled())
    {
        if(E.Age>.18f) return false;
        Brush.Contact(E.From,Paint,true,false,E.Age/.18f,1.f-E.Age/.18f);
        return true;
    }
    // The multicast and replicated pilot properties may arrive on different
    // frames. A brief grace period bridges the first network update.
    const bool Active=P->PrimeFoe==E.Index && P->PrimeWeak==E.Weak && P->PrimeTime>0;
    if(!Active && (P->HasAuthority() || E.Age>.13f)) return false;
    V Point=E.From;
    if(S.Puppets.IsValidIndex(E.Index) && S.Puppets[E.Index].Actor.IsValid())
    {
        const auto& Model=S.Puppets[E.Index].Model;
        Point=E.Weak?Model.WeakSpot():Model.Core();
    }
    // Use the same hit radii as the weapon trace. Only the small margin
    // outside each hit zone grows with range to keep the dial legible.
    const double Bound=F.Size()*(E.Weak?(F.Type==0?14:18):(F.Type==0?42:F.Type==1?64:48));
    const double Radius=Bound*1.12+FMath::Clamp(V::Dist(Brush.Eye,Point)*.005,3.,19.);
    const float T=Active?1.f-Unit(P->PrimeTime/E.Life):E.Age/E.Life;
    if(S.Clear(Brush.Eye,Point)) Brush.Dial(Point,Paint,Radius,E.Weak,T);
    return true;
}
}

bool Visible(const AVMState& State)
{
    if(!State.ConversionView || State.ConversionView->Room!=State.Run.Serial) return false;
    const auto* Mesh=State.ConversionView->Mesh.Get();
    return Mesh && Mesh->IsRegistered() && Mesh->IsVisible() && Mesh->GetNumSections()>0;
}

void Tick(AVMState& State,float Dt)
{
    if(!CanRender(State)) return;
    auto* Pilot=Cast<AVMPilot>(UGameplayStatics::GetPlayerPawn(&State,0));
    if(!Pilot || (State.GetNetMode()==NM_Standalone && Pilot->Screen!=VM::None)) return;
    auto& Pool=State.ConversionView;
    // Recover the player's own prime from reliable replicated state if its
    // cosmetic event was dropped. Never infer a mark from a nearby enemy.
    if(Pilot->PrimeTime>0 && State.Foes.IsValidIndex(Pilot->PrimeFoe) && State.Run.Stage==VM::Fight &&
        (!Pool || !Pool->Cues.ContainsByPredicate([&](const FCue& E){return E.Mode==Prime && E.Pilot.Get()==Pilot;})))
    {
        Queue(State,Pilot,Prime,State.Foes[Pilot->PrimeFoe].Pos,V::ZeroVector,true,Pilot->PrimeFoe,Pilot->PrimeWeak);
    }
    if(!Pool || Pool->Cues.IsEmpty() || Pool->Room!=State.Run.Serial) return;
    const FBrush Brush{*Pool,Pilot->Origin(),Pilot->GetControlRotation().Vector(),Unit(Pilot->Shake)};
    for(int I=Pool->Cues.Num()-1;I>=0;--I)
    {
        auto& E=Pool->Cues[I];
        const bool Done=E.Mode==Prime?!DrawPrime(Brush,State,E):E.Age>=E.Life;
        if(Done)
        {
            Pool->Cues.RemoveAt(I,1,EAllowShrinking::No);
            continue;
        }
        if(E.Mode!=Prime) Brush.Draw(E);
        E.Age+=Dt;
    }
    Pool->Flush(*State.Arena.Get());
}
}

void AVMState::ConversionFX_Implementation(AVMPilot* Pilot,int32 Mode,FVector_NetQuantize10 From,
    FVector_NetQuantize10 To,int32 Room,bool Hit,int32 Index,bool Weak)
{
    if(Room!=Run.Serial || Room!=Seen || Mode<=VMConversion::Stock || Mode>VMConversion::Mark ||
        !VMConversionArt::CanRender(*this) || From.ContainsNaN() || To.ContainsNaN()) return;
    VMConversionArt::Queue(*this,Pilot,Mode,From,To,Hit,Index,Weak);
}
