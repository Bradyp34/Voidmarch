#include "VMArena.h"
#include "VMGame.h"
#include "VMVisit.h"
#include "VMesh.h"
#include "Components/CapsuleComponent.h"

namespace VMArena
{
using V=FVector;
static V Z(double H) { return V(0,0,H); }
static V Ray(double A) { return V(FMath::Cos(A),FMath::Sin(A),0); }
static V Feet(const AVMPilot* P) { return P->GetActorLocation()-Z(P->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()); }

static const FVMFoe* Source(const AVMState* S)
{
    const FVMRun& R=S->Run;
    if(R.Stage!=VM::Fight || !R.Boss() || R.Countdown>0 || R.Destination()<0 || R.Destination()>=VMTravel::Count) return nullptr;
    return S->Foes.FindByPredicate([](const FVMFoe& F){ return F.Boss && F.HP>0 && F.Arrival>=1; });
}

static float Windup(const FVMRun& R) { return 2.85f-.22f*R.ArenaPhase; }
// One replicated clock covers both impacts. The crater becomes a refuge
// during the second warning, even if the target or boss has since moved.
static constexpr float Scatter=1.75f;
static bool DoubleStrike(const FVMRun& R)
{
    const int32 Id=R.Destination();
    return Id==4 || Id==6 || Id==9;
}
static bool Shards(const FVMRun& R) { return DoubleStrike(R) && R.ArenaTime<=Scatter; }
float UntilHit(const FVMRun& R)
{
    return R.ArenaTime-(DoubleStrike(R) && !Shards(R)?Scatter:0.f);
}

// A single immutable footprint drives damage on the host and cues on every peer.
// The strike locks both its aim and the boss phase at the start of the warning.
struct FPattern
{
    struct FBand
    {
        V Center,Axis;
        static constexpr double HalfLength=1450.;
        bool Contains(V At,double Width) const
        {
            const V D=At-Center;
            return FMath::Abs(D|Axis)<=HalfLength && FMath::Abs(D.X*Axis.Y-D.Y*Axis.X)<=Width;
        }
    };
    TArray<FBand,TInlineAllocator<3>> Bands;
    V U,W;
    TArray<V,TInlineAllocator<9>> Centers;
    double Inner=0,Outer=0;
    const bool Alternate;
    explicit FPattern(const FVMRun& R): Alternate(VMVisit::AlternateBoss(R))
    {
        const int32 Phase=R.ArenaPhase;
        const V C=R.ArenaPoint;
        const double Turn=Alternate?(uint32(R.Seed)%16)*UE_DOUBLE_PI/16.:0.;
        const double Angle=(R.ArenaCycle-1)*UE_DOUBLE_PI*.25+R.Leg*.17+Turn;
        U=Ray(Angle);
        W=V(-U.Y,U.X,0);
        Centers.Add(C);
        switch(R.Destination())
        {
        case 0:
            Outer=180+Phase*20;
            if(Alternate)
            {
                // A continuous hedgerow cuts the arena. Sidestep across it.
                for(int32 I=-2-Phase;I<=2+Phase;++I)
                    if(I) Centers.Add(C+U*(I*255));
                break;
            }
            for(int32 I=0;I<2+Phase;++I)
                Centers.Add(C+Ray(Angle+(I%2)*UE_DOUBLE_PI+(I/2)*UE_DOUBLE_PI*.5)*370);
            break;
        case 1:
            Outer=Alternate?340+Phase*55:615+Phase*95;
            if(Alternate) Bands.Add(FBand{C,U});
            break;
        case 2: break; // Whole arena, occluded by cover.
        case 3:
            if(Alternate)
            {
                // Each hollow sits beyond the edge of the opposite floe.
                Centers[0]+=U*360;
                Centers.Add(C-U*360);
                Inner=210-Phase*15;
                Outer=455+Phase*25;
                break;
            }
            Centers[0]+=U*440;
            Inner=270-Phase*25;
            Outer=625+Phase*40;
            break;
        case 4:
            if(Alternate)
            {
                // Three aligned craters, then a perpendicular trail of debris.
                Outer=250+Phase*25;
                for(int Sign:{-1,1}) Centers.Add(C+U*(Sign*650));
                if(Shards(R))
                {
                    Outer=145+Phase*15;
                    Centers.Reset();
                    for(int Sign:{-1,1})
                        for(int I=0;I<2+Phase;++I)
                            Centers.Add(C+W*(Sign*(460+I*315)));
                }
                break;
            }
            Outer=305+Phase*24;
            if(Shards(R))
            {
                Outer=172+Phase*15;
                Centers.Reset();
                for(int32 I=0;I<6+Phase;++I)
                    Centers.Add(C+Ray(2*UE_DOUBLE_PI*I/(6+Phase)+R.ArenaCycle)*510);
            }
            break;
        case 5:
            Outer=115+Phase*20;
            Bands.Add(FBand{C,U});
            if(Alternate)
            {
                for(int Sign:{-1,1}) Bands.Add(FBand{C+W*(Sign*575),U});
            }
            else Bands.Add(FBand{C,W});
            break;
        case 6:
            if(Alternate)
            {
                // Two intersecting rifts scissor across the old safe lanes.
                Outer=140+Phase*17;
                const double Twist=Shards(R)?UE_DOUBLE_PI*.25:0.;
                Bands.Add(FBand{C,Ray(Angle+Twist)});
                Bands.Add(FBand{C,Ray(Angle+Twist+UE_DOUBLE_PI*.5)});
            }
            else
            {
                // The first impact is the safe eye on the second beat.
                Inner=Shards(R)?320-Phase*20:0;
                Outer=Shards(R)?960+Phase*70:370+Phase*30;
            }
            break;
        case 7:
            if(Alternate)
            {
                // A low sulphur wave passes in two directions. Jump the
                // entire fault or step behind the fork before it erupts.
                Outer=192+Phase*25;
                Bands.Add(FBand{C,Ray(Angle-.36)});
                Bands.Add(FBand{C,Ray(Angle+.36)});
            }
            else
            {
                Outer=210+Phase*15;
                for(int32 I=0;I<5+Phase;++I)
                    Centers.Add(C+Ray(Angle+2*UE_DOUBLE_PI*I/(5+Phase))*665);
            }
            break;
        case 8:
            if(Alternate)
            {
                // A wake of offset, overlapping pools. The tide does not
                // splash onto the dry islands marked in green.
                Inner=170-Phase*15;
                Outer=440+Phase*27;
                for(int32 I=0;I<3;++I)
                {
                    const V Island=C+Ray(Angle+2*UE_DOUBLE_PI*I/3.)*400;
                    if(I) Centers.Add(Island);
                    else Centers[0]=Island;
                }
            }
            else
            {
                // The airborne cloud has a narrow edge on the upwind side.
                Outer=315+Phase*24;
                for(int32 I=0;I<3;++I)
                    for(int Sign:{-1,1}) Centers.Add(C+U*((I+1)*390)+W*(Sign*(I+1)*140));
            }
            break;
        case 9:
            if(Alternate)
            {
                // Lightning walks from the centre bolt to a pair of forks.
                Outer=214+Phase*20;
                const V Along=Shards(R)?W:U;
                const V Across=Shards(R)?U:W;
                for(int Sign:{-1,1})
                {
                    Centers.Add(C+Along*(Sign*410));
                    for(int Side:{-1,1})
                        Centers.Add(C+Along*(Sign*750)+Across*(Side*315));
                }
            }
            else
            {
                // A single broad corridor splits into two thin crosswinds.
                Outer=Shards(R)?164+Phase*19:245+Phase*20;
                if(!Shards(R)) Bands.Add(FBand{C,U});
                else for(int Sign:{-1,1}) Bands.Add(FBand{C+U*(Sign*385),W});
            }
            break;
        }
    }

