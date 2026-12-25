#include "VMSuit.h"
#include "VMMelee.h"
#include "VMSpeciesArt.h"
#include "VMAbilityPose.h"
#include "Engine/World.h"
#include "VMGame.h"
#include "VMReward.h"
#include "VMFabricator.h"
#include "VMArchive.h"
#include "VMArmory.h"
#include "VMTactics.h"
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
constexpr uint32 Carbon=0x162334, Steel=0x46566C;
const FName FaceTag(TEXT("OperatorFace"));
const FName MantleTag[]={FName(TEXT("OperatorMantleL")),FName(TEXT("OperatorMantleR"))};
const FName TorsoTag(TEXT("OperatorTorso"));
const FName StudioTag(TEXT("OperatorStudio"));
const FName RankTag(TEXT("ArmoryRankPreview"));
const FName MysteryTag(TEXT("MysteryMark"));
const FName RifleTag(TEXT("ArmoryRifle")),SupportUpperTag(TEXT("ArmoryUpper")),
    SupportLowerTag(TEXT("ArmoryLower")),SupportHandTag(TEXT("ArmoryHand"));

// A quiet camera-facing backdrop keeps the silhouette readable at any
// terminal and any time of day. Rings are in the menu's design coordinates.
void Studio(FVMesh& M,uint32 Light)
{
    constexpr uint32 Navy=0xFF091522;
    M.Quad({2,-3200,2200},{2,3200,2200},{2,3200,-2200},{2,-3200,-2200},Navy);
    auto Ring=[&](double Inside,double Outside,uint32 Tint,double Depth)
    {
        auto At=[&](double Radius,int I){
            const double T=UE_TWO_PI*I/80;
            return V(Depth,Radius*FMath::Sin(T),Radius*FMath::Cos(T));
        };
        for(int I=0;I<80;++I)
        {
            if(Inside==0) M.Tri(V(Depth,0,0),At(Outside,I),At(Outside,I+1),Tint);
            else M.Quad(At(Inside,I),At(Outside,I),At(Outside,I+1),At(Inside,I+1),Tint);
        }
    };
    auto Mix=[](uint32 A,uint32 B,double Alpha){
        uint32 Shade=0xFF000000;
        for(int Shift:{0,8,16})
            Shade|=uint32(FMath::RoundToInt(FMath::Lerp(double((A>>Shift)&255),double((B>>Shift)&255),Alpha)))<<Shift;
        return Shade;
    };
    const uint32 Core=Mix(0xFF26314F,Light,.28);
    for(int J=0;J<64;++J)
        Ring(J*6.,(J+1)*6.,Mix(Core,Navy,FMath::SmoothStep(0.,63.,double(J))),0.);
    // Offset halftone screen and broken rays at the edge of the silhouette.
    // Restrict them to the preview area, outside the face and loadout text.
    for(int S:{-1,1})
    {
        for(int Row=-7;Row<=7;++Row) for(int Col=0;Col<6;++Col)
        {
            const double Y=(103.+12*Col+(Row%2)*5)*S;
            const double Z=Row*13.;
            const double Radius=FMath::Sqrt(Y*Y+Z*Z);
            const double D=3.1*(1.-FMath::SmoothStep(114.,184.,Radius));
            if(D<.7) continue;
            M.Quad({-.45,Y-D,Z},{-.45,Y,Z+D},{-.45,Y+D,Z},{-.45,Y,Z-D},
                Mix(Navy,Light,.19));
        }
        for(int J=-4;J<=5;++J)
        {
            const double T=.23*J;
            const double Y=FMath::Cos(T),Z=FMath::Sin(T);
            const double Len=155.+(J%3)*9;
            const V A(-.7,S*Y*Len,Z*Len);
            const V B(-.7,S*Y*188,Z*188);
            const V Shift(0,3*Z,-3*S*Y);
            M.Tri(A,B,B+Shift,Mix(Navy,Light,J%3?.32:.58));
        }
    }
    Ring(190,192,Mix(Navy,Light,.39),-1);
    Ring(197,198,Mix(Navy,Light,.19),-1);
}

