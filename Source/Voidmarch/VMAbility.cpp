#include "VMAbility.h"
#include "VMImpact.h"
#include "VMAbilityAudio.h"
#include "VMTactics.h"
#include "VMGame.h"
#include "VMesh.h"
#include "Kismet/GameplayStatics.h"

namespace VMAbility
{
namespace
{
using V=FVector;
enum EShape { Fragments, Arc, Flame, Frost, Spores, Spiral, Anchor, Mend, Pulse, Guard, Haste };
struct FStyle { uint32 Tint; EShape Shape; };
constexpr FStyle Styles[]={
    {0xFFBC60,Fragments},{0x70DCFF,Arc},{0xFF8846,Flame},{0x72EFFF,Frost},
    {0xBBF34E,Spores},{0xB79BFF,Spiral},{0xFF93E8,Anchor},{0x62FFBF,Mend},
    {0xFFDA82,Pulse},{0x62FFBF,Mend},{0xFFBE48,Haste},{0xFF894B,Flame},
    {0xCA90FF,Spiral},{0x75DFFF,Guard},{0x80C6FF,Arc},{0xA1F3FF,Frost},
    {0xB284FF,Spiral},{0xFFD05B,Haste},{0xA4FF97,Mend},{0xFFE698,Haste},
    {0x65EFFF,Frost},{0x86AAFF,Guard},
    {0x51BDFF,Frost},{0xEC67D6,Spiral},{0xFFDD4E,Arc},{0xFF5B29,Flame}
};
static_assert(UE_ARRAY_COUNT(Styles)==Count && UE_ARRAY_COUNT(VM::Ops)+TacticalBase==AddedPowers);
static_assert(UE_ARRAY_COUNT(VM::Ops)+UE_ARRAY_COUNT(VM::Powers)==Count && Count<=31);
AVMPilot* Viewer(AVMState* S)
{
    return Cast<AVMPilot>(UGameplayStatics::GetPlayerPawn(S,0));
}

// Keep the perimeter independent of the moving effects. The pilot can
// read blast coverage through the entire cast, even with motion off.
void Field(AVMState* S,AVMPilot* Owner,int32 Id,V At,float Radius,bool Glint=false,V Aim=V::ZeroVector)
{
    auto* Eye=Viewer(S);
    if(!Eye || V::DistSquared(Eye->Origin(),At)>FMath::Square(3300.)) return;
    const bool Local=Owner==Eye;
    const auto& Style=Styles[Id];
    const bool Quiet=!Local || Eye->Shake<.5f;
    const uint32 Glow=Style.Tint|(Local?0xB0000000u:0x56000000u);
    const uint32 Light=Local?0xAFE6FFFFu:Glow;
    const V Up=V::UpVector;
    const float R=Glint?13.f:Radius>0?Radius:65.f;
    const float W=Glint?1.35f:Radius<=0?1.55f:Local?3.5f:2.1f;
    const double Threshold=IsValid(Owner) && Owner->Kit.Alt && !IsPower(Id) && Radius>0?
        VMTactics::ConeDot(Owner->Kit.Op):-1.;
    const bool Sweep=Threshold>0;
    const V Facing=IsValid(Owner)?Owner->GetActorForwardVector().GetSafeNormal2D():V::ForwardVector;
    const V Forward=Sweep && Aim.SizeSquared2D()>UE_SMALL_NUMBER?Aim.GetSafeNormal2D():Facing;
    const double SweepDegrees=Sweep?2.*FMath::RadiansToDegrees(FMath::Acos(Threshold)):360.;
    const int32 Sectors=Glint?6:Radius<=0?18:Sweep?16:48;
    FVMesh Mesh;
    auto Ray=[](double Degrees){return FRotator(0,Degrees,0).Vector();};
    auto Beam=[&](V A,V B,double Width,uint32 Tint)
    {
        if(!A.Equals(B,.01)) Mesh.Tube(A,B,Width,Width*.82,Tint,5);
    };
    // A dashed projected perimeter follows the actual blast footprint at
    // ground height. A direct air impact keeps its contact spark in the air.
    const V Origin=At;
    if(!Glint)
    {
        const float Down=S->Trace(At,-Up,2400);
        if(Down<2400) At-=Up*(Down-5);
    }
    const double Fall=Origin.Z-At.Z;
    const double Span=Radius>0?FMath::Sqrt(FMath::Max(0.,double(R)*R-Fall*Fall)):R;
    const double Ring=Span>18?Span:R;
    if(Radius>0 && Span<=18) At=Origin;
    const V Peak=Glint?V::ZeroVector:Origin-At;
    bool Sloped=false;
    // Intersect each spoke of the damage sphere with the walk surface.
    // Keep airbursts and impacts on top of cover at their original height.
    const bool Project=!Glint && FMath::Abs(S->Level.Floor(At)+5-At.Z)<2.;
    auto Edge=[&](V Axis)
    {
        V End=Axis*Ring;
        if(!Project) return End;
        End.Z=S->Level.Floor(At+End)+5-At.Z;
        if(FMath::Abs(End.Z)<.5) return End;
        Sloped=true;
        if(Radius>0 && Span>18)
        {
            double Lo=0,Hi=Radius;
            for(int I=0;I<9;++I)
            {
                const double Mid=(Lo+Hi)*.5;
                End=Axis*Mid;
                End.Z=S->Level.Floor(At+End)+5-At.Z;
                if((End-Peak).SizeSquared()>Radius*Radius) Hi=Mid;
                else Lo=Mid;
            }
        }
        return End;
    };
    const double Tilt=Sweep?Forward.Rotation().Yaw-SweepDegrees*.5:Id*17;
    if(Sweep)
    {
        // Trace dashed radial edges over the same floor profile as the rim.
        for(double Angle:{Tilt,Tilt+SweepDegrees})
            for(int32 J=1;J<12;J+=2)
                Beam(Edge(Ray(Angle)*(J/12.)),Edge(Ray(Angle)*((J+1)/12.)),W,Glow);
    }
    const bool Team=Style.Shape==Guard || Style.Shape==Mend;
    for(int32 N=0;N<Sectors;++N)
    {
        const double Angle=SweepDegrees*N/Sectors+Tilt;
        const V D=Ray(Angle),Side=Up^D;
        if(Glint)
        {
            Beam(D*4,D*13+Up*(N%2?7.:0.),W,Glow);
            continue;
        }
        const V Rim=Edge(D);
        if(N%(Quiet?2:3)!=0)
            Beam(Rim,Edge(Ray(Angle+SweepDegrees*(29./30.)/Sectors)),W,Glow);
        if(N%(Radius>0?(Quiet?8:4):3)) continue;
        const V A=Rim;
        const double Height=Radius>0?(Quiet?28.:53.):42.;
        const V B=A+Up*Height;
        const double L=Radius>0?24.:12.;
        switch(Style.Shape)
        {
        case Flame:
            Mesh.Tube(A-D*L,A+Up*(Height*1.65)+Side*11,2.5*W,0,Glow,4);
            Mesh.Tube(A-D*(L*1.8),B-D*L,1.35*W,0,Light,5);
            break;
        case Frost:
            Mesh.Tube(A,B+D*L,2.5*W,.1,Glow,4);
            Beam(B+D*L,A-D*L,W*.52,Light);
            break;
        case Arc:
            Beam(A,B*.97+Side*10,W,Glow);
            Beam(B*.97+Side*10,A-D*L+Up*10,W,Light);
            Beam(A-D*L+Up*10,A-D*(L*1.6)+Up*Height,W,Glow);
            break;
        case Mend:
            Beam(B-Side*10,B+Side*10,2.7,Glow);
            Beam(B-Up*10,B+Up*10,2.7,Glow);
            break;
        case Guard:
            Beam(A,B,W,Glow);
            Beam(B,B+Side*13-Up*6,W,Light);
            Beam(B+Side*13-Up*6,A+Side*11,W,Glow);
            break;
        case Spiral:
            for(int J=0;J<4;++J)
                Beam(Edge(Ray(Angle+J*5.))*(1.-J*.075)+Up*(J*6.),Edge(Ray(Angle+(J+1)*5.))*(.925-J*.075)+Up*((J+1)*6.),W,Glow);
            break;
        case Spores:
            Mesh.Oval(B-D*L,V(6,6,9),Glow,FRotator::ZeroRotator,6,4);
            Mesh.Oval(A+Up*9,V(4),Light,FRotator::ZeroRotator,6,4);
            break;
        case Anchor:
            for(double Sign:{-1.,1.})
            {
                Beam(A,B*.99+Side*(Sign*13)-Up*16,W,Glow);
                Beam(B*.99+Side*(Sign*13)-Up*16,B+Up*8,W,Light);
            }
            break;
        default:
            for(double Sign:{-1.,1.})
                Beam(A+Side*(Sign*L),A+D*(Style.Shape==Haste?1.1*L:-L)+Up*(Height*.42),W,Glow);
            break;
        }
    }
    if(!Glint && Radius>0 && V::DistSquared(Origin,Eye->Origin())>FMath::Square(120.))
    {
        for(int32 I=0;I<(Quiet?4:8);I++)
        {
            const V D=Ray(I*137.+Tilt);
            const V Tip=D*(Quiet?42.:78.)+Up*(24.+(I%4)*14);
            Mesh.Tube(Peak+D*13,Peak+Tip,W*1.4,.3,I%2?Light:Glow,5);
        }
    }
    // Reserve room for the newest local feedback when several squad abilities
    // overlap. Actors are also torn down on a room change.
    if(S->Markers.Num()>=12)
    {
        const int32 Other=S->Markers.IndexOfByPredicate([](const FMarker& M){return !M.Local;});
        const int32 Old=Other==INDEX_NONE?0:Other;
        if(auto* Actor=S->Markers[Old].Actor.Get()) Actor->Destroy();
        S->Markers.RemoveAt(Old);
    }
    auto* Actor=S->GetWorld()->SpawnActor<AActor>();
    auto* Root=NewObject<USceneComponent>(Actor);
    Actor->SetRootComponent(Root);
    Root->RegisterComponent();
    Actor->SetActorLocation(At);
    Mesh.Attach(Root,false);
    const float Life=Glint?.15f:Team?.95f:Local?.83f:.61f;
    const float Spin=Sweep?0.f:Style.Shape==Spiral?-48.f:Team?18.f:0;
    auto& Marker=S->Markers.Add_GetRef(FMarker{Actor,At,0,Life,Spin,Id,Local,Sloped,{}});
    if(!Glint) StartAccent(Marker,Forward,Peak,Radius>0?float(Ring):0,Eye->Shake,SweepDegrees);
}
}

const TCHAR* Name(int32 Id)
{
    return IsPower(Id)?VM::Powers[PowerIndex(Id)]:VM::Ops[Id-TacticalBase].Skill;
}
uint32 Color(int32 Id) {return Styles[Id].Tint;}

void Advance(AVMState* S,float Dt)
{
    if(S->Markers.IsEmpty()) return;
    const auto* Eye=Viewer(S);
    if(Eye && S->GetNetMode()==NM_Standalone && Eye->Screen!=VM::None) return;
    const float Motion=Eye?Eye->Shake:0;
    for(int32 I=S->Markers.Num()-1;I>=0;--I)
    {
        auto& M=S->Markers[I];
        AActor* Actor=M.Actor.Get();
        M.Age+=Dt;
        if(!Actor || M.Age>=M.Life)
        {
            if(Actor) Actor->Destroy();
            S->Markers.RemoveAtSwap(I);
            continue;
        }
        AdvanceAccent(M,Motion);
        // Scaling a fitted ring would push its uphill edge into the ground.
        if(M.Sloped) continue;
        const float T=M.Age/M.Life;
        const double Rise=FMath::SmoothStep(0.f,.23f,T);
        const double Height=1.-Motion*(.85*(1.-Rise)+.92*FMath::SmoothStep(.55f,1.f,T));
        // Preserve horizontal radius at every motion setting.
        Actor->SetActorScale3D(V(1,1,Height));
        if(Motion>0 && M.Spin) Actor->SetActorRotation(FRotator(0,M.Spin*T*Motion,0));
    }
}
void FlightCue(AVMState* S,const FVector& At,int32 Id,bool Bounce)
{
    if(S->GetNetMode()==NM_DedicatedServer) return;
#if !UE_BUILD_SHIPPING
    if(S->Test && FParse::Param(FCommandLine::Get(),TEXT("VMAbilityTest"))) return;
#endif
    Sound(S,At,Id,1,Bounce?.35f:.49f);
    if(Bounce) Field(S,nullptr,Id,At,0,true);
}
}

