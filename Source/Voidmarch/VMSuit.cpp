#include "VMSuit.h"
#include "VMAbilityPose.h"
#include "Engine/World.h"
#include "VMGame.h"
#include "VMReward.h"
#include "VMCacheLayout.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "SceneView.h"
#include "VMWeaponPose.h"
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

void Limbs(FVMesh& Thigh,FVMesh& Shin,FVMesh& Boot,FVMesh& Upper,FVMesh& Lower,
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

// GripModel authors the trigger glove in receiver space and the support
// glove about the fore-end. End the sleeve at each glove's actual cuff.
const V Cuff[]={V(-4.07,-4.88,-3.81), V(-7.3,3.82,-20.31)};
const V Trigger(-4,1.9,-18);
void PoseArm(UProceduralMeshComponent* Upper,UProceduralMeshComponent* Lower,UProceduralMeshComponent* Hand,
             V Shoulder,const FTransform& Glove,int32 Index)
{
    Hand->SetRelativeTransform(Glove);
    const V Wrist=Glove.TransformPosition(Cuff[Index]);
    const V Reach=Wrist-Shoulder;
    V Axis=Reach.GetSafeNormal();
    if(Axis.IsNearlyZero()) Axis=V::ForwardVector;
    // A little movement of the shoulder pad lets the arm extend overhead
    // without stretching the sleeve or popping through a locked elbow.
    const double Span=FMath::Clamp(Reach.Size(),6.,59.7);
    Shoulder=Wrist-Axis*Span;
    const V Pole(-.55,Index?1.12:-1.12,-1.6);
    V Bend=(Pole-Axis*(Pole|Axis)).GetSafeNormal();
    if(Bend.IsNearlyZero()) Bend=(Axis^V::UpVector).GetSafeNormal();
    const double Along=(31.*31.-29.*29.+Span*Span)/(2.*Span);
    const V Elbow=Shoulder+Axis*Along+Bend*FMath::Sqrt(FMath::Max(0.,31.*31.-Along*Along));
    Link(Upper,Shoulder,Elbow,31);
    Link(Lower,Elbow,Wrist,29);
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
        using VMReward::EKind;
        const auto Card=VMReward::Deal(State->Run,Kit)[FMath::Clamp(Selected,0,2)];
        if(Card.Kind==EKind::Gun) { Item=Card.Id; Category=1; }
        else if(Card.Kind==EKind::Grenade || Card.Kind==EKind::Spell) { Item=Card.Id; Category=3; }
        else if(Card.Kind==EKind::Path) { Item=Kit.Op; Category=0; }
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
            FVMesh Shell,Head,Thigh,Shin,Boot,Upper,Lower,Gun,Disk;
            Armor(Shell,Head,Item,C,Glow);
            Limbs(Thigh,Shin,Boot,Upper,Lower,C,Glow,VM::Ops[Item].HP>130?1.24f:1);
            VMArmory::WorldGun(Gun,VM::Ops[Item].Gun);
            const auto Rest=VMArmory::SampleWeapon(VM::Guns[VM::Ops[Item].Gun].Family,0.f);
            Attach(Shell); Attach(Head,{0,0,66},R(-4,13,0));
            const V RifleAt(34,10,52);
            const R Hold(-14,-25,-6);
            const FTransform GunPose(Hold,RifleAt);
            Attach(Gun,RifleAt,Hold);
            for(double Side:{-1.,1.})
            {
                V Hip(0,Side*11,0), Ankle(-7*Side,17*Side,-78);
                V Knee=Joint(Hip,Ankle,V(1,Side*.18,0),41);
                Link(Attach(Thigh),Hip,Knee,40);
                Link(Attach(Shin),Knee,Ankle,40);
                Attach(Boot,Ankle,R(0,Side*10,0));
                FVMesh Glove;
                VMArmory::GripModel(Glove,Side<0,C);
                PoseArm(Attach(Upper),Attach(Lower),Attach(Glove),V(1,Side*22,48),
                    Side<0?Rest.Support*GunPose:GunPose,Side<0?0:1);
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
    const double Wave=Shake>0?FMath::Sin(InspectTime*.89f):0.;
    if(Screen==VM::Loot)
    {
        // The camera can maintain either FOV axis. Convert a canvas unit to
        // a camera-local distance at the preview plane for the actual view.
        const double Scale=FMath::Min(VX/1440.,VY/810.);
        double Unit=2.*Half*Scale/VX;
        const auto* PC=Cast<APlayerController>(Controller);
        const auto* LP=PC?PC->GetLocalPlayer():nullptr;
        FSceneViewProjectionData Projection;
        if(LP && LP->ViewportClient && LP->ViewportClient->Viewport &&
            LP->GetProjectionData(LP->ViewportClient->Viewport,Projection))
            Unit=44.*Scale/(VX*Projection.ProjectionMatrix.M[0][0]);
        const double Span=Category==1?428.:Category==3?160.:195.;
        Stand->SetRelativeScale3D(V(Unit*Span/StandSize));
        Stand->SetRelativeLocation({22,Unit*VMCacheLayout::PreviewX,-Unit*(VMCacheLayout::PreviewY+2*Wave)});
    }
    else
    {
        const double Extent=Category==0?.85:Category==3?.46:.94;
        Stand->SetRelativeScale3D(V(Half*Extent*FMath::Min(.5625,Ratio)/StandSize));
        Stand->SetRelativeLocation({22,Half*.50,Half*Ratio*(.37+.009*Wave)});
    }
    Stand->SetRelativeRotation(Category==0?R(-9,-120+Wave*12,0):R(8,-62+Wave*10,-6));
}

void FVMBody::Refresh(AVMPilot* Pilot)
{
    using namespace VMSuit;
    auto Set=[&](FPart& Slot,const FVMesh& Shape,USceneComponent* Parent=nullptr)
    {
        if(Slot.IsValid()) Shape.Apply(Slot.Get());
        else
        {
            Slot=Shape.Attach(Parent?Parent:Pilot->GetRootComponent());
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
        FVMesh Shell,Head,Thigh,Shin,Boot,Upper,Lower;
        Armor(Shell,Head,LastOp,Paint,Tint);
        Limbs(Thigh,Shin,Boot,Upper,Lower,Paint,Tint,VM::Ops[LastOp].HP>130?1.24f:1.f);
        Set(Torso,Shell);
        Set(Helmet,Head);
        FVMesh Insignia;
        VMArmory::AbilityModel(Insignia,LastOp,true);
        Set(Bracer,Insignia);
        for(int32 J=0;J<2;++J)
        {
            auto& Limb=Side[J];
            FVMesh Glove;
            VMArmory::GripModel(Glove,J==0,Paint);
            Set(Limb.Thigh,Thigh); Set(Limb.Shin,Shin); Set(Limb.Boot,Boot);
            Set(Limb.Upper,Upper); Set(Limb.Lower,Lower); Set(Limb.Glove,Glove);
        }
    }
    if(LastGun!=Kit.Gun)
    {
        FVMesh M,Magazine,Slide;
        LastGun=Kit.Gun;
        LastShots=Kit.Shots;
        ReloadClock=Kick=0;
        BarrelEnd=VMArmory::WorldGun(M,LastGun,&Magazine,&Slide);
        Set(Rifle,M);
        Set(Cell,Magazine,Rifle.Get());
        Set(Bolt,Slide,Rifle.Get());
    }
    if(LastBlade!=Kit.Blade)
    {
        FVMesh M;
        LastBlade=Kit.Blade;
        VMArmory::BladeModel(M,LastBlade);
        Set(Tool,M);
    }
    if(LastPower!=Pilot->ActivePower())
    {
        FVMesh M;
        LastPower=Pilot->ActivePower();
        VMArmory::AbilityModel(M,LastPower,false);
        Set(Payload,M);
    }
}

FVector FVMBody::Muzzle() const
{
    return Rifle.IsValid()?Rifle->GetComponentTransform().TransformPosition(BarrelEnd):FVector::ZeroVector;
}

float FVMBody::ContactError() const
{
    using namespace VMSuit;
    if(!Rifle.IsValid() || !Rifle->GetVisibleFlag() || !Cell.IsValid() || !Bolt.IsValid()) return BIG_NUMBER;
    const FTransform& Gun=Rifle->GetComponentTransform();
    FTransform Left=Support*Gun;
    if(HoldingCell)
    {
        // The original catch must stay rigid relative to the actual loose
        // cell, even when it rotates out of the receiver during a reload.
        const int32 Family=VM::Guns[LastGun].Family;
        const auto Catch=VMArmory::SampleWeapon(Family,VMArmory::ReloadBeat(Family,0));
        Left=Catch.Support.GetRelativeTransform(Catch.Cell)*Cell->GetComponentTransform();
    }
    double Error=0;
    for(int32 J=0;J<2;++J)
    {
        const auto& Limb=Side[J];
        if(!Limb.Glove.IsValid() || !Limb.Lower.IsValid()) return BIG_NUMBER;
        const FTransform& Hand=Limb.Glove->GetComponentTransform();
        const FTransform& Expected=J?Gun:Left;
        const V Grip=J?Trigger:V::ZeroVector;
        const V Wrist=Hand.TransformPosition(Cuff[J]);
        const V Sleeve=Limb.Lower->GetComponentTransform().TransformPosition(V(29,0,0));
        Error=FMath::Max(Error,V::Dist(Hand.TransformPosition(Grip),Expected.TransformPosition(Grip)));
        Error=FMath::Max(Error,V::Dist(Wrist,Expected.TransformPosition(Cuff[J])));
        Error=FMath::Max(Error,V::Dist(Wrist,Sleeve));
    }
    return float(Error);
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
    Aim=Smooth(Aim,Pilot->Scoped && !Down && Pilot->Reload<=0 && Pilot->Swing<=0?1.f:0.f,18);
    Sprint=Smooth(Sprint,Pilot->Sprinting && !Down && !Pilot->Scoped && Pilot->Reload<=0?1.f:0.f,15);
    Gait+=Dt*Pace*(11+Speed*.005f);
    const double FootZ=-Pilot->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
    const float Lift=FMath::Sin(Gait);
    const double H=89.-29.*Stance-3.8*Pace*FMath::Abs(Lift);
    const V Hips(-4.*Stance-12.*Fall,1.85*Lift*Pace,FootZ+FMath::Lerp(H,22.,double(Fall)));
    const double Pitch=FMath::Clamp(FRotator::NormalizeAxis(Pilot->GetBaseAimRotation().Pitch),-84.,84.);
    const double Hinge=FMath::Max(0.,Pitch-24.)*.38+FMath::Min(0.,Pitch+24.)*.54;
    const R Lean(Hinge*(1.-Fall)-11.*Stance-7.*Pace-8.*Fall,0,3.*Pace*Lift);
    Torso->SetRelativeLocationAndRotation(Hips,Lean);
    const V Head=Hips+Lean.RotateVector(V(2.1+Aim*3.1,4.7*Aim,67.-3.8*Aim));
    Helmet->SetRelativeLocationAndRotation(Head,R(Pitch*.71-28.*Fall,0,Lean.Roll+7.*Aim));

    // Bring the stock to the shoulder and rotate the held weapon around the
    // eye instead of pitching the entire body. No camera scale is applied here.
    const double Wave=VMArmory::AnimateProgress(Pilot->Swing>0?1.f-Pilot->Swing/.52f:0.f,SwingClock,Dt,.52f);
    const float Throw=VMArmory::AnimateProgress(Pilot->ThrowPhase(),CastClock,Dt,.55f);
    const float Tactical=VMArmory::AnimateProgress(Pilot->TacticalPhase(),TacticalClock,Dt,.65f);
    const float Reload=VMArmory::AnimateProgress(Pilot->Reload>0?1.f-Pilot->Reload/Kit.ReloadTime():0.f,
        ReloadClock,Dt,Kit.ReloadTime());
    // Start recoil after the firing pose so the remote trail still originates
    // at the observed muzzle. A replicated counter can skip multiple shots.
    const float Impulse=Kick;
    Kick=!Down && Kit.Shots>LastShots?1.f:Kick*FMath::Exp(-20.f*Dt);
    LastShots=Kit.Shots;
    const auto Pose=VMArmory::SampleWeapon(Kit.Arm().Family,Reload,Impulse);
    const double Recoil=Impulse*(.55+.6*Kit.Arm().Recoil);
    const double Strike=FMath::Sin(UE_DOUBLE_PI*Wave);
    const double Low=Sprint*.82+Fall*.88;
    const R Orientation=R(Pitch-16.*Low-18.*Strike+1.7*Recoil,-4.*(1.-Aim)-12.*Low,
        10.*Sprint-22.*Strike)+Pose.Rotation*.5;
    const V Offset=V(24.5-1.1*Recoil,8.*(1.-Aim)+4.*Aim+7.*Strike,
        -12.4*(1.-Aim)-6.*Low-14.*Strike)+Pose.Offset*.6;
    V Origin=Head+Orientation.RotateVector(Offset);
    // Give the stock clearance from the vest when looking down. Adjust the
    // entire assembly so the magazine and both hands retain their sockets.
    const V Stock=Origin+Orientation.RotateVector(V(-23,0,-11));
    const V Forward=Lean.Vector();
    Origin+=Forward*FMath::Max(0.,14.-((Stock-Hips)|Forward));
    const V Shoulders[]={Hips+Lean.RotateVector(V(1.4,-22,48.5)),Hips+Lean.RotateVector(V(1.4,22,48.5))};
    const V SupportWrist=Origin+Orientation.RotateVector(Pose.Support.TransformPosition(Cuff[0]));
    const V Reach=SupportWrist-Shoulders[0];
    Origin+=Reach.GetClampedToMaxSize(64.)-Reach;
    const FTransform Gun(Orientation,Origin);
    Rifle->SetRelativeTransform(Gun);
    Cell->SetRelativeTransform(Pose.Cell);
    Bolt->SetRelativeTransform(Pose.Bolt);
    if(Rifle->GetVisibleFlag()==Down) Rifle->SetVisibility(!Down,true);
    Tool->SetVisibility(!Down && Wave>.11 && Wave<.81);
    // Cosmetic movement belongs to the viewer, regardless of who is casting.
    const bool UsingSkill=Tactical>0 && Tactical<1;
    const float Phase=UsingSkill?Tactical:Throw;
    VMArmory::FAbilityPose Ability;
    if(!Down && Wave<=0 && Phase>0 && Phase<1)
    {
        const auto* PC=Pilot->GetWorld()->GetFirstPlayerController();
        const auto* Viewer=PC?Cast<AVMPilot>(PC->GetPawn()):nullptr;
        const float Motion=FMath::Clamp(Viewer?Viewer->Shake:1.f,0.f,1.f);
        Ability=VMArmory::SampleAbility(UsingSkill?Kit.Op:LastPower,UsingSkill,Phase,Motion);
    }
    Payload->SetVisibility(!UsingSkill && Ability.Scale>0);
    Bracer->SetVisibility(UsingSkill && Ability.Scale>0);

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

        const V Shoulder=Shoulders[J];
        FTransform Hand=J?Gun:Pose.Support*Gun;
        if(!J)
        {
            const double T=Wave;
            if(Ability.Reach>0)
            {
                const FTransform Eye(R(Pitch,0,0),Head);
                const auto Mark=Ability.Apply(Hand,Eye);
                if(Ability.Scale>0) (UsingSkill?Bracer:Payload)->SetRelativeTransform(Mark);
            }
            else if(T>0)
            {
                const double Draw=FMath::SmoothStep(0.,.21,T)*(1.-FMath::SmoothStep(.68,1.,T));
                const double Through=FMath::SmoothStep(.22,.55,T);
                const bool Thrust=Kit.Blade==2 || Kit.Blade==3;
                const bool Slash=Kit.Blade==0 || Kit.Blade==4;
                const V Start(25,-10,Kit.Blade==1?12:1), Finish(Thrust?58:48,Slash?27:13,-8);
                const R Fist(Pitch+(Thrust?9:38)-(Thrust?6:53)*Through,
                    Slash?-12.+55.*Through:9.,-35.*Through);
                const V ToolHand=Shoulder+R(Pitch,0,0).RotateVector(FMath::Lerp(Start,Finish,Through));
                Hand.BlendWith(FTransform(Fist,ToolHand),float(Draw));
                Tool->SetRelativeLocationAndRotation(Hand.GetLocation(),Hand.GetRotation());
            }
            Support=(T>0 || Ability.Reach>0)?Hand.GetRelativeTransform(Gun):Pose.Support;
            HoldingCell=T<=0 && Ability.Reach<=0 && Reload>=VMArmory::ReloadBeat(Kit.Arm().Family,0)
                && Reload<=VMArmory::ReloadBeat(Kit.Arm().Family,2);
        }
        if(Down)
        {
            const V Palm=Hips+V(26,28.*S,6);
            Hand=FTransform(FQuat::Identity,Palm-(J?Trigger:V::ZeroVector));
        }
        PoseArm(Limb.Upper.Get(),Limb.Lower.Get(),Limb.Glove.Get(),Shoulder,Hand,J);
    }
}
