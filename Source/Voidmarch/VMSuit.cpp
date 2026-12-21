#include "VMSuit.h"
#include "VMGame.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "GameFramework/PlayerController.h"
#include "VMesh.h"
#include "VMExtras.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace VMSuit
{
using V=FVector;
using R=FRotator;
constexpr uint32 Carbon=0x162334, Steel=0x46566C, Cloth=0x29384C, Trim=0xCBCDD4;
constexpr uint32 Factory[]={
    0xD3D6D4,0x94CEAD,0x5D919F,0xCE5D3C,0x7469AB,0xADB5D1,0x416CA9,
    0x85B4D6,0x675B85,0xDBA43E,0x72935F,0xAB8556,0x6097A9,0x938469
};

void Armor(FVMesh& M,FVMesh& Helm,int Op,uint32 Paint,uint32 Accent)
{
    const bool Heavy=Op==0 || Op==5 || Op==6 || Op==13;
    const bool Recon=Op==2 || Op==7 || Op==8 || Op==11 || Op==12;
    const bool Medic=Op==1 || Op==10;
    M.Oval({0,0,4},{14,19,13},Cloth);
    M.Oval({0,0,23},{13.7,17.6,20},Carbon);
    M.Oval({0,0,39},{15.45,22,20.3},Steel);
    M.Tube({0,0,44},{0,0,64},12,9,Carbon,12);
    M.Box({12.5,0,37},{6.2,32,21},Paint);
    M.Box({13.1,0,46},{7,28,7},Trim);
    M.Box({16.32,0,38},{1.76,13.42,10.1},Carbon);
    M.Box({17.36,0,38},{1.16,8.26,2.26},Accent);
    if(Medic) M.Box({17.46,0,38},{1.13,2.21,8.36},Accent);
    if(Heavy)
    {
        M.Box({17.1,0,28},{4.4,33,5.21},Steel);
        M.Box({-17,0,36},{18,39,38},Carbon);
        M.Box({-26,0,42},{4.7,34,24},Steel);
    }
    M.Box({-14,0,33},{13,25,31},Carbon);
    double Rear=Heavy?-29.:-21.;
    for(int J=0;J<3;++J)
    {
        M.Box({Rear,0,45.-5*J},{3,18,2.8},J==0?Accent:Steel);
        M.Box({13.2,0,14.+4.4*J},{4,23,3.1},J==0?Steel:Cloth);
    }
    for(int S:{-1,1})
    {
        M.Box({5,18.*S,38},{18,8,23},Paint,R(0,0,8*S));
        M.Box({9.5,12.*S,11},{11,9,14},Steel);
        M.Box({14,12.*S,14},{4,9.4,4.8},Carbon);
        M.Box({0,19.*S,8},{13.21,5,13.64},Carbon);
        M.Box({-7,18.*S,46},{12,8.92,10.1},Steel);
        V Back(Rear+5,14.*S,0);
        M.Tube(Back+V(0,0,17),Back+V(0,0,48),4.1,4.9,Paint);
        M.Tube(Back+V(0,0,39),Back+V(0,0,42),5.18,5.18,Accent);
        M.Tube(Back+V(0,0,48),Back+V(0,0,51),4.99,3,Steel);
    }
    if(Recon)
    {
        M.Tube({-17,12,47},{-22,12,74},1.23,.66,Steel,6);
        M.Tube({-22,12,73},{-22,12,75},1.29,1.29,Accent,6);
    }
    // The brow and visor are built around a local eye height of 0.
    Helm.Oval({0,0,-1},{13.54,12.42,14.52},Carbon);
    Helm.Oval({-2,0,3.12},{13.28,13.36,12.17},Paint);
    Helm.Oval({9,0,.42},{6.81,12.07,6.19},Carbon);
    Helm.Oval({10,0,.63},{6.17,11.76,3.35},Accent);
    Helm.Box({11,0,-6.4},{6.11,15,5.81},Steel);
    Helm.Box({12,0,-8.36},{6,11,4.8},Cloth);
    Helm.Box({13.41,0,5.04},{3.33,22.3,2.24},Paint);
    for(int S:{-1,1})
    {
        Helm.Tube({-2,10.*S,0},{-2,14.*S,0},5.6,5.2,Steel,10);
        Helm.Tube({-2,14.*S,0},{-2,14.6*S,0},3.59,3.59,Carbon,10);
        Helm.Tube({-2,14.6*S,0},{-2,14.97*S,0},1.29,1.29,Accent,10);
        Helm.Box({11,8.6*S,-4.4},{4.56,3.95,11.31},Paint,R(0,0,S*19));
        if(Heavy) Helm.Box({-4,11.*S,4.31},{14,4,12},Paint);
        if(Recon) Helm.Tube({-4,9.*S,10},{-10,12.*S,18},2.61,1.36,Steel,5);
    }
}

void Limbs(FVMesh& Thigh,FVMesh& Shin,FVMesh& Boot,FVMesh& Upper,FVMesh& Lower,FVMesh& Glove,
           uint32 Paint,uint32 Tint,float Bulk)
{
    // Local +X runs along each limb. Only the longitudinal axis scales during IK.
    Thigh.Tube({0,0,0},{40,0,0},11,8.61,Cloth,10);
    Thigh.Oval({5,0,0},{11,11,11},Cloth);
    Thigh.Tube({9,0,0},{13,0,0},11.3,11.3,Carbon,10);
    Thigh.Tube({17,0,0},{30,0,0},10.65,9.64,Steel,10);
    Thigh.Tube({30,0,0},{33,0,0},9.71,9.71,Carbon,10);
    Shin.Tube({0,0,0},{40,0,0},8.63,6.14,Carbon,10);
    Shin.Oval({0,0,0},{9.42,9.27,9.27},Paint);
    Shin.Tube({7,0,0},{26,0,0},9.31,7.46,Steel,10);
    Shin.Tube({24,0,0},{27,0,0},7.83,7.83,Paint,10);
    Shin.Tube({29,0,0},{33,0,0},7.4,7.53,Cloth,10);
    Boot.Oval({1,0,-1},{10,8,9},Cloth);
    Boot.Box({4.7,0,-5.8},{28,15,9.35},Carbon);
    Boot.Oval({12.8,0,-4},{7.92,7.71,5.95},Steel);
    Boot.Box({5.3,0,-10},{29.68,15.31,3.85},Carbon);
    Upper.Tube({0,0,0},{31,0,0},8.93,6.44,Cloth,10);
    Upper.Oval({4,0,0},V(11,10.12,10.12)*Bulk,Paint);
    Upper.Tube({10,0,0},{13,0,0},9.61*Bulk,9.61*Bulk,Carbon,10);
    Upper.Tube({14,0,0},{16,0,0},8.82*Bulk,8.82*Bulk,Tint,10);
    Upper.Tube({17,0,0},{20,0,0},8.55*Bulk,8.55*Bulk,Steel,10);
    Lower.Tube({0,0,0},{29,0,0},6.84,4.43,Carbon,10);
    Lower.Oval({0,0,0},{7.3,7.4,7.4},Steel);
    Lower.Tube({5,0,0},{18,0,0},7.66,6.21,Paint,10);
    Lower.Tube({18,0,0},{20,0,0},6.47,6.11,Steel,10);
    Lower.Tube({25,0,0},{27,0,0},5.16,5.16,Tint,10);
    Glove.Oval({-.2,0,-1},{7,5.09,6.18},Cloth);
    Glove.Box({.2,0,3},{7.1,7,2.64},Steel);
    for(int J=0;J<4;++J) Glove.Oval({J*2.25-3.42,0,-4},{1.28,4.12,2.16},Carbon);
}

// Equal-length two-link solve with an explicit pole direction. The fallback
// keeps limb rotations finite when the target reaches the shoulder.
V Joint(V A,V B,V Pole,double Length)
{
    const V D=B-A;
    V Axis=D.GetSafeNormal();
    V Bend=(Pole-Axis*(Pole|Axis)).GetSafeNormal();
    if(Bend.IsNearlyZero()) Bend=V::ForwardVector;
    return (A+B)*.5+Bend*FMath::Sqrt(FMath::Max(0.,Length*Length-.25*D.SizeSquared()));
}

void Link(UProceduralMeshComponent* Part,V From,V To,double Length)
{
    V Span=To-From;
    Part->SetRelativeLocationAndRotation(From,Span.Rotation());
    Part->SetRelativeScale3D(V(FMath::Max(.1,Span.Size()/Length),1,1));
}
}


