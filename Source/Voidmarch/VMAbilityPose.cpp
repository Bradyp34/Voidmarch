#include "VMAbilityPose.h"
#include "VMAbility.h"
#include "VMGun.h"
#include "VMesh.h"

namespace VMArmory
{
namespace
{
    enum class ERune { Breach, Restore, Surge, Ember, Gravity, Guard, Arc, Frost, Venom, Rift };
    ERune Rune(int32 Index,bool Tactical)
    {
        using E=ERune;
        constexpr E Kit[]={E::Breach,E::Restore,E::Surge,E::Ember,E::Gravity,E::Guard,E::Arc,
            E::Frost,E::Gravity,E::Surge,E::Restore,E::Surge,E::Frost,E::Guard};
        constexpr E Powers[]={E::Breach,E::Arc,E::Ember,E::Frost,E::Venom,E::Gravity,E::Rift,E::Restore};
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
        if(Index<2) return;
    }
    // Split arcs on spell foci, a framed insignia on the operator's bracer.
    // Strokes are solid meshes so teammates can read them from either side.
    const uint32 Glow=VMAbility::Color(Tactical?VMAbility::TacticalBase+Index:Index)|0xff000000u;
    const uint32 Rim=(Glow&0xFFFFFFu)|0x47000000u;
    auto Line=[&](FVector A,FVector B,float Width,uint32 Ink)
    {
        Mesh.Tube(A,B,Width,Width,Ink,6);
    };
    auto Radial=[](double Angle,double Radius)
    {
        return FRotator(0,0,Angle).RotateVector(FVector(0,0,Radius));
    };
    const int32 Sections=Role==E::Frost?6:Role==E::Gravity?3:4;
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
    default:
        for(int I=0;I<8;++I) Line(Radial(I*45,2.11),Radial(I*45,I%2?4.12:5.85),.44f,Glow);
        Mesh.Oval(FVector::ZeroVector,FVector(1.19),Glow);
        break;
    }
}

FAbilityPose SampleAbility(int32 Index,bool Tactical,float Phase,float Motion)
{
    using E=ERune;
    FAbilityPose Pose;
    if(Phase<=0 || Phase>=1) return Pose;
    auto Step=[Phase](float A,float B){return FMath::SmoothStep(A,B,Phase);};
    const float Push=Step(.24f,.57f), Wave=FMath::Sin(UE_PI*Push)*Motion;
    Pose.Reach=Step(0,.205f)*(1-Step(.711f,1));
    if(!Tactical && Index<2)
    {
        // The live grenade appears 265 ms after input. End the held prop at
        // that instant and follow through without rendering a second grenade.
        constexpr float Release=.265f/.55f;
        const float Throw=Step(.23f,Release), Follow=Step(Release,.65f);
        Pose.Palm=FMath::Lerp(FVector(31,-19,-10),FVector(42,-15,-12),double(Throw))
            +FVector(11,0,-1)*Follow+FVector(-3,-4,5)*(Motion*FMath::Sin(UE_PI*Throw));
        Pose.Wrist=FRotator(5-33*Follow,12,-22*(1-Throw));
        Pose.Scale=Phase<Release?Step(.12f,.2f):0;
        return Pose;
    }

    const E Role=Rune(Index,Tactical);
    // Distinct casting paths. Motion scales the flourish only. Hand transfer,
    // the readable symbol and its active interval remain at reduced motion.
    FVector Sweep;
    FRotator Turn;
    switch(Role)
    {
    case E::Restore: Sweep={2,3,6}; Turn={24,8,-42}; break;
    case E::Guard: Sweep={11,-1,3}; Turn={58,2,13}; break;
    case E::Surge: Sweep={-6,2,4}; Turn={23,36,-58}; break;
    case E::Gravity: Sweep={-9,-1,-2}; Turn={-13,24,41}; break;
    case E::Ember: Sweep={9,1,5}; Turn={26,13,-21}; break;
    case E::Frost: Sweep={5,-4,-4}; Turn={-19,8,-36}; break;
    case E::Arc: Sweep={8,3,-3}; Turn={-23,16,18}; break;
    case E::Venom: Sweep={6,-2,2}; Turn={35,21,-33}; break;
    case E::Rift: Sweep={10,-1,-3}; Turn={7,17,34}; break;
    default: Sweep={12,0,0}; Turn={3,4,10}; break;
    }
    Pose.Palm=FVector(47,-16,-13)+Sweep*((Push-.5)*Motion)+FVector(0,-2,2)*Wave;
    Pose.Wrist=Turn+FRotator(-12,0,18)*Wave;
    Pose.Lift=FVector(0,0,9.4+Wave);
    Pose.Face=FRotator(-4,15,(Role==E::Gravity?124.:Role==E::Surge?-38.:12.)*Push*Motion);
    Pose.Scale=(Tactical?.87f:.67f)*Step(.13f,.27f)*(1-Step(.61f,.78f))*(1+.14f*Wave);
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