    bool Exposed(const AVMState* S,V At,bool Crouched) const
    {
        const FVMRun& R=S->Run;
        if(R.Destination()==8 && !Alternate && Crouched) return false;
        if((R.Destination()==1 || ((R.Destination()==2 || R.Destination()==7) && Alternate)) && At.Z-S->Level.Floor(At)>22) return false;
        if(R.Destination()==2) return (Alternate || !Crouched) && S->Clear(R.ArenaPoint,At+Z(90));
        if(!Bands.IsEmpty())
        {
            for(const FBand& Band:Bands)
                if(Band.Contains(At,Outer)) return true;
            return false;
        }
        for(V C:Centers)
        {
            const double D=V::Dist2D(At,C);
            if(D>=Inner && D<=Outer) return true;
        }
        return false;
    }
};

void Step(AVMState* S,float Dt)
{
    if(!S->HasAuthority() || Dt<=0) return;
    FVMRun& R=S->Run;
    const FVMFoe* Boss=Source(S);
    if(!Boss)
    {
        R.ArenaTime=0;
        R.ArenaCycle=0;
        return;
    }
    // Each warning applies once, even inside overlapping footprints.
    const bool Armed=R.ArenaTime>0;
    const float Next=R.ArenaTime-FMath::Min(Dt,.1f);
    if(Armed && Next<=(DoubleStrike(R) && !Shards(R)?Scatter:0.f))
    {
        const FPattern Shape(R);
        if(DoubleStrike(R) && !Shards(R))
        {
            const auto Tint=R.Destination()==4?0xFF6826u:VMTravel::Place(R.Destination()).Tint;
            S->FX(R.ArenaPoint,R.ArenaPoint,Tint,float(Shape.Outer),11);
        }
        for(AVMPilot* P:S->Team())
        {
            if(P->Kit.HP<=0) continue;
            if(Shape.Exposed(S,Feet(P),P->bIsCrouched))
                P->Wound(18.f+5*R.ArenaPhase+R.Leg*.4f,FVMThreat::Arena(R));
            else if(VMEvade::Armed(*P) && Shape.Exposed(S,P->Evade.Feet,P->Evade.Crouched))
                VMEvade::Escaped(*P,INDEX_NONE,R.ArenaPoint);
        }
    }
    R.ArenaTime=Next;
    // Finish promises already shown to the squad, but never start a
    // competing floor puzzle during a signature cast or its punish window.
    if(Armed || Boss->RupturePhase || Boss->BrokenTime>0) return;
    if(R.ArenaCycle && R.ArenaTime>-(5.3f-.8f*R.ArenaPhase)) return;
    TArray<AVMPilot*> Crew=S->Team();
    Crew.RemoveAll([](const AVMPilot* P){return P->Kit.HP<=0;});
    if(Crew.IsEmpty()) return;
    R.ArenaPoint=Feet(Crew[R.ArenaCycle%Crew.Num()]);
    R.ArenaPoint.Z=S->Level.Floor(R.ArenaPoint);
    if(R.Destination()==2) R.ArenaPoint=V(Boss->Pos)+Z(100);
    ++R.ArenaCycle;
    R.ArenaPhase=Boss->Phase();
    R.ArenaTime=Windup(R)+(DoubleStrike(R)?Scatter:0);
}

bool Safe(const AVMState* S,const AVMPilot* P)
{
    return !P || P->Kit.HP<=0 || S->Run.ArenaTime<=0 || !Source(S)
        || !FPattern(S->Run).Exposed(S,Feet(P),P->bIsCrouched);
}

const TCHAR* AttackTitle(int32 World)
{
    static const TCHAR* Names[]={TEXT("Thorn bloom"),TEXT("Moonquake"),TEXT("Solar flare"),TEXT("Ice ring"),TEXT("Meteor fall"),TEXT("Rift cross"),
        TEXT("Event horizon"),TEXT("Magma crown"),TEXT("Spore gale"),TEXT("Arc switch")};
    static_assert(UE_ARRAY_COUNT(Names)==VMTravel::Count);
    return World>=0 && World<VMTravel::Count?Names[World]:TEXT("");
}

const TCHAR* AttackTitle(const FVMRun& R)
{
    static const TCHAR* Names[]={TEXT("Briar wall"),TEXT("Tidal fault"),TEXT("Dust front"),TEXT("Twin floes"),TEXT("Meteor train"),TEXT("Rift lattice"),
        TEXT("Gravity shear"),TEXT("Sulfur wave"),TEXT("Toxic tide"),TEXT("Storm forks")};
    static_assert(UE_ARRAY_COUNT(Names)==VMTravel::Count);
    const int32 Planet=R.Destination();
    return Planet>=0 && Planet<VMTravel::Count && VMVisit::AlternateBoss(R)?Names[Planet]:AttackTitle(Planet);
}

FString Hint(const AVMState* S,const AVMPilot* P)
{
    const FVMRun& R=S->Run;
    if(!P || P->Kit.HP<=0 || R.ArenaTime<=0 || !Source(S)) return {};
    return FString::Printf(TEXT("%.1f s"),UntilHit(R));
}

struct FVisual
{
    TWeakObjectPtr<UProceduralMeshComponent> Mesh;
    int32 Cycle=0;
    bool Fired=false;
    float Wait=0;
};

bool WarningVisible(const AVMState* S)
{
    const auto* M=S->ArenaView?S->ArenaView->Mesh.Get():nullptr;
    return M && M->IsRegistered() && M->IsVisible() && M->GetNumSections()>0 &&
        M->GetOwner() && !M->GetOwner()->IsHidden();
}

void Clear(AVMState* S)
{
    if(!S->ArenaView) return;
    if(auto* M=S->ArenaView->Mesh.Get()) M->DestroyComponent();
    S->ArenaView.Reset();
}

void Visuals(AVMState* S,float Dt)
{
    const FVMRun& R=S->Run;
    if(!S->Arena.IsValid() || S->GetNetMode()==NM_DedicatedServer || !R.ArenaCycle || R.ArenaTime<-.38f || !Source(S))
    {
        Clear(S);
        return;
    }
    if(!S->ArenaView) S->ArenaView=MakeShared<FVisual>();
    FVisual& View=*S->ArenaView;
    const bool Fired=R.ArenaTime<=0;
    View.Wait-=Dt;
    const int32 Beat=2*R.ArenaCycle+int(Shards(R));
    if(View.Cycle!=Beat || Fired!=View.Fired)
    {
        S->Sound(Fired?11:6,.65f,Fired?.78f:1.25f);
        View.Cycle=Beat;
        View.Fired=Fired;
    }
    else if(View.Wait>0) return;
    View.Wait=1.f/16;

    static constexpr uint32 Tint[]={0xff80fb60,0xffc29fff,0xffffac33,0xff67e7ff,0xffff6826,0xffff459b,
        0xffec86ff,0xffffcc39,0xffbcff4e,0xff64dfff};
    static_assert(UE_ARRAY_COUNT(Tint)==VMTravel::Count);
    const uint32 Light=Fired?0xfffff8ce:Tint[R.Destination()],Hot=0xffff3e37;
    const double T=1.-FMath::Max(0.f,UntilHit(R))/(Shards(R)?Scatter:Windup(R));
    const double Burst=Fired?1.+R.ArenaTime/.38:0.;
    const double H=5.+Burst*135.;
    const V C=R.ArenaPoint;
    const FPattern Shape(R);
    FVMesh Art;
    auto Floor=[&](V P){ P.Z=S->Level.Floor(P)+6; return P; };
    auto Line=[&](V A,V B,double Width,uint32 Color)
    {
        Art.Tube(Floor(A),Floor(B),Width,Width,Color,5);
    };
    if(Shards(R) && !Fired && (R.Destination()==4 || (R.Destination()==6 && !Shape.Alternate)))
    {
        for(int I=0;I<32;++I)
            Line(C+Ray(I*UE_DOUBLE_PI/16)*240,C+Ray((I+1)*UE_DOUBLE_PI/16)*240,4,0xFF79F8BE);
    }
    if(R.Destination()==2)
    {
        if(Shape.Alternate)
        {
            // The low wavefront signals a jump. Solar flare rises from the boss.
            const V Base=Floor(C)+Z(26);
            Art.Oval(Base,V(80+30*T,80+30*T,22),Light);
            const double Radius=185+520*T;
            for(int32 I=0;I<48;++I)
                Line(C+Ray(2*UE_DOUBLE_PI*I/48)*Radius,C+Ray(2*UE_DOUBLE_PI*(I+1)/48)*Radius,7,Hot);
        }
        else
        {
            Art.Oval(C,V(40+36*T),Light);
            Art.Tube(Floor(C),C,15,6,Light);
        }
        for(int32 I=0;I<48;++I)
        {
            const V D=Ray(2*UE_DOUBLE_PI*I/48);
            const double Range=S->Trace(C,D,4800);
            for(double X=55;X<Range;X+=145)
            {
                if(Shape.Alternate)
                {
                    const V N(-D.Y,D.X,0);
                    const V Crest=C+D*(X+55*T);
                    const double Width=FMath::Min(64.,X*.055);
                    if(X+55*T<Range) Line(Crest-N*Width,Crest+N*Width,Fired?12:6,Light);
                }
                else Line(C+D*X,C+D*FMath::Min(X+55+88*T,Range),Fired?10:4,Light);
            }
        }
    }
    else if(!Shape.Bands.IsEmpty())
    {
        for(const auto& Band:Shape.Bands)
        {
            const V D=Band.Axis;
            const V N(-D.Y,D.X,0);
            const double Stride=Band.HalfLength/20.;
            for(int Sign:{-1,1})
            {
                const V End=Band.Center+D*(Sign*Band.HalfLength);
                Line(End-N*Shape.Outer,End+N*Shape.Outer,5,Light);
            }
            for(int I=-20;I<20;++I)
            {
                const V A=Band.Center+D*(I*Stride),B=A+D*Stride;
                for(int Sign:{-1,1})
                {
                    V Edge=N*(Sign*Shape.Outer);
                    Line(A+Edge,B+Edge,5,Light);
                    if(I%2==0) Line(A+Edge*T,B+Edge*T,4,Hot);
                }
                if(R.Destination()==7)
                {
                    const V Coal=N*(Shape.Outer*.7);
                    Art.Tube(Floor(A-Coal)+Z(12),Floor(B+Coal)+Z(12),5,3,Hot,4);
                }
                if(R.Destination()==9)
                {
                    const V Bolt=N*Shape.Outer*(I%2?.54:-.54);
                    Art.Tube(Floor(A+Bolt)+Z(25),Floor(B-Bolt)+Z(25),6,4,Light,5);
                }
                if(R.Destination()==6 && I%4==0)
                {
                    for(int Sign:{-1,1})
                    {
                        const V Base=Floor(A+N*(Sign*Shape.Outer));
                        Art.Tube(Base,Base+Z(38+46*T),9,1,Light,4);
                    }
                }
                if(R.Destination()==1)
                {
                    const V Crest=N*Shape.Outer*(I%2?.21:-.21);
                    Line(A+Crest,B-Crest,Fired?12:6,Light);
                }
                if(Fired) Art.Tube(Floor(A),Floor(A)+Z(H),10,2,Light,6);
            }
        }
    }
    else for(const V& Center:Shape.Centers)
    {
        const double Inner=Shape.Inner,Outer=Shape.Outer;
        // Mark both safe hollows with inward chevrons. The rings overlap
        // along the middle, where the safest exit can be hard to read.
        if(Inner && Shape.Alternate && !Fired)
            for(int I=0;I<6;++I)
            {
                const V D=Ray(UE_DOUBLE_PI*I/3.);
                const V N(-D.Y,D.X,0);
                for(int Sign:{-1,1})
                    Line(Center+D*(Inner*.7)+N*(Sign*26),Center+D*(Inner*.5),5,0xFF79F8BE);
            }
        const int Count=Outer>400?64:32;
        for(int I=0;I<Count;++I)
        {
            const V A=Ray(2*UE_DOUBLE_PI*I/Count),B=Ray(2*UE_DOUBLE_PI*(I+1)/Count);
            Line(Center+A*Outer,Center+B*Outer,5,Light);
            if(Inner) Line(Center+A*Inner,Center+B*Inner,5,Light);
            if(I%2==0)
            {
                const double Clock=Inner+(Outer-Inner)*T;
                Line(Center+A*Clock,Center+B*Clock,5,Hot);
                Line(Center+A*(Outer-33),Center+A*Outer,4,Hot);
                const V Base=Floor(Center+A*(Outer-12));
                if(R.Destination()==0 || R.Destination()==3)
                    Art.Tube(Base,Base+Z(H+28*T)-A*18,9+Burst*8,1,Light,5);
                if(Fired && R.Destination()==1)
                    Art.Tube(Base,Base+Z(H*.55),10,3,Light,6);
            }
        }
        const V Base=Floor(Center);
        if(R.Destination()==4)
        {
            const V Head=Base+Z(20+(1.-T)*1100);
            Art.Oval(Head,V(25+45*Burst),Light);
            Art.Tube(Head,Head+Z(170),20,1,Hot);
        }
        if(R.Destination()==6)
        {
            if(!Inner)
            {
                const V Core=Base+Z(128);
                Art.Oval(Core,V(42+32*T),0xFF29113C);
                for(int I=0;I<24;++I)
                {
                    const double A=UE_DOUBLE_PI*I/12.;
                    const double Radius=100+72*(1-T);
                    Art.Tube(Core+Ray(A)*Radius+Z(55*FMath::Sin(A)),
                        Core+Ray(A+.24)*Radius+Z(55*FMath::Sin(A+.24)),5,4,Light,5);
                }
            }
        }
        else if(R.Destination()==7)
        {
            Art.Tube(Base,Base+Z(Fired?H*4:18+54*T),44,12,Hot,8);
            for(int I=0;I<6;++I)
            {
                const V Flare=Ray(I*UE_DOUBLE_PI/3.);
                Art.Tube(Base+Flare*27,Base+Flare*(50+45*Burst)+Z(25+35*T+Burst*220),14,2,Light,5);
            }
        }
        else if(R.Destination()==8)
        {
            // Floating spores hover above crouch height. The hollow tide
            // instead has a serrated crest at floor height.
            for(int I=0;I<8;++I)
            {
                const V D=Ray(I*UE_DOUBLE_PI/4.+T*.74);
                const V Root=Floor(Center+D*Outer*.72);
                if(Inner) Art.Tube(Root,Root+D*40+Z(35+Burst*95),9,2,Light,5);
                else Art.Oval(Root+Z(146+24*FMath::Sin(5*T+I)),V(9+14*Burst),Light,FRotator::ZeroRotator,6,3);
            }
        }
        else if(R.Destination()==9)
        {
            const double Height=Fired?850:85+145*T;
            V Last=Base;
            for(int I=1;I<=6;++I)
            {
                const V To=Base+Z(Height*I/6.)+Shape.W*(I%2?32:-32);
                Art.Tube(Last,To,Fired?12:5,Fired?8:4,Light,5);
                Last=To;
            }
        }
        if(!Inner && Fired)
            for(int I=0;I<12;++I)
            {
                V A=Ray(I*UE_DOUBLE_PI/6);
                V Root=Floor(Center+A*Outer*.5);
                Art.Tube(Root,Root+A*45+Z(H),12,1,Light,5);
            }
    }
    // GameState is hidden in game. Own the warning on the visible room layer.
    if(View.Mesh.IsValid()) Art.Apply(View.Mesh.Get());
    else View.Mesh=Art.Attach(S->Arena->GetRootComponent(),false);
}

#if !UE_BUILD_SHIPPING
// Disposable solo verification. Exercise the same server transition as a
// live cast, including the cancellation path and the real pilot damage gate.
bool Test(AVMState* S,AVMPilot* P)
{
    if(!S || !P || !S->HasAuthority() || S->GetNetMode()!=NM_Standalone ||
        P->State!=S || S->Team().Num()!=1 || P->bIsCrouched) return false;
    TGuardValue<FVMRun> RestoreRun(S->Run,FVMRun{});
    TGuardValue<FVMLevel> RestoreLevel(S->Level,FVMLevel{});
    TGuardValue<TArray<FVMFoe>> RestoreFoes(S->Foes,TArray<FVMFoe>{});
    TGuardValue<FVMKit> RestoreKit(P->Kit,FVMKit{});
    TGuardValue<float> RestoreGuard(P->Guard,0.f),RestoreHarm(P->Harm,0.f),RestoreVolume(P->Volume,0.f);
    const V Origin=P->GetActorLocation(),Standing=Z(P->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    auto Place=[&](V At){ P->SetActorLocation(At,false,nullptr,ETeleportType::TeleportPhysics); };
    FVMRun& R=S->Run;
    R.Stage=VM::Fight;
    FVMFoe& Boss=S->Foes.AddDefaulted_GetRef();
    Boss.Boss=true;
    Boss.Pos=V(600,0,85);
    Boss.MaxHP=100;
    Boss.Arrival=1;
    int32 Cases=0;
    auto Check=[&]()
    {
        // Legacy checkpoints and both seeded patterns use the live cast path.
        for(int32 Mode=0;Mode<5;++Mode)
        for(int32 Planet=0;Planet<(Mode<3?6:VMTravel::Count);++Planet)
        for(int32 Leg:{3,6,7,11})
        for(int32 Phase=0;Phase<3;++Phase)
        {
            const bool Branched=Mode>=3;
            if(Branched?Leg>6:Leg==6) continue;
            const bool Alternate=Mode==2 || Mode==4;
            Place(Standing);
            P->Kit.HP=100;
            P->Guard=0;
            Boss.HP=Phase==0?100:Phase==1?55:20;
            R.Leg=Leg;
            R.World=Planet;
            R.VisitVersion=Branched?FVMRun::CurrentVisit:Mode>0?1:0;
            for(R.Seed=1;R.Seed<=256;++R.Seed)
            {
                if(Branched)
                {
                    R.Itinerary=VMTravel::Roll(R.Seed);
                    for(R.World=0;R.World<VMTravel::Stops && R.Destination()!=Planet;++R.World) {}
                    if(R.World==VMTravel::Stops) continue;
                }
                if(VMVisit::AlternateBoss(R)==Alternate) break;
            }
            if(R.Seed>256 || (FCString::Strcmp(AttackTitle(R),AttackTitle(Planet))!=0)!=Alternate) return false;
            const auto Threat=FVMThreat::Arena(R);
            if(Threat.Advice.IsEmpty() || Threat.Move!=AttackTitle(R) || !Threat.Source.StartsWith(R.PlaceName())) return false;
            R.ArenaCycle=0;
            R.ArenaTime=0;
            Step(S,.05f);
            if(R.ArenaCycle!=1 || R.ArenaTime<2 || R.ArenaPhase!=Phase ||
                Hint(S,P)!=FString::Printf(TEXT("%.1f s"),UntilHit(R))) return false;
            const FPattern Shape(R);
            if(Shape.Alternate!=Alternate || !Shape.Exposed(S,V::ZeroVector,false)) return false;
            V Refuge(0,940,0);
            if(Planet==0)
            {
                Refuge=Alternate?Shape.W*370:(Shape.U+Shape.W)*230;
                if(Alternate && !Shape.Exposed(S,Shape.U*650,false)) return false;
            }
            if(Planet==1)
            {
                Refuge=Z(65);
                if(Alternate && (!Shape.Exposed(S,Shape.U*1230,false) || Shape.Exposed(S,Shape.W*535,false))) return false;
            }
            if(Planet==2)
            {
                if(!Shape.Exposed(S,Refuge,false) || Shape.Exposed(S,Refuge,true)!=Alternate ||
                    Shape.Exposed(S,Refuge+Z(65),false)==Alternate) return false;
                S->Level.Solids.Add(FBox(V(240,-1250,0),V(360,1250,400)));
            }
            if(Planet==3)
            {
                Refuge=Shape.Centers[0];
                if(Alternate && (Shape.Exposed(S,-Refuge,false) || !Shape.Exposed(S,Refuge*(-2),false))) return false;
            }
            if(Planet==4)
            {
                Refuge=Alternate?(Shape.U+Shape.W)*340:Shape.U*850;
                if(Alternate && !Shape.Exposed(S,Shape.U*650,false)) return false;
            }
            if(Planet==5)
            {
                Refuge=Alternate?Shape.W*285:(Shape.U+Shape.W)*190;
                if(Alternate && !Shape.Exposed(S,Shape.W*575+Shape.U*1175,false)) return false;
            }
            if(Planet==6) Refuge=Alternate?(Shape.U+Shape.W)*450:Shape.U*600;
            if(Planet==7)
            {
                Refuge=Alternate?Z(65):Shape.U*325;
                if(Alternate && !Shape.Exposed(S,V::ZeroVector,true)) return false;
            }
            if(Planet==8)
            {
                Refuge=Alternate?Shape.Centers[0]:Shape.U*(-640.);
                if(Shape.Exposed(S,V::ZeroVector,true)!=Alternate) return false;
            }
            if(Planet==9) Refuge=Shape.W*410;
            if(Shape.Exposed(S,Refuge,false)) return false;
            Place(Standing+Refuge);
            if(Planet==4)
            {
                R.ArenaTime=Scatter+.01f;
                Step(S,.02f);
                if(P->Kit.HP!=100 || !Shards(R) || !Safe(S,P)) return false;
                if(Alternate && (!FPattern(R).Exposed(S,Shape.W*460,false) || FPattern(R).Exposed(S,Shape.U*650,false))) return false;
                Place(Standing);
                if(!Safe(S,P)) return false;
            }
            else if(DoubleStrike(R))
            {
                R.ArenaTime=Scatter+.01f;
                Step(S,.02f);
                if(P->Kit.HP!=100 || !Shards(R)) return false;
                // A turned rift and a turned fork occupy old safe ground.
                if(Alternate && Safe(S,P)) return false;
                if(Planet==6) Place(Standing+(Alternate?Shape.U*630:V::ZeroVector));
                else Place(Standing+(Alternate?Shape.U*645:V::ZeroVector));
                if(!Safe(S,P)) return false;
            }
            R.ArenaTime=.01f;
            Step(S,.02f);
            if(P->Kit.HP!=100 || !Hint(S,P).IsEmpty()) return false;
            S->Level.Solids.Reset();
            Place(Standing);
            R.ArenaTime=-6;
            Step(S,.05f);
            if(R.ArenaCycle!=2 || R.ArenaTime<2) return false;
            Boss.HP=20; // Crossing a threshold must not retarget or enlarge the active cast.
            while(UntilHit(R)>.11f) Step(S,.1f);
            if(P->Kit.HP!=100 || R.ArenaPhase!=Phase) return false;
            R.ArenaTime=(DoubleStrike(R)?Scatter:0.f)+.01f;
            Step(S,.02f);
            const float Left=P->Kit.HP;
            if(Left>=100 || Left<=0) return false;
            P->Guard=0;
            Step(S,.05f);
            if(P->Kit.HP!=Left) return false;
            if(DoubleStrike(R))
            {
                const FPattern After(R);
                const V Hit=!After.Bands.IsEmpty()?After.Bands[0].Center:
                    After.Centers[0]+After.U*After.Inner*1.4;
                Place(Standing+Hit);
                R.ArenaTime=.01f;
                if(Safe(S,P)) return false;
                Step(S,.02f);
                if(P->Kit.HP>=Left) return false;
                Place(Standing);
                P->Kit.HP=Left;
            }
            R.ArenaTime=-6;
            Step(S,.05f);
            Boss.HP=0;
            R.ArenaTime=.01f;
            Step(S,.02f);
            if(P->Kit.HP!=Left || R.ArenaCycle || R.ArenaTime>0) return false;
            ++Cases;
        }
        return true;
    };
    const bool Pass=Check();
    Place(Origin);
    UE_LOG(LogTemp,Display,TEXT("VM ARENA verified %d/282 world=%d leg=%d phase=%d"),Cases,R.Destination(),R.Leg,R.ArenaPhase);
    return Pass;
}
#endif
}