// An owner-only, camera-relative turntable uses the same equipment geometry as
// the other players. Only rebuild on a selection change, never per frame.
void AVMPilot::Showcase(float Dt)
{
    using namespace VMSuit;
    int32 Item=-1,Category=-1,Finish=Kit.Coat;
    if(Screen==VM::Roster)
    {
        Item=Panel==0?Selected:Kit.Op; Category=0;
        if(Panel==1 && Selected>=4) Finish=Selected-4;
    }
    if(Screen==VM::Archive)
    {
        if(Panel==0){Item=Selected+5;Category=0;}
        if(Panel==1){Item=Selected+6;Category=1;}
        if(Panel==2){Item=Selected<2?Selected+3:Selected+1;Category=Selected<2?2:3;}
        if(Panel==4){Item=Kit.Op;Finish=Selected+1;Category=0;}
    }
    if(Screen==VM::Bench){Item=Selected;Category=Panel+1;}
    if(Screen==VM::Loot)
    {
        Item=Selected==Count()-1?Kit.Gun:State->Offer(Selected).Gun; Category=1;
    }
    const int Key=Category<0?-1:Category*512+Finish*64+Item;
    const bool Hide=Screen==VM::Title || Screen==VM::Roster || Screen==VM::Archive || Screen==VM::Bench || Screen==VM::Loot;
    if(Hide || WasHidden)
    {
        for(USceneComponent* Part:Eye->GetAttachChildren())
            if(Part && Part!=Stand.Get()) Part->SetHiddenInGame(Hide,true);
        WasHidden=Hide;
    }
    if(Key!=StandId)
    {
        if(Stand.IsValid())
        {
            TArray<USceneComponent*> Parts;
            Stand->GetChildrenComponents(true,Parts);
            for(auto* Part:Parts) Part->DestroyComponent();
            Stand->DestroyComponent();
        }
        Stand.Reset(); StandId=Key; InspectTime=0;
        if(Key==-1) return;
        auto* Root=NewObject<USceneComponent>(this);
        Root->SetupAttachment(Eye); Root->RegisterComponent();
        Stand=Root;
        auto* Lamp=NewObject<UPointLightComponent>(this);
        Lamp->SetupAttachment(Root); Lamp->SetUseInverseSquaredFalloff(false);
        Lamp->SetLightFalloffExponent(2); Lamp->SetCastShadows(false);
        Lamp->SetIntensity(6.5f); Lamp->SetAttenuationRadius(31);
        Lamp->SetLightColor(FLinearColor(.8f,.94f,1.f));
        Lamp->RegisterComponent();
        auto Attach=[Root](const FVMesh& Object, V At=V::ZeroVector,R Angle=R::ZeroRotator)
        {
            auto* Part=Object.Attach(Root,false);
            Part->SetOnlyOwnerSee(true);
            Part->SetRelativeLocationAndRotation(At,Angle);
            return Part;
        };
        if(Category==0)
        {
            const uint32 C=Finish?VM::Paint[Finish]:Factory[Item];
            const uint32 Glow=0xFF000000|VM::Tints[VM::Guns[VM::Ops[Item].Gun].Element];
            FVMesh Shell,Head,Thigh,Shin,Boot,Upper,Lower,Glove,Gun,Disk;
            Armor(Shell,Head,Item,C,Glow);
            Limbs(Thigh,Shin,Boot,Upper,Lower,Glove,C,Glow,VM::Ops[Item].HP>130?1.24f:1);
            VMArmory::WorldGun(Gun,VM::Ops[Item].Gun);
            Attach(Shell); Attach(Head,{0,0,66},R(-4,13,0));
            const V RifleAt(28,10,49);
            const R Hold(-17,-23,-6);
            Attach(Gun,RifleAt,Hold);
            for(double Side:{-1.,1.})
            {
                V Hip(0,Side*11,0), Ankle(-7*Side,17*Side,-78);
                V Knee=Joint(Hip,Ankle,V(1,Side*.18,0),41);
                Link(Attach(Thigh),Hip,Knee,40);
                Link(Attach(Shin),Knee,Ankle,40);
                Attach(Boot,Ankle,R(0,Side*10,0));
                V Shoulder(1,Side*22,48);
                V Palm=RifleAt+Hold.RotateVector(Side<0?V(24,-1,-12):V(-3,2,-17));
                V Elbow=Joint(Shoulder,Palm,V(-.55,1.12*Side,-1.6),30.5);
                Link(Attach(Upper),Shoulder,Elbow,31);
                Link(Attach(Lower),Elbow,Palm,29);
                Attach(Glove,Palm,Hold);
            }
            Disk.Tube({0,0,-94},{0,0,-90},49,50,Carbon,32);
            Disk.Tube({0,0,-90},{0,0,-89},50,50,Glow,32);
            Disk.Tube({0,0,-89},{0,0,-88},48,45,Steel,32);
            Attach(Disk);
            StandSize=190;
        }
        else
        {
            FVMesh M;
            if(Category==1) FVMGun::Ground(M,Item);
            if(Category==2) VMArmory::BladeModel(M,Item);
            if(Category==3) VMArmory::PowerModel(M,Item);
            auto* Part=Attach(M);
            auto Bounds=static_cast<USceneComponent*>(Part)->CalcBounds(FTransform::Identity);
            Part->SetRelativeLocation(-Bounds.Origin);
            StandSize=FMath::Max(1.,2*Bounds.BoxExtent.GetMax());
        }
        Lamp->SetRelativeLocation(V(.36,-.14,.39)*StandSize);
    }
    if(!Stand.IsValid()) return;
    InspectTime+=Dt;
    int VX=0,VY=0;
    if(auto* PC=Cast<APlayerController>(Controller)) PC->GetViewportSize(VX,VY);
    if(!VX || !VY) return;
    const double Ratio=double(VY)/VX;
    const double Half=22*FMath::Tan(FMath::DegreesToRadians(Eye->FieldOfView*.5));
    const double Wave=FMath::Sin(InspectTime*.89f);
    const double Extent=Category==0?.85:Category==3?.46:.94;
    Stand->SetRelativeScale3D(V(Half*Extent*FMath::Min(.5625,Ratio)/StandSize));
    Stand->SetRelativeLocation({22,Half*.50,Half*Ratio*(.37+.009*Wave)});
    Stand->SetRelativeRotation(Category==0?R(-9,-120+Wave*12,0):R(8,-62+Wave*10,-6));
}

