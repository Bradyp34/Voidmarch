#include "VMAbilityPose.h"
#include "VMAbility.h"
#include "VMData.h"
#include "VMGun.h"
#include "VMesh.h"

namespace VMArmory
{
namespace
{
    enum class ERune
    {
        Breach, Restore, Surge, Ember, Gravity, Guard, Arc, Frost, Venom, Rift,
        Pull, Sickle, Graft, Focus, Nova, Rampart
    };
    ERune Rune(int32 Index,bool Tactical)
    {
        using E=ERune;
        constexpr E Kit[]={E::Breach,E::Restore,E::Surge,E::Ember,E::Gravity,E::Guard,E::Arc,
            E::Frost,E::Pull,E::Sickle,E::Graft,E::Focus,E::Nova,E::Rampart};
        constexpr E Powers[]={E::Breach,E::Arc,E::Ember,E::Frost,E::Venom,E::Gravity,E::Rift,E::Restore,
            E::Frost,E::Gravity,E::Arc,E::Ember};
        static_assert(UE_ARRAY_COUNT(Powers)==UE_ARRAY_COUNT(VM::Powers));
        return Tactical?Kit[Index]:Powers[Index];
    }
}

void AbilityModel(FVMesh& Mesh,int32 Index,bool Tactical)
{
    using E=ERune;
    const E Role=Rune(Index,Tactical);
    if(!Tactical)
    {
        PowerModel(Mesh,Index);
        if(VM::IsGrenade(Index)) return;
    }
    // Split arcs on spell foci, a framed insignia on the operator's bracer.
    // Strokes are solid meshes so teammates can read them from either side.
    const uint32 Glow=VMAbility::Color(Tactical?VMAbility::TacticalBase+Index:VMAbility::PowerId(Index))|0xff000000u;
    const uint32 Rim=(Glow&0xFFFFFFu)|0x47000000u;
    auto Line=[&](FVector A,FVector B,float Width,uint32 Ink)
    {
        Mesh.Tube(A,B,Width,Width,Ink,6);
    };
    auto Radial=[](double Angle,double Radius)
    {
        return FRotator(0,0,Angle).RotateVector(FVector(0,0,Radius));
    };
    const int32 Sections=Role==E::Frost || Role==E::Guard?6:
        Role==E::Gravity || Role==E::Graft?3:Role==E::Sickle || Role==E::Pull?2:4;
    const double Radius=Tactical?7.3:9.4;
    for(int32 I=0;I<Sections;++I)
    {
        const double Angle=I*360./Sections;
        for(int32 J=0;J<6;++J)
        {
            const double Step=45./Sections;
            Line(Radial(Angle+(J-3)*Step,Radius),Radial(Angle+(J-2)*Step,Radius),.19f,Rim);
        }
        Mesh.Tube(Radial(Angle,Radius+.9),Radial(Angle,Radius-.77),.48,0,Glow,4);
    }
    if(!Tactical) return;
    auto Stroke=[&](double Y0,double Z0,double Y1,double Z1,float Width=.52f)
    {
        Line({0,Y0,Z0},{0,Y1,Z1},Width,Glow);
    };
    switch(Role)
    {
    case E::Breach: // Paired tusks flanking the impact point
        for(int S:{-1,1})
        {
            Stroke(4.34*S,3.8,4.1*S,-1.7,.71f);
            Stroke(4.1*S,-1.7,0,-5.22,.71f);
            Stroke(2.23*S,2.95,0,5.22,.48f);
            Stroke(2.23*S,2.95,0,-1.78,.48f);
        }
        Mesh.Tube({0,0,-2.3},{0,0,5.9},1.46,0,Rim,5);
        break;
    case E::Restore: // Hollow cross with four bright terminals
        for(int I=0;I<4;++I)
        {
            const FRotator Spin(0,0,I*90.);
            for(int S:{-1,1})
                Line(Spin.RotateVector({0,1.38*S,1.38}),Spin.RotateVector({0,1.38*S,5}),.43f,Glow);
            Line(Spin.RotateVector({0,-1.38,5}),Spin.RotateVector({0,1.38,5}),.67f,Glow);
        }
        break;
    case E::Guard:
        for(int S:{-1,1})
        {
            Stroke(0,5,4.46*S,3.38);
            Stroke(4.46*S,3.38,3.53*S,-1.88);
            Stroke(3.53*S,-1.88,0,-5);
            Stroke(2.24*S,1.43,0,.15,.38f);
        }
        break;
    case E::Surge:
        for(double Z:{-3.8,-.46,2.88}) for(int S:{-1,1}) Stroke(3.42*S,Z,0,Z+2.11,.65f);
        break;
    case E::Ember:
        Stroke(-3.93,-.8,-2.3,2.9); Stroke(-2.3,2.9,-.69,1.32);
        Stroke(-.69,1.32,.58,5.54); Stroke(.58,5.54,3.9,-.8);
        for(int S:{-1,1}) Stroke(3.9*S,-.8,2.4*S,-3.88);
        Mesh.Tube({0,0,-4.05},{0,0,.61},1.85,0,Glow,5);
        break;
    case E::Arc:
        Stroke(.46,5.23,-2.93,0,.76f); Stroke(-2.93,0,2.93,0,.76f); Stroke(2.93,0,-.46,-5.23,.76f);
        break;
    case E::Frost:
        for(int I=0;I<6;++I)
        {
            Line(FVector::ZeroVector,Radial(I*60.,5.88),.32f,Glow);
            for(int S:{-1,1}) Line(Radial(I*60.,2.75),Radial(I*60.+18*S,4.3),.29f,Glow);
        }
        break;
    case E::Gravity:
        for(int I=0;I<3;++I) for(int J=0;J<7;++J)
            Line(Radial(I*120.+J*15,5.5-.5*J),Radial(I*120.+(J+1)*15,5.-.5*J),.43f,Glow);
        Mesh.Oval(FVector::ZeroVector,FVector(1.58),0x241737);
        break;
    case E::Pull: // Inward talons
        for(int S:{-1,1})
        {
            Stroke(1.7*S,-3.75,5.1*S,2.4);
            Stroke(5.1*S,2.4,4.5*S,4.25);
            Stroke(5.1*S,2.4,2.3*S,1.6);
            Stroke(1.7*S,-3.75,0,-5);
        }
        Mesh.Oval({0,0,1.8},{1.45,1.45,2.8},Glow,FRotator::ZeroRotator,6,4);
        break;
    case E::Sickle:
        for(int S:{-1,1})
        {
            Mesh.Tube({0,4.8*S,-2.54},{0,-2.67*S,4.8},1.25,0,Glow,5);
            Stroke(4.8*S,-2.54,2.*S,-4.45);
            Stroke(2.65*S,-1.72,4.83*S,1.9);
        }
        break;
    case E::Graft:
        Stroke(0,-5.4,0,3.7);
        for(int S:{-1,1})
        {
            Stroke(0,-2.8,4.8*S,-.2);
            Mesh.Tube({0,2.*S,1.32},{0,4.35*S,4.55},1.82,0,Glow,5);
            Stroke(0,.26,2.*S,1.32);
        }
        Mesh.Tube({0,0,3.07},{0,0,5.9},1.2,0,Glow,5);
        break;
    case E::Focus:
        for(int I=0;I<4;++I)
        {
            Line(Radial(I*90.,2.15),Radial(I*90.,6.3),.42f,Glow);
            Line(Radial(I*90.,4.2),Radial(I*90.+90,4.2),.27f,Rim);
        }
        Mesh.Oval(FVector::ZeroVector,FVector(1.09),Glow,FRotator::ZeroRotator,6,4);
        break;
    case E::Nova:
        for(int S:{-1,1})
        {
            Stroke(1.25*S,.15,2.7*S,5.6,.75f);
            Stroke(1.25*S,.15,4.95*S,-.12);
            Stroke(4.95*S,-.12,0,-5.4);
            Stroke(0,-2.83,2.2*S,-1.41,.32f);
        }
        break;
    case E::Rampart:
        for(int S:{-1,1})
        {
            Stroke(0,-5,4.65*S,-3.3,.68f);
            Stroke(4.65*S,-3.3,4.65*S,2.5,.68f);
            Stroke(4.65*S,2.5,2.2*S,2.5,.68f);
            Stroke(2.2*S,2.5,2.2*S,-.83);
        }
        Stroke(0,-2.8,0,5.02,1.f);
        break;
    default:
        for(int I=0;I<8;++I) Line(Radial(I*45,2.11),Radial(I*45,I%2?4.12:5.85),.44f,Glow);
        Mesh.Oval(FVector::ZeroVector,FVector(1.19),Glow);
        break;
    }
}

FAbilityPose SampleAbility(int32 Index,bool Tactical,float Phase,float Motion)
{
    FAbilityPose Pose;
    if(Phase<=0 || Phase>=1) return Pose;
    auto Step=[Phase](float A,float B){return FMath::SmoothStep(A,B,Phase);};
    Pose.Reach=Step(0,.205f)*(1-Step(.711f,1));
    if(!Tactical && VM::IsGrenade(Index))
    {
        // The live grenade appears 265 ms after input. End the held prop at
        // that instant and follow through without rendering a second grenade.
        constexpr float Release=.265f/.55f;
        const float Throw=Step(.23f,Release), Follow=Step(Release,.65f);
        // Every path meets Toss's camera-space hand offset at Release.
        struct FThrowPath {FVector Draw,Arc,Follow; FRotator Grip,Snap; double Roll;};
        static const FThrowPath Throws[]={
            {{-12,-5,3},{-4,-1,7},{10,0,-6},{34,2,-29},{-41,0,14},-35}, // Shatter overhand
            {{-9,-8,-4},{1,-6,2},{9,6,1},{-14,-21,-58},{-5,43,32},67}, // Arc sidearm
            {{-10,2,-6},{-2,4,-1},{9,-3,6},{-24,5,16},{42,-8,-12},21}, // Glacier underhand
            {{-4,-7,5},{-7,3,2},{6,8,-4},{22,-10,-61},{-13,29,61},114} // Singularity twist
        };
        const auto& Path=Throws[Index<2?Index:Index-6];
        const float Cock=Motion*(1-Throw);
        const float Whip=Motion*FMath::Sin(UE_PI*Throw);
        Pose.Palm=FVector(42,-15,-12)+Path.Draw*Cock+Path.Arc*Whip+Path.Follow*(Follow*Motion);
        Pose.Wrist=FRotator(5,12,0)+Path.Grip*Cock+Path.Snap*(Follow*Motion);
        Pose.Face=FRotator(0,0,Path.Roll*Cock);
        Pose.Scale=Phase<Release?Step(.12f,.2f):0;
        return Pose;
    }

    // Wrist paths in eye space. The off-hand first draws back, accents
    // the release, then settles along the same path on the external rig.
    struct FGesture
    {
        FVector Draw,Strike,Bend;
        FRotator Grip;
        double Roll;
    };
    static const FGesture Actions[]={
        {{-9,-4,-4},{ 8, 2, 3},{-1,-2, 4},{ 29,13,-21}, 28}, // Ember
        {{-2, 1, 5},{ 7,-4,-7},{ 4,-4, 1},{-19, 8,-36},-48}, // Prism
        {{-4, 4,-5},{ 2,-5, 4},{ 4, 0, 1},{ 35,21,-33}, 32}, // Bloom
        {{ 5,-5, 4},{-8, 3,-3},{ 0,-5,-4},{-13,24, 41},168}, // Well
        {{-5,-4, 1},{ 8, 2,-4},{-1, 1, 5},{  7,17, 34},-84}, // Anchor
        {{-6, 1,-6},{ 5, 0, 4},{-1,-5, 2},{ 24, 8,-42},  8}, // Glyph
        {{-9,-1,-1},{11, 1,-3},{ 0,-1, 3},{  8, 3, 15},  3}, // Vanguard
        {{-5, 3,-5},{ 4,-4, 5},{ 3, 2, 0},{ 31,13,-49},-14}, // Mender
        {{ 3,-5,-4},{-8, 5, 1},{ 1, 0, 4},{ 13,45,-55},-39}, // Strider
        {{-4,-6,-3},{ 8, 5, 2},{ 2,-2, 6},{ 36,11,-17}, 45}, // Pyre
        {{-8, 2, 2},{ 7,-2,-1},{ 2,-7,-4},{  2,12, 36},124}, // Catalyst
        {{-4,-2,-6},{ 9,-1, 2},{ 0, 1, 4},{ 59, 8, 10}, -4}, // Aegis
        {{-6, 1, 4},{ 8,-4,-5},{ 5, 0, 4},{-23,16, 18}, 19}, // Sentinel
        {{-6,-5,-1},{ 5, 3, 5},{ 0, 1,-5},{ 32,12, 28}, 72}, // Rime
        {{ 8,-3,-2},{-9, 2,-3},{ 0,-2, 5},{ 16,30,-41},-30}, // Vesper
        {{ 0,-8, 4},{ 7, 8,-6},{ 4, 0, 2},{-12,35,-34}, 65}, // Vector
        {{-4, 4,-7},{ 1,-6, 6},{ 1,-5, 0},{ 43,22,-54},-24}, // Warden
        {{-4,-2,-3},{ 6, 3, 1},{ 2, 0, 1},{ 25, 2,-12},  2}, // Harrier
        {{ 0,-6, 2},{ 2, 4,-4},{-6,-1, 3},{ -6,14,-43},-33}, // Relay
        {{-8, 2, 6},{ 3,-3,-8},{ 1,-4, 2},{-36,15, 11},  9}, // Bastion
        {{-7, 3, 6},{11,-3,-5},{ 7, 0, 2},{ 14, 2,-22},-24}, // Thunder lance
        {{-6,-6,-6},{ 3, 7, 7},{ 2,-6, 0},{ 39,28,-63}, 96}  // Solar eruption
    };
    static_assert(UE_ARRAY_COUNT(Actions)==VMAbility::Count-4);
    // The two grenade pairs use Throws instead of spell gestures.
    const int32 Id=Tactical?VMAbility::TacticalBase+Index:VMAbility::PowerId(Index);
    const auto& Action=Actions[Id-(Id>=VMAbility::AddedPowers?4:2)];
    const float Push=Step(.23f,Tactical?.53f:.235f/.55f);
    const float Wave=FMath::Sin(UE_PI*Push)*Motion;
    const float Return=Step(.55f,.78f);
    const FVector Path=FMath::Lerp(Action.Draw,Action.Strike,double(Push));
    Pose.Palm=FVector(46,-17,-13)+Path*(Motion*(1-.53f*Return))+Action.Bend*Wave;
    Pose.Wrist=Action.Grip+FRotator(-Action.Strike.Z*2,Action.Strike.Y*2,Action.Roll*.32)*((Push-.5f)*Motion)
        +FRotator(11,-3,-13)*Wave;
    Pose.Lift=FVector(0,0,9.4+Wave);
    Pose.Face=FRotator(-4,15,Action.Roll*(Push-.79)*Motion);
    Pose.Scale=(Tactical?.92f:.69f)*Step(.13f,.27f)*(1-Step(.61f,.78f))*(1+.18f*Wave);
    return Pose;
}

FTransform FAbilityPose::Apply(FTransform& Grip,const FTransform& Eye) const
{
    const FVector Approach(0,-3,-8);
    FTransform Goal(Wrist,Palm+Approach*(4.*(1.-Reach)));
    Grip.BlendWith(Goal*Eye,Reach);
    return FTransform(Eye.GetRotation()*Face.Quaternion(),Grip.GetLocation()+Eye.TransformVector(Lift),FVector(Scale));
}
}