void AVMState::AbilityCast_Implementation(AVMPilot* Pilot,int32 Id,FVector_NetQuantize10 Target,int32 Room)
{
    if(!IsValid(Pilot) || Room!=Run.Serial || Id<0 || Id>=VMAbility::Count || GetNetMode()==NM_DedicatedServer) return;
    const bool Local=Pilot->IsLocallyControlled();
    VMAbility::Sound(this,Pilot->Origin(),Id,0,Local?.63f:.38f);
    if(Local)
    {
        Pilot->CueId=Id;
        Pilot->CuePoint=Target;
        Pilot->CueTime=.6f;
    }
}

void AVMState::AbilityImpact_Implementation(AVMPilot* Pilot,int32 Id,FVector_NetQuantize10 Point,float Radius,int32 Room,FVector_NetQuantizeNormal Normal)
{
    if(Room!=Run.Serial || Id<0 || Id>=VMAbility::Count) return;
#if !UE_BUILD_SHIPPING
    ++AbilityEvents;
    AbilityMask|=1<<Id;
#endif
    if(GetNetMode()==NM_DedicatedServer) return;
    const int32 Power=VMAbility::PowerIndex(Id);
    if(VM::IsGrenade(Power))
    {
#if !UE_BUILD_SHIPPING
        if(Test && FParse::Param(FCommandLine::Get(),TEXT("VMAbilityTest"))) return;
#endif
        if(!HasAuthority())
        {
            for(int32 I=0;I<Thrown.Num();++I)
            {
                const auto& Shot=Thrown[I];
                if(Shot.Room!=Room || Shot.Type!=Power || Shot.Pilot.Get()!=Pilot) continue;
                if(auto* Visual=Shot.Visual.Get()) Visual->Destroy();
                Thrown.RemoveAt(I);
                break;
            }
        }
    }
    constexpr int32 Elements[]={VM::Kinetic,VM::Shock,VM::Heat,VM::Cold,VM::Toxic,VM::Void,
        VM::Void,INDEX_NONE,VM::Cold,VM::Void,VM::Shock,VM::Heat};
    static_assert(UE_ARRAY_COUNT(Elements)==UE_ARRAY_COUNT(VM::Powers));
    if(Power!=INDEX_NONE && Elements[Power]!=INDEX_NONE && Radius>0)
        VMImpact::Spawn(this,Point,Normal,Elements[Power],Radius,Normal.IsNearlyZero());
    const bool Own=IsValid(Pilot) && Pilot->IsLocallyControlled();
    VMAbility::Sound(this,Point,Id,2,Own?.75f:.52f);
    if(Own)
    {
        Pilot->CuePoint=Point;
        Pilot->CueId=Id;
        Pilot->CueTime=.68f;
    }
    // Warden and Bastion also project a damaging wave at the cast point.
    // Teammates still see their individual support effect at their feet.
    if(Id==7 || Id==9 || Id==18 || Id==13 || Id==21)
    {
        for(auto* Member:Team())
            if(Member!=Pilot || Radius<=0)
                VMAbility::Field(this,Pilot,Id,Member->GetActorLocation(),0);
        if(Radius>0) VMAbility::Field(this,Pilot,Id,Point,Radius);
    }
    else VMAbility::Field(this,Pilot,Id,Point,Radius,false,Normal);
}

void AVMPilot::UpdateCues()
{
    if(!State) return;
    if(LastCueRoom!=State->Run.Serial)
    {
        CueTime=0;
        LastCueRoom=State->Run.Serial;
    }
    else if(State->Run.Stage==VM::Fight && Kit.HP>0)
    {
        if(LastCuePower==Kit.Power && PreviousCooldown>0 && Grenade<=0)
            VMAbility::Sound(State,Origin(),VMAbility::PowerId(Kit.Power),3,.43f);
        if(LastCueOp==Kit.Op && PreviousSkill>0 && Skill<=0)
            VMAbility::Sound(State,Origin(),VMAbility::TacticalBase+(Kit.Alt?VMTactics::Visual(Kit.Op):Kit.Op),3,.43f);
    }
    LastCuePower=Kit.Power;
    LastCueOp=Kit.Op;
    PreviousCooldown=Grenade;
    PreviousSkill=Skill;
}