void FVMBody::Refresh(AVMPilot* Pilot)
{
    using namespace VMSuit;
    auto Set=[&](FPart& Slot,const FVMesh& Shape)
    {
        if(Slot.IsValid()) Shape.Apply(Slot.Get());
        else
        {
            Slot=Shape.Attach(Pilot->GetRootComponent());
            Slot->SetOwnerNoSee(true);
        }
    };
    const auto& Kit=Pilot->Kit;
    if(LastOp!=Kit.Op || LastCoat!=Kit.Coat)
    {
        LastOp=Kit.Op;
        LastCoat=Kit.Coat;
        const uint32 Paint=LastCoat?VM::Paint[LastCoat]:Factory[LastOp];
        uint32 Tint=VM::Tints[VM::Guns[VM::Ops[LastOp].Gun].Element]|0xff000000u;
        if(LastOp==1 || LastOp==10) Tint=0xFF36FF95;
        FVMesh Shell,Head,Thigh,Shin,Boot,Upper,Lower,Glove;
        Armor(Shell,Head,LastOp,Paint,Tint);
        Limbs(Thigh,Shin,Boot,Upper,Lower,Glove,Paint,Tint,VM::Ops[LastOp].HP>130?1.24f:1.f);
        Set(Torso,Shell);
        Set(Helmet,Head);
        for(auto& Limb:Side)
        {
            Set(Limb.Thigh,Thigh); Set(Limb.Shin,Shin); Set(Limb.Boot,Boot);
            Set(Limb.Upper,Upper); Set(Limb.Lower,Lower); Set(Limb.Glove,Glove);
        }
    }
    if(LastGun!=Kit.Gun)
    {
        FVMesh M;
        LastGun=Kit.Gun;
        BarrelEnd=VMArmory::WorldGun(M,LastGun);
        Set(Rifle,M);
    }
    if(LastBlade!=Kit.Blade)
    {
        FVMesh M;
        LastBlade=Kit.Blade;
        VMArmory::BladeModel(M,LastBlade);
        Set(Tool,M);
    }
    if(LastPower!=Kit.Power)
    {
        FVMesh M;
        LastPower=Kit.Power;
        VMArmory::PowerModel(M,LastPower);
        Set(Payload,M);
    }
}