// The same support transform drives both the initial grip and a weapon swap.
// Vary weight distribution, carry angle and eyeline between characters.
struct FStance
{
    double Step,Spread,Raise,Pitch,Yaw,Roll;
};
constexpr FStance Stances[]={
    {-11,21,-2,-18,-52,-9}, {-3,14,-4,-37,-58,6}, {-19,20,3,-43,-48,9},
    {14,20,2,-24,-58,-7}, {-2,14,-5,-11,-57,2}, {-6,22,-3,-21,-57,8},
    {-8,16,2,-8,-57,0}, {6,13,3,-32,-48,4}, {16,14,2,-42,-61,12},
    {-19,22,3,-34,-54,8}, {-7,19,-3,-32,-60,-4}, {12,18,4,-14,-51,-9},
    {-16,19,3,-40,-55,11}, {-5,21,-3,-14,-56,-6}
};
static_assert(UE_ARRAY_COUNT(Stances)==UE_ARRAY_COUNT(VMSpecies::Palette));

// A blank mannequin and a sealed container. No part of either model is
// sampled from the concealed operator, equipment or suit finish.
void MysteryModel(FVMesh& M,bool Pilot)
{
    constexpr uint32 Dark=0xFF040911,Panel=0xFF0B1421,Edge=0xFF192A3B,Gold=0xFFFFCB6A;
    if(Pilot)
    {
        M.Oval({0,0,72},{15,14,18},Dark);
        M.Tube({0,0,48},{0,0,65},13,9,Dark);
        M.Tube({0,0,49},{0,0,58},19,17,Panel);
        M.Oval({0,0,36},{16,27,23},Dark);
        M.Tube({0,0,2},{0,0,39},15,21,Dark);
        M.Oval({0,0,1},{14,19,14},Dark);
        for(double S:{-1.,1.})
        {
            const V Shoulder(0,24*S,45),Elbow(-4,33*S,18),Wrist(4,35*S,-5);
            M.Tube(Shoulder,Elbow,10,7,Dark);
            M.Oval(Shoulder,{12,12,12},Panel);
            M.Tube(Elbow,Wrist,9,6,Panel);
            M.Oval(Wrist-V(0,0,4),{7,6,9},Dark);
            const V Hip(0,10*S,0),Knee(3-S*3,14*S,-38),Ankle(-7*S,17*S,-77);
            M.Tube(Hip,Knee,11,8,Dark);
            M.Oval(Knee,{10,9,10},Panel);
            M.Tube(Knee,Ankle,10,7,Dark);
            M.Box(Ankle+V(5,0,-5),{27,15,13},Panel,R(0,9*S,0));
        }
    }
    else
    {
        M.Box({0,0,0},{61,91,67},Dark);
        for(double S:{-1.,1.})
        {
            M.Box({0,0,36*S},{68,100,8},Panel);
            M.Box({0,0,32*S},{65,95,1},Gold);
            M.Box({0,38*S,0},{65,8,64},Edge);
            M.Box({0,38*S,37},{70,9,10},Edge);
        }
    }
    M.Tube({0,0,-94},{0,0,-90},49,50,Panel,32);
    M.Tube({0,0,-90},{0,0,-89},50,50,Gold,32);
    M.Tube({0,0,-89},{0,0,-88},48,45,Edge,32);
}

// A camera-facing question mark stays legible even when the player turns
// the stand completely around. The stroke uses canvas-space coordinates.
void MysteryMark(FVMesh& M)
{
    constexpr uint32 Gold=0xFFFFDA85;
    auto Curve=[&](V A,V B,V C,V D)
    {
        V Last=A;
        for(int32 I=1;I<=12;++I)
        {
            const double T=I/12.,U=1.-T;
            const V Next=A*(U*U*U)+B*(3.*U*U*T)+C*(3.*U*T*T)+D*(T*T*T);
            M.Tube(Last,Next,7,7,Gold,10);
            M.Oval(Next,V(7),Gold,R::ZeroRotator,8,5);
            Last=Next;
        }
    };
    Curve({0,-26,20},{0,-25,54},{0,26,55},{0,26,22});
    Curve({0,26,22},{0,26,3},{0,0,4},{0,0,-16});
    M.Tube({-1,0,-39},{1,0,-39},9,9,Gold,16);
}