FVector FVMBody::Muzzle() const
{
    return Rifle.IsValid()?Rifle->GetComponentTransform().TransformPosition(BarrelEnd):FVector::ZeroVector;
}

void FVMBody::Update(AVMPilot* Pilot,float Dt)
{
    using namespace VMSuit;
    Refresh(Pilot);
    const auto& Kit=Pilot->Kit;
    const bool Down=Kit.HP<=0;
    const V Velocity=Pilot->GetActorQuat().UnrotateVector(Pilot->GetVelocity());
    const bool Airborne=Pilot->GetCharacterMovement()->IsFalling();
    const float Speed=float(Velocity.Size2D());
    auto Smooth=[Dt](float A,float B,float Rate){return B+(A-B)*FMath::Exp(-Rate*Dt);};
    Stance=Smooth(Stance,Pilot->bIsCrouched?1.f:0.f,16);
    Pace=Smooth(Pace,Down||Airborne?0.f:FMath::Min(1.f,Speed/490.f),13);
    Fall=Smooth(Fall,Down?1.f:0.f,12);
    Aim=Smooth(Aim,Pilot->Scoped&&!Down?1.f:0.f,18);
    Gait+=Dt*Pace*(11+Speed*.005f);
    const double FootZ=-Pilot->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
    const float Lift=FMath::Sin(Gait);
    const double H=89.-29.*Stance-3.8*Pace*FMath::Abs(Lift);
    const V Hips(-4.*Stance-12.*Fall,1.85*Lift*Pace,FootZ+FMath::Lerp(H,22.,double(Fall)));
    R Lean(-11.*Stance-7.*Pace-8.*Fall,0,3.*Pace*Lift);
    Torso->SetRelativeLocationAndRotation(Hips,Lean);
    const double Pitch=FMath::Clamp(FRotator::NormalizeAxis(Pilot->GetBaseAimRotation().Pitch),-84.,84.);
    const V Head=Hips+Lean.RotateVector(V(2.1+Aim*3.1,4.7*Aim,67.-3.8*Aim));
    Helmet->SetRelativeLocationAndRotation(Head,R(Pitch*.71-28.*Fall,0,Lean.Roll+7.*Aim));

    // Bring the stock to the shoulder and rotate the held weapon around the
    // eye instead of pitching the entire body. No camera scale is applied here.
    const double Wave=VMArmory::AnimateProgress(Pilot->Swing>0?1.f-Pilot->Swing/.52f:0.f,SwingClock,Dt,.52f);
    const float Cast=VMArmory::AnimateProgress(VMArmory::CastProgress(Pilot->Grenade,Kit.Power),CastClock,Dt,.55f);
    const double Change=Pilot->Reload>0?FMath::Sin(UE_DOUBLE_PI*FMath::Clamp(1.-Pilot->Reload/Kit.ReloadTime(),0.,1.)):0.;
    const double Strike=FMath::Sin(UE_DOUBLE_PI*Wave);
    const double Low=(Pilot->Sprinting?.82:0.)+Fall*.88;
    const R Orientation(Pitch-16.*Low-18.*Strike+8.*Change,-2.7*(1.-Aim)-9.*Low,24.*Change-22.*Strike);
    const V Offset(24.5,7.8*(1.-Aim)+7.*Strike,-12.4*(1.-Aim)-6.*Low-14.*Strike+2.7*Change);
    const V Origin=Head+Orientation.RotateVector(Offset);
    Rifle->SetRelativeLocationAndRotation(Origin,Orientation);
    Rifle->SetVisibility(!Down);
    Tool->SetVisibility(!Down && Wave>.11 && Wave<.81);
    Payload->SetVisibility(!Down && Wave<=0 && Cast>.11f && Cast<.62f);

    for(int J=0;J<2;++J)
    {
        auto& Limb=Side[J];
        const double S=J==0?-1.:1.;
        V Hip=Hips+V(0,S*11,0);
        double Height=FMath::Max(0.,S*Lift)*Pace*16.;
        V Ankle(2.+6.*Stance,S*(12.7+3.*Stance),FootZ+11.7+Height);
        Ankle+=Velocity.GetSafeNormal2D()*(25.*S*Pace*FMath::Cos(Gait));
        if(Airborne) Ankle+=V(-S*12,0,9+7*S);
        Ankle=FMath::Lerp(Ankle,V(46.+8.*S,S*17.,FootZ+10.),double(Fall));
        V Knee=Joint(Hip,Ankle,V(1,S*.18,.01),41);
        Link(Limb.Thigh.Get(),Hip,Knee,40);
        Link(Limb.Shin.Get(),Knee,Ankle,40);
        Limb.Boot->SetRelativeLocationAndRotation(Ankle,R(-Height*.46+Fall*61,S*7.5,0));

        const V Shoulder=Hips+Lean.RotateVector(V(1.4,22.*S,48.5));
        V Grip=J?V(-3,2,-17):V(24,-1,-12);
        if(J==0) Grip=FMath::Lerp(Grip,V(8,-4,-23),Change);
        V Palm=Origin+Orientation.RotateVector(Grip);
        R Fist=Orientation;
        if(!J)
        {
            double T=Wave>0?Wave:double(Cast);
            if(T>0)
            {
                const double Draw=FMath::SmoothStep(0.,.21,T)*(1.-FMath::SmoothStep(.68,1.,T));
                const double Through=FMath::SmoothStep(.22,.55,T);
                const bool Thrust=Kit.Blade==2 || Kit.Blade==3;
                const bool Slash=Kit.Blade==0 || Kit.Blade==4;
                V Start(21,-19,10), Finish(53,11,-5);
                if(Wave>0)
                {
                    Start=V(25,-10,Kit.Blade==1?12:1);
                    Finish=V(Thrust?58:48,Slash?27:13,-8);
                    Fist=R(Pitch+(Thrust?9:38)-(Thrust?6:53)*Through,
                        Slash?-12.+55.*Through:9.,-35.*Through);
                }
                else Fist=R(Pitch+8,18,0);
                V ToolHand=Shoulder+R(Pitch,0,0).RotateVector(FMath::Lerp(Start,Finish,Through));
                Palm=FMath::Lerp(Palm,ToolHand,Draw);
                Tool->SetRelativeLocationAndRotation(Palm,Fist);
                Payload->SetRelativeLocationAndRotation(Palm+V(0,0,3),R(0,0,17*T));
            }
        }
        Palm=FMath::Lerp(Palm,Hips+V(26,28.*S,6),double(Fall));
        const V Elbow=Joint(Shoulder,Palm,V(-.55,1.12*S,-1.6),30.5);
        Link(Limb.Upper.Get(),Shoulder,Elbow,31);
        Link(Limb.Lower.Get(),Elbow,Palm,29);
        Limb.Glove->SetRelativeLocationAndRotation(Palm,Fist);
    }
}