void AnimateFace(USceneComponent* Head,USceneComponent* Eyes,const FTransform& Rest,
                 int Op,double Time,float Motion)
{
    Head->SetRelativeTransform(VMSpecies::HeadPose(Op,Time,Motion)*Rest);
    Eyes->SetRelativeScale3D(V(1,1,VMSpecies::EyeOpen(Op,Time,Motion)));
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

void Link(UProceduralMeshComponent* Part,V From,V To,double Length,bool Leg=false)
{
    V Span=To-From;
    // A nearly vertical leg has an unstable yaw. Keep the painted knee
    // and shin ridge facing forward as the ankle crosses under the hip.
    const R Aim=Leg?FRotationMatrix::MakeFromXZ(Span,V::ForwardVector).Rotator():Span.Rotation();
    Part->SetRelativeLocationAndRotation(From,Aim);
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

// Comparing rifles changes the fore-end grip. The operator, pose of the
// trigger hand, turntable angle, lighting and animation keep their state.
bool Refit(USceneComponent* Root,int32 Op,int32 WeaponId)
{
    UProceduralMeshComponent *Rifle=nullptr,*Upper=nullptr,*Lower=nullptr,*Hand=nullptr;
    USceneComponent* Chest=nullptr;
    for(USceneComponent* Child:Root->GetAttachChildren())
        if(Child && Child->ComponentHasTag(TorsoTag)) { Chest=Child; break; }
    if(!Chest) return false;
    for(USceneComponent* Child:Chest->GetAttachChildren())
    {
        auto* Part=Cast<UProceduralMeshComponent>(Child);
        if(!Part) continue;
        if(Part->ComponentHasTag(RifleTag)) Rifle=Part;
        else if(Part->ComponentHasTag(SupportUpperTag)) Upper=Part;
        else if(Part->ComponentHasTag(SupportLowerTag)) Lower=Part;
        else if(Part->ComponentHasTag(SupportHandTag)) Hand=Part;
    }
    if(!Rifle || !Upper || !Lower || !Hand) return false;
    FVMesh Model;
    VMArmory::WorldGun(Model,WeaponId);
    Model.Apply(Rifle);
    const auto Rest=VMArmory::SampleWeapon(VM::Guns[WeaponId].Family,0.f);
    PoseArm(Upper,Lower,Hand,V(1,-22*VMSpecies::Width(Op),48),Rest.Support*Rifle->GetRelativeTransform(),0);
    return true;
}
}


// An owner-only, camera-relative turntable uses the same equipment geometry as
// the other players. Only rebuild on a selection change, never per frame.
void AVMPilot::Showcase(float Dt)
{
    using namespace VMSuit;
    constexpr int32 UnknownPilot=5,UnknownGear=6;
    int32 Item=-1,Category=-1,Finish=Kit.Coat,PreviewGun=Kit.Gun;
    int32 Marks=0;
    if(Screen==VM::Roster)
    {
        Item=Panel==0?Selected:Kit.Op; Category=0;
        if(Panel==1)
        {
            const auto Choices=VMArmory::Extras(Progress());
            if(Choices.IsValidIndex(Selected) && Choices[Selected]>=4) Finish=Choices[Selected]-4;
        }
    }
    if(Screen==VM::Archive && Panel>=0 && Panel<int32(UE_ARRAY_COUNT(VM::ArchiveRows)) &&
        Selected>=0 && Selected<VM::ArchiveRows[Panel])
    {
        if(VMArchive::Hidden(Progress(),Panel,Selected)) Category=Panel==0?UnknownPilot:UnknownGear;
        else if(Panel==0){Item=Selected+2;Category=0;}
        else if(Panel==1){Item=VM::GunId(Selected);Category=1;}
        else if(Panel==2){Item=Selected<3?Selected+2:VM::PowerIndex(Selected);Category=Selected<3?2:3;}
        else if(Panel==4){Item=Kit.Op;Finish=Selected+1;Category=0;}
    }
    if(Screen==VM::Bench)
    {
        Item=Kit.Op;
        Category=0;
        if(Panel==VMArmory::Gun && Selected>=0)
        {
            const int32 Candidate=VMArmory::Item(Progress(),Kit,Panel,Selected);
            if(Candidate>=0 && Candidate<int32(UE_ARRAY_COUNT(VM::Guns))) PreviewGun=Candidate;
        }
    }
    if(Screen==VM::Shop && !Panel){Item=Kit.Gun; Category=1;}
    if(Screen==VM::Loot || (Screen==VM::Shop && Panel==1 && Selected>=0 && Selected<4))
    {
        using VMReward::EKind;
        const auto Card=Screen==VM::Shop?VMFabricator::Offer(ViewRun(),Kit,Selected).Card:
            (Panel==1 && State->Run.BonusCache()?VMReward::BonusHand(ViewRun(),Kit):
                VMReward::Deal(ViewRun(),Kit))[FMath::Clamp(Selected,0,2)];
        if(Card.Kind==EKind::Gun) { Item=Card.Id; Category=1; }
        else if(Card.Kind==EKind::Melee) { Item=Card.Id; Category=2; }
        else if(Card.Kind==EKind::Grenade || Card.Kind==EKind::Spell) { Item=Card.Id; Category=3; }
        else if(Card.Kind==EKind::Path)
        {
            Item=Kit.Op; Category=0;
            Marks=VMSpecies::PathKey(Card.Id,Card.Tier);
        }
    }
    // Resolve anonymity before building the mesh or looking up a species,
    // palette, weapon or proportion. Unlocking in place invalidates the key.
    if(Category==0)
    {
        if(Item<0 || Item>=int32(UE_ARRAY_COUNT(VM::Ops)) ||
            (Item>=2 && VMArchive::Hidden(Progress(),0,Item-2))) Category=UnknownPilot;
        else if(Finish<0 || Finish>=int32(UE_ARRAY_COUNT(VM::Paint)) ||
            (Finish>0 && VMArchive::Hidden(Progress(),4,Finish-1))) Category=UnknownGear;
    }
    const bool Mystery=Category==UnknownPilot || Category==UnknownGear;
    const bool LootBlade=Category==2 && (Screen==VM::Loot || Screen==VM::Shop);
    int32 Key=Category<0?-1:(LootBlade?4:Category)*512+Finish*64+Item;
    constexpr int32 RankStride=32768;
    if(Mystery) { Key=Category==UnknownPilot?HiddenPilotKey:HiddenItemKey; Marks=0; }
    else if(Category==0)
    {
        if(Screen==VM::Bench)
        {
            if(PreviewGun<0 || PreviewGun>=int32(UE_ARRAY_COUNT(VM::Guns))) PreviewGun=VM::Ops[Item].Gun;
            Key=ArmoryKey(Item,Finish,PreviewGun);
            if(Key!=StandId && Stand.IsValid() && StandId>=ArmoryKey(0,0,0) && StandId<RankStride &&
                StandId%512==Key%512 && Refit(Stand.Get(),Item,PreviewGun)) StandId=Key;
        }
        else
        {
            Key+=Marks*RankStride;
            PreviewGun=VM::Ops[Item].Gun;
            // An operator's default equipment can itself be a secret.
            for(int32 I=0;I<VM::ArchiveRows[1];++I)
                if(VM::GunId(I)==PreviewGun && VMArchive::Hidden(Progress(),1,I))
                {
                    PreviewGun=0;
                    Key+=7*512; // Separate stand for an anonymized starter.
                    break;
                }
        }
    }
    const bool Hide=Screen==VM::Title || Screen==VM::Roster || Screen==VM::Archive || Screen==VM::Bench || Screen==VM::Loot || Screen==VM::Shop;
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
        Stand.Reset(); StandId=Key; InspectTime=InspectYaw=0;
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
        if(Mystery)
        {
            FVMesh Model,Mark,Background;
            MysteryModel(Model,Category==UnknownPilot);
            MysteryMark(Mark);
            Studio(Background,0xFF99C7EA);
            Attach(Model);
            Attach(Mark)->ComponentTags.Add(MysteryTag);
            Attach(Background)->ComponentTags.Add(StudioTag);
            StandSize=188;
            Lamp->SetIntensity(0.f);
        }
        else if(Category==0)
        {
            const uint32 C=Finish?VM::Paint[Finish]:VMSpecies::Palette[Item].Armor;
            const uint32 Glow=0xFF000000|VMSpecies::Palette[Item].Glow;
            const double Width=VMSpecies::Width(Item);
            FVMesh Shell,Head,Eyes,Thigh,Shin,Boot,Upper,Lower,Gun,Disk,Mantle[2];
            VMSpecies::Build({Shell,Head,Eyes,Thigh,Shin,Boot,Upper,Lower,Mantle},Item,C,Marks);
            if(Marks)
            {
                FVMesh Sleeve;
                VMArmory::RankPreview(Sleeve,C,Item,Marks);
                Attach(Sleeve)->ComponentTags.Add(RankTag);
            }
            VMArmory::WorldGun(Gun,PreviewGun);
            const auto Rest=VMArmory::SampleWeapon(VM::Guns[PreviewGun].Family,0.f);
            // Parent the complete carry pose to the chest. Breathing and
            // weight shifts leave both grips intact and the feet planted.
            auto* Chest=Attach(Shell);
            Chest->ComponentTags.Add(TorsoTag);
            auto Wear=[Chest](const FVMesh& Model)
            {
                auto* Part=Model.Attach(Chest,false);
                Part->SetOnlyOwnerSee(true);
                return Part;
            };
            auto* Face=Wear(Head);
            Face->ComponentTags.Add(FaceTag);
            Eyes.Attach(Face,false)->SetOnlyOwnerSee(true);
            FVMesh Background;
            Studio(Background,Glow);
            Attach(Background)->ComponentTags.Add(StudioTag);
            const FStance& StandPose=Stances[Item];
            const V RifleAt(28,16,34+StandPose.Raise);
            const R Hold(StandPose.Pitch,StandPose.Yaw,StandPose.Roll);
            const FTransform GunPose(Hold,RifleAt);
            auto* Held=Wear(Gun);
            Held->SetRelativeTransform(GunPose);
            Held->ComponentTags.Add(RifleTag);
            for(double Side:{-1.,1.})
            {
                const int32 Index=Side>0?1:0;
                Wear(Mantle[Index])->ComponentTags.Add(MantleTag[Index]);
                if(!VMSpecies::Hovers(Item))
                {
                    const double Height=VMSpecies::Proportions[Item].Hip;
                    const V Hip(0,Side*11*Width,Height),Ankle(StandPose.Step*Side,StandPose.Spread*Side*Width,-78);
                    const V Knee=Joint(Hip,Ankle,V(1,Side*.18,0),41+Height*.48);
                    Link(Attach(Thigh),Hip,Knee,40,true);
                    Link(Attach(Shin),Knee,Ankle,40,true);
                    Attach(Boot,Ankle,R(0,Side*14+StandPose.Step*.56,0));
                }
                FVMesh Glove;
                VMArmory::GripModel(Glove,Side<0,C,Item);
                auto* ArmPart=Wear(Upper);
                auto* SleevePart=Wear(Lower);
                auto* GlovePart=Wear(Glove);
                if(Side<0)
                {
                    ArmPart->ComponentTags.Add(SupportUpperTag);
                    SleevePart->ComponentTags.Add(SupportLowerTag);
                    GlovePart->ComponentTags.Add(SupportHandTag);
                }
                PoseArm(ArmPart,SleevePart,GlovePart,V(1,Side*22*Width,48),
                    Side<0?Rest.Support*GunPose:GunPose,Side<0?0:1);
            }
            Disk.Tube({0,0,-94},{0,0,-90},49,50,Carbon,32);
            Disk.Tube({0,0,-90},{0,0,-89},50,50,Glow,32);
            Disk.Tube({0,0,-89},{0,0,-88},48,45,Steel,32);
            Attach(Disk);
            StandSize=168+VMSpecies::Crown(Item);
            Lamp->SetIntensity(12.f);
            Lamp->SetLightColor(FLinearColor(1.f,.91f,.84f));
            auto* Rim=NewObject<UPointLightComponent>(this);
            Rim->SetupAttachment(Root);
            Rim->SetUseInverseSquaredFalloff(false);
            Rim->SetLightFalloffExponent(3); Rim->SetCastShadows(false);
            Rim->SetIntensity(13.f); Rim->SetAttenuationRadius(13);
            Rim->SetLightColor(FLinearColor(.4f,.69f,1.f));
            Rim->SetRelativeLocation(V(-55,33,84));
            Rim->RegisterComponent();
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
            // A hammer needs more vertical clearance than a spear of the same length.
            if(LootBlade) StandSize=FMath::Max<double>(StandSize,5.*Bounds.BoxExtent.Z);
            FVMesh Background;
            Studio(Background,0xFF96C7ED);
            Attach(Background)->ComponentTags.Add(StudioTag);
        }
        Lamp->SetRelativeLocation(V(.36,-.14,.39)*StandSize);
    }
    if(!Stand.IsValid()) return;
    InspectTime+=Dt;
    int VX=0,VY=0;
    if(auto* PC=Cast<APlayerController>(Controller)) PC->GetViewportSize(VX,VY);
    if(!VX || !VY) return;
    const double Half=22*FMath::Tan(FMath::DegreesToRadians(Eye->FieldOfView*.5));
    const double Wave=Shake>0?FMath::Sin(InspectTime*.89f):0.;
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
        const bool Loot=Screen==VM::Loot;
        const bool Gear=Category>=1 && Category<=3;
        const double Span=Category==1?(Loot?428.:452.):LootBlade?398.:Category==3?(Loot?160.:225.):Loot?195.:408.;
        const double Size=Unit*Span/StandSize;
        Stand->SetRelativeScale3D(V(Size));
        Stand->SetRelativeLocation(Loot?V(22,Unit*(VMCacheLayout::PreviewX-(Marks?126.:0.)),-Unit*(VMCacheLayout::PreviewY+2*Wave)):
            V(22,Unit*347,Unit*150-(Gear?0.:Size*(StandSize*.5-94.))));
        if(Gear)
            Stand->SetRelativeRotation(LootBlade?R(4,-85+Wave*4,-5):R(8,-62+Wave*10+(Loot?0:InspectYaw),-6));
        else
        {
            const double Azimuth=FMath::RadiansToDegrees(FMath::Atan2(Stand->GetRelativeLocation().Y,22.));
            Stand->SetRelativeRotation(R(0,180+Azimuth-25+Wave*10+(Loot?0:InspectYaw),0));
        }
        for(USceneComponent* Part:Stand->GetAttachChildren())
        {
            if(Part && Part->ComponentHasTag(TorsoTag))
            {
                const double Rhythm=InspectTime*1.8/VMSpecies::Width(Item)+Item*.51;
                const double Breath=Shake*FMath::Sin(Rhythm);
                const double Shift=Shake*FMath::Sin(Rhythm*.51);
                const auto& Form=VMSpecies::Proportions[Item];
                const double Lift=VMSpecies::Hovers(Item)?3.2:.84;
                Part->SetRelativeLocationAndRotation(V(0,.47*Shift,Form.Hip+Lift*Breath),
                    R(Breath*1.31,Shift*3.8,Shift*1.54));
                const double Nod=Item==0 || Item==3 || Item==5?-27.:Item==4?-19.:-23.;
                const FTransform Rest(R(Nod,13,Stances[Item].Roll*.2),V(7,0,Form.HeadZ),V(Form.HeadSize));
                for(USceneComponent* Head:Part->GetAttachChildren())
                    if(Head && Head->ComponentHasTag(FaceTag) && Head->GetNumChildrenComponents()>0)
                        AnimateFace(Head,Head->GetChildComponent(0),Rest,Item,InspectTime,Shake);
                    else if(Head && (Head->ComponentHasTag(MantleTag[0]) || Head->ComponentHasTag(MantleTag[1])))
                        Head->SetRelativeTransform(VMSpecies::MantlePose(Item,Head->ComponentHasTag(MantleTag[1])?1:0,
                            InspectTime,Shake));
            }
            else if(Part && Marks && Part->ComponentHasTag(RankTag))
            {
                // Show the exact first-person bracer at inspection size next
                // to the operator, with the chosen rank already fitted.
                // The camera sits to the left of the inspection panel.
                // Present the enamel and rank socket, away from the open cuff.
                const double U=Unit*7.45;
                const double Bias=FMath::RadiansToDegrees(FMath::Atan2(Unit*(VMCacheLayout::PreviewX+118),22.));
                const R Angle(11,93+Bias,23+Wave*10);
                const V At(22,Unit*(VMCacheLayout::PreviewX+118),-Unit*(VMCacheLayout::PreviewY-2));
                const FTransform Sleeve(Angle,At-Angle.Vector()*(U*15.),V(U));
                Part->SetRelativeTransform(Sleeve.GetRelativeTransform(Stand->GetRelativeTransform()));
            }
            else if(Part && Part->ComponentHasTag(MysteryTag))
            {
                // Keep the glyph in front of the rotating geometry but
                // behind the HUD. Project it at the chest or case centre.
                const double U=Unit*12./22.;
                const FTransform Mark(R::ZeroRotator,V(12,U*347,U*(Category==UnknownPilot?210.:150.)),V(U));
                Part->SetRelativeTransform(Mark.GetRelativeTransform(Stand->GetRelativeTransform()));
            }
            else if(Part && Part->ComponentHasTag(StudioTag))
            {
                Part->SetVisibility(!Loot);
                if(Loot) continue;
                const double U=Unit*2.5;
                const FTransform Stage(R::ZeroRotator,V(55,U*347,U*160.5),V(U));
                Part->SetRelativeTransform(Stage.GetRelativeTransform(Stand->GetRelativeTransform()));
            }
        }
    }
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
    const int32 Marks=VMSpecies::PathKey(Kit.Path,Kit.Rank);
    if(LastOp!=Kit.Op || LastCoat!=Kit.Coat || LastInsignia!=Marks)
    {
        LastInsignia=Marks;
        LastOp=Kit.Op;
        LastCoat=Kit.Coat;
        const uint32 Paint=LastCoat?VM::Paint[LastCoat]:VMSpecies::Palette[LastOp].Armor;
        FVMesh Shell,Head,Face,Thigh,Shin,Boot,Upper,Lower,Mantle[2];
        VMSpecies::Build({Shell,Head,Face,Thigh,Shin,Boot,Upper,Lower,Mantle},LastOp,Paint,Marks);
        Set(Torso,Shell);
        Set(Helmet,Head);
        Set(Eyes,Face,Helmet.Get());
        for(int32 J=0;J<2;++J)
        {
            auto& Limb=Side[J];
            FVMesh Glove;
            VMArmory::GripModel(Glove,J==0,Paint,LastOp);
            Set(Limb.Mantle,Mantle[J],Torso.Get());
            Set(Limb.Thigh,Thigh); Set(Limb.Shin,Shin); Set(Limb.Boot,Boot);
            Set(Limb.Upper,Upper); Set(Limb.Lower,Lower); Set(Limb.Glove,Glove);
        }
    }
    const int32 TacticalIndex=Kit.Alt?VMTactics::Visual(Kit.Op):Kit.Op;
    if(LastTactical!=TacticalIndex)
    {
        LastTactical=TacticalIndex;
        FVMesh Insignia;
        VMArmory::AbilityModel(Insignia,LastTactical,true);
        Set(Bracer,Insignia);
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
    const auto& Form=VMSpecies::Proportions[LastOp];
    const bool Hover=VMSpecies::Hovers(LastOp);
    const double H=89.+Form.Hip*(1.-.72*Stance)-29.*Stance-(Hover?0.:3.8*Pace*FMath::Abs(Lift));
    const R View=Pilot->GetBaseAimRotation();
    const double Pitch=FMath::Clamp(FRotator::NormalizeAxis(View.Pitch),-84.,84.);
    const double Yaw=FRotator::NormalizeAxis(View.Yaw-Pilot->GetActorRotation().Yaw);
    const V Camera=Pilot->GetActorTransform().InverseTransformPosition(Pilot->Origin());
    const double ShoulderWeight=FMath::SmoothStep(0.,1.,double(Aim))*(1.-Fall);

    // Meet the sight with the cheek. The shooting eye stays on the camera
    // line across body sizes and the knees take the change in stance.
    const V FreeHips(-4.*Stance-12.*Fall,1.85*Lift*Pace,FootZ+FMath::Lerp(H,22.,double(Fall)));
    const V Hips=FMath::Lerp(FreeHips,Camera+V(-10,-4,-68.+9.*Stance),ShoulderWeight);
    const double Hinge=FMath::Max(0.,Pitch-24.)*.38+FMath::Min(0.,Pitch+24.)*.54;
    const R Lean((Hinge*(1.-Fall)-11.*Stance-7.*Pace)*(1.-.62*ShoulderWeight)-8.*Fall,0,3.*Pace*Lift);
    Torso->SetRelativeLocationAndRotation(Hips,Lean);
    const V RestHead=Hips+Lean.RotateVector(V(2.1,0,Form.HeadZ-5.));
    const V Head=FMath::Lerp(RestHead,Camera+R(Pitch,Yaw,0).RotateVector(V(-5,-7,-2)),ShoulderWeight);
    const auto* PC=Pilot->GetWorld()->GetFirstPlayerController();
    const auto* Viewer=PC?Cast<AVMPilot>(PC->GetPawn()):nullptr;
    const float Motion=FMath::Clamp(Viewer?Viewer->Shake:1.f,0.f,1.f);
    const float Idle=Motion*(1-Aim)*(1-Fall)*(1-Pace);
    const FTransform Neck(R(Pitch*.71-28.*Fall,Yaw*ShoulderWeight,Lean.Roll+7.*Aim),Head,V(Form.HeadSize/1.07));
    AnimateFace(Helmet.Get(),Eyes.Get(),Neck,LastOp,Pilot->GetWorld()->GetTimeSeconds(),Idle);

    // Bring the stock to the shoulder and rotate the held weapon around the
    // eye instead of pitching the entire body. No camera scale is applied here.
    const float Interval=VMMelee::Stats[Kit.Blade].Interval;
    const double Wave=VMArmory::AnimateProgress(Pilot->Swing>0?1.f-Pilot->Swing/Interval:0.f,SwingClock,Dt,Interval);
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
    const double Recoil=Impulse*(1.-Impulse)*Aim*(.55+.6*Kit.Arm().Recoil);
    const double Strike=FMath::Sin(UE_DOUBLE_PI*Wave);
    const double Low=Sprint*.82+Fall*.88;
    const R Carry=R(Pitch-16.*Low-18.*Strike+1.7*Recoil,-4.*(1.-Aim)-12.*Low,
        10.*Sprint-22.*Strike)+Pose.Rotation*.5;
    const R Orientation=Carry+(R(Pitch,Yaw,0)-Carry).GetNormalized()*ShoulderWeight;
    const V Offset=V(24.5-1.1*Recoil,8.*(1.-Aim)+4.*Aim+7.*Strike,
        -12.4*(1.-Aim)-6.*Low-14.*Strike)+Pose.Offset*.6;
    V Origin=Head+Orientation.RotateVector(Offset);
    // Give the stock clearance from the vest when looking down. Adjust the
    // entire assembly so the magazine and both hands retain their sockets.
    const V Stock=Origin+Orientation.RotateVector(V(-23,0,-11));
    const V Forward=Lean.Vector();
    Origin+=Forward*FMath::Max(0.,14.-((Stock-Hips)|Forward));
    const double Width=VMSpecies::Width(LastOp);
    const V Shoulders[]={Hips+Lean.RotateVector(V(1.4,-22*Width,48.5)),Hips+Lean.RotateVector(V(1.4,22*Width,48.5))};
    const V SupportWrist=Origin+Orientation.RotateVector(Pose.Support.TransformPosition(Cuff[0]));
    const V Reach=SupportWrist-Shoulders[0];
    Origin+=Reach.GetClampedToMaxSize(64.)-Reach;
    // The same sight plane and eye relief as FVMGun::Animate. At full
    // aim the receiver follows the actual view ray. Stock clearance and
    // support-arm reach may adjust the carry pose, never the sight line.
    const double EyeRelief=(Kit.Arm().Family==2?26.7:24.7)-1.55*Recoil;
    Origin=FMath::Lerp(Origin,Camera+Orientation.Vector()*EyeRelief,ShoulderWeight);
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
        Ability=VMArmory::SampleAbility(UsingSkill?LastTactical:LastPower,UsingSkill,Phase,Motion);
    }
    Payload->SetVisibility(!UsingSkill && Ability.Scale>0);
    Bracer->SetVisibility(UsingSkill && Ability.Scale>0);

    for(int J=0;J<2;++J)
    {
        auto& Limb=Side[J];
        const double S=J==0?-1.:1.;
        Limb.Mantle->SetRelativeTransform(VMSpecies::MantlePose(LastOp,J,Pilot->GetWorld()->GetTimeSeconds(),
            Motion,Pace,FMath::Max(Stance*.68f,Fall)));
        if(!Hover)
        {
            V Hip=Hips+V(0,S*11*Width,0);
            double Height=FMath::Max(0.,S*Lift)*Pace*16.;
            V Ankle(2.+6.*Stance,S*(12.7*Width+3.*Stance),FootZ+11.7+Height);
            Ankle+=Velocity.GetSafeNormal2D()*(25.*S*Pace*FMath::Cos(Gait));
            if(Airborne) Ankle+=V(-S*12,0,9+7*S);
            Ankle=FMath::Lerp(Ankle,V(46.+8.*S,S*17.,FootZ+10.),double(Fall));
            V Knee=Joint(Hip,Ankle,V(1,S*.18,.01),41+Form.Hip*.48);
            Link(Limb.Thigh.Get(),Hip,Knee,40,true);
            Link(Limb.Shin.Get(),Knee,Ankle,40,true);
            Limb.Boot->SetRelativeLocationAndRotation(Ankle,R(-Height*.46+Fall*61,S*7.5,0));
        }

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
