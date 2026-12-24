#include "VMGame.h"
#include "VMEcho.h"
#include "VMEchoArt.h"
#include "VMesh.h"
#include "VMInk.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Materials/MaterialInterface.h"

namespace VMScenery
{
using V = FVector;
using R = FRotator;
constexpr uint32 Carbon = 0x202936, Edge = 0x8699A8, Chalk = 0xE3E0D1, Steel = 0x48596B;
constexpr uint32 Dark = 0x0B1220, Stripe = 0xFBAA45, White = 0xFFDBFAFF;
constexpr uint32 Zenith[] = {0x08152f,0x116c96,0x090626,0x7c2640,0x0d2154,0x181132,0x251038,0x14082b,0x482343,0x692d35,0x091849};
constexpr uint32 Horizon[] = {0x577ab2,0xffe69d,0x8062bf,0xff984b,0x61f4de,0xcd4650,0xf58a9c,0xe644ba,0xffbc48,0xffc15d,0x6fc5f8};
constexpr uint32 Sunlight[] = {0xFFF3DE,0xFFF0DB,0xFEEDFF,0xFFDCB9,0xFFEDE2,0xFFE4D4,0xFFDFE4,0xffddff,0xffe5bc,0xffe6c3,0xe3f4ff};
static_assert(UE_ARRAY_COUNT(Sunlight)==VMTravel::Count+1 && UE_ARRAY_COUNT(Zenith)==UE_ARRAY_COUNT(Sunlight) &&
    UE_ARRAY_COUNT(Horizon)==UE_ARRAY_COUNT(Sunlight));

FLinearColor Color(uint32 C)
{
    return FLinearColor::FromSRGBColor(FColor(uint8(C>>16),uint8(C>>8),uint8(C),255));
}

template<class T>
T* Part(AActor* Parent)
{
    T* Component = NewObject<T>(Parent);
    Component->SetupAttachment(Parent->GetRootComponent());
    Component->SetMobility(EComponentMobility::Movable);
    return Component;
}

// A continuous gradient with a narrow band of atmospheric scattering at the
// horizon. Foreground planets and stars have their own geometry inside it.
void Vault(AActor* Parent,int I)
{
    auto* Mesh = Part<UProceduralMeshComponent>(Parent);
    Mesh->SetCastShadow(false);
    Mesh->SetCanEverAffectNavigation(false);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetGenerateOverlapEvents(false);
    Mesh->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Surface/M_Vault.M_Vault")));
    constexpr int Slices=96, Rows=52;
    TArray<FVector> Vertices,Normals;
    TArray<FLinearColor> Colors;
    TArray<int32> Indices;
    const FLinearColor Top = Color(Zenith[I]), Rim = Color(Horizon[I]);
    const V Light=V(-.735,.785,.59).GetSafeNormal();
    const FLinearColor Glow=Color(Sunlight[I]);
    for(int J=0;J<=Rows;++J)
    {
        const double Pitch=UE_DOUBLE_PI*(double(J)/Rows-.5);
        for(int K=0;K<Slices;++K)
        {
            const double Yaw=UE_DOUBLE_TWO_PI*K/Slices;
            const V D(FMath::Cos(Pitch)*FMath::Cos(Yaw),FMath::Cos(Pitch)*FMath::Sin(Yaw),FMath::Sin(Pitch));
            Vertices.Add(D*30000.);
            Normals.Add(-D);
            float Band=FMath::Exp(-float(FMath::Abs(D.Z))*(I==1||I==3?3.6f:6.7f));
            FLinearColor Shade=Top+(Rim-Top)*Band;
            Shade *= 1.f + .21f * float(D.Y-D.X);
            if(I==1 || I==3)
            {
                float Separation=FMath::Max(0.f,1.f-float(D|Light));
                Shade+=Glow*(.45f*FMath::Exp(-Separation*9.f)+1.1f*FMath::Exp(-Separation*65.f));
            }
            // Fold of the polar curtain. Both bands meet seamlessly at the
            // longitude cut and fade before the zenith.
            if(I==4 && D.Z>.05 && D.Z<.91)
            {
                const float Bend=.43f+.10f*FMath::Sin(Yaw*3)+.044f*FMath::Sin(Yaw*7+.3);
                const float H=float(D.Z)-Bend;
                const float Curtain=FMath::Exp(-FMath::Abs(H)*(H>0?11.f:49.f));
                const float Ribbon=.65f+.35f*FMath::Sin(Yaw*15.0+.49);
                Shade+=FLinearColor(.014f,.86f,.54f)*Curtain*Ribbon;
                Shade+=FLinearColor(.22f,.038f,.48f)*FMath::Exp(-FMath::Abs(H-.12f)*20.f);
            }
            if(I==7 && D.Z>0)
            {
                // The fault flares to violet near the center of each split.
                const float Vary=.38f+.18f*FMath::Sin(2*Yaw)+.066f*FMath::Sin(5*Yaw);
                const float Cut=FMath::Abs(float(D.Z)-Vary);
                const float Fringe=FMath::Max(0.f,1.f-Cut*5.f);
                Shade+=FLinearColor(.17f,.029f,.54f)*Fringe*Fringe;
                Shade+=FLinearColor(.88f,.11f,.43f)*FMath::Exp(-Cut*42.f);
            }
            if((I==8 || I==9) && D.Z>0)
            {
                // Sulfur rolls over the caldera, amber haze blankets Titan.
                const float H=float(D.Z);
                const float Depth=I==8?12.f:26.f;
                const float Wave=FMath::Sin(H*Depth+FMath::Sin(Yaw*3)+.74f*FMath::Sin(Yaw*5+.8f));
                const float Amount=I==8?.31f:.58f;
                Shade+=Rim*((1.f-H)*Amount*(1.f+.26f*Wave));
                const float Separate=FMath::Max(0.f,1.f-float(D|Light));
                Shade+=Glow*(.25f*FMath::Exp(-Separate*8.f)+.92f*FMath::Exp(-Separate*82.f));
            }
            if(I==10 && D.Z>0)
            {
                // The cloud bands spiral toward a clear eye over the field.
                const float H=float(D.Z);
                const float Arm=FMath::Sin(3.f*Yaw-H*18.f+.37f*FMath::Sin(7.f*Yaw));
                const float Billow=FMath::Clamp(1.f-(H-.48f)*(H-.48f)*4.f,0.f,1.f);
                Shade+=FLinearColor(.075f,.24f,.61f)*Billow*(.57f+.42f*Arm);
                Shade+=FLinearColor(.12f,.56f,.89f)*FMath::Exp(-30.f*FMath::Abs(.17f*Arm+H-.66f));
            }
            Shade.A=1;
            Colors.Add(Shade);
            if(J==Rows) continue;
            int32 A=J*Slices+K, B=J*Slices+(K+1)%Slices;
            if(J>0) Indices.Append({A,B,A+Slices});
            if(J<Rows-1) Indices.Append({A+Slices,B,B+Slices});
        }
    }
    Mesh->RegisterComponent();
    Mesh->CreateMeshSection_LinearColor(0,Vertices,Indices,Normals,{},Colors,{},false,false);
}

void Spill(AActor* Parent,V P,uint32 Tint,float Radius)
{
    auto* Glow=Part<UPointLightComponent>(Parent);
    Glow->SetRelativeLocation(P);
    Glow->SetCastShadows(false);
    Glow->SetUseInverseSquaredFalloff(false);
    Glow->SetLightFalloffExponent(3.2f);
    Glow->SetAttenuationRadius(Radius);
    Glow->SetLightColor(Color(Tint));
    Glow->SetIntensity(4.7f);
    Glow->RegisterComponent();
}
}

void AVMState::Light()
{
    using namespace VMScenery;
    if(!Lighting.IsValid()) return;
    AActor* Parent=Lighting.Get();
    const int Id=FMath::Clamp(Run.Destination()+1,0,VMTravel::Count);
    Vault(Parent,Id);
    auto* Key=Part<UDirectionalLightComponent>(Parent);
    Key->SetForwardShadingPriority(2);
    Key->SetRelativeRotation(R(-39,-47,0));
    Key->SetIntensity(Id==1?4.4f:3.7f);
    Key->SetLightColor(Color(Sunlight[Id]));
    Key->SetCastShadows(true);
    Key->SetLightSourceAngle(1.75f);
    Key->SetDynamicShadowDistanceMovableLight(7200);
    Key->SetDynamicShadowCascades(3);
    if(Id==0) Key->SetShadowAmount(.58f);
    Key->SetAtmosphereSunLight(false);
    Key->RegisterComponent();
    auto* Fill=Part<UDirectionalLightComponent>(Parent);
    Fill->SetForwardShadingPriority(1);
    Fill->SetRelativeRotation(R(-26,137,0));
    Fill->SetLightColor(Color(Id==7?0xbcb2ff:Id==8?0xffcf9b:Id==9?0xadede1:Id==10?0xbac8ff:0xA4D3FF));
    Fill->SetCastShadows(false);
    Fill->SetIntensity(1.56f);
    Fill->SetAtmosphereSunLight(false);
    Fill->RegisterComponent();
    auto* Mist=Part<UExponentialHeightFogComponent>(Parent);
    Mist->SetFogInscatteringColor(Color(Horizon[Id]));
    Mist->SetStartDistance(Id==0?4500:Id==9?2420:3150);
    Mist->SetFogCutoffDistance(16700);
    Mist->SetFogMaxOpacity(Id==9?.47f:Id==1 || Id==3 || Id==8 || Id==10?.34f:Id==0?.14f:.22f);
    Mist->SetFogDensity(Id==9?.044f:.029f);
    Mist->SetFogHeightFalloff(.094f);
    Mist->SetVolumetricFog(false);
    Mist->RegisterComponent();
    auto* Lens=Part<UPostProcessComponent>(Parent);
    Lens->bUnbound=true;
    Lens->bEnabled=true;
    auto& S=Lens->Settings;
    S.bOverride_AutoExposureMethod=true;
    S.AutoExposureMethod=AEM_Manual;
    S.bOverride_AutoExposureApplyPhysicalCameraExposure=true;
    S.AutoExposureApplyPhysicalCameraExposure=false;
    S.bOverride_AutoExposureBias=true;
    S.AutoExposureBias=.04f;
    S.bOverride_BloomIntensity=true;
    S.BloomIntensity=.34f;
    S.bOverride_BloomThreshold=true;
    S.BloomThreshold=.92f;
    S.bOverride_LensFlareIntensity=true;
    S.LensFlareIntensity=0;
    S.bOverride_VignetteIntensity=true;
    S.VignetteIntensity=.26f;
    S.bOverride_MotionBlurAmount=true;
    S.MotionBlurAmount=0;
    Lens->RegisterComponent();
}

namespace VMScenery
{
V Z(double Height) {return {0,0,Height};}
V Dial(double Radians) {return {0,FMath::Cos(Radians),FMath::Sin(Radians)};}

void Arc(FVMesh& M,V Center,float Radius,float Width,uint32 Tint,R Rotation=R::ZeroRotator,
         double First=0,double Last=360,int Count=36)
{
    const FQuat Q=Rotation.Quaternion();
    auto At=[&](int J)
    {
        return Center+Q.RotateVector(Dial((First+(Last-First)*J/Count)*UE_DOUBLE_PI/180.)*Radius);
    };
    V A=At(0);
    for(int J=1;J<=Count;++J)
    {
        V B=At(J);
        M.Tube(A,B,Width,Width,Tint,6);
        A=B;
    }
}

void Stand(FVMesh& M,float Radius,uint32 Tint)
{
    M.Tube(Z(.9),Z(8),Radius,Radius*.95f,Carbon,12);
    M.Tube(Z(8),Z(11),Radius*.95f,Radius*.95f,Tint,12);
    M.Tube(Z(11),Z(17),Radius*.93f,Radius*.84f,Steel,12);
    M.Tube(Z(17),Z(20),Radius*.78f,Radius*.78f,Dark,12);
    for(int J=0;J<12;++J)
    {
        V P=R(0,J*30,0).RotateVector(V(Radius*.8,0,11));
        M.Box(P,V(Radius*.34,12,19),J%3==0?Chalk:Steel,R(0,J*30,0));
    }
}

void Terminal(FVMesh& M,int Id,uint32 Tint)
{
    Stand(M,65,Tint);
    M.Box(Z(55),V(47,70,83),Steel);
    M.Box({-25,0,57},{8,49,63},Dark);
    for(int J=0;J<6;++J)
        M.Box({-30,0,37+6.*J},{3,36,2},J==4?Tint:Steel);
    for(int S : {-1,1})
    {
        M.Tube({0,48.*S,14},{0,60.*S,91},13,8,Carbon,8);
        M.Box({0,60.*S,95},{48,21,19},Edge);
        M.Box({0,42.*S,63},{54,19,63},Chalk);
        M.Box({-28,42.*S,62},{5,9,41},Carbon);
        M.Box({-31,42.*S,56},{2,5,22},Tint);
    }
    M.Box({-3,0,94},{70,128,13},Carbon);
    M.Box({-4,0,100},{72,131,4},Edge);
    M.Box({-40,0,96},{3,84,4},Tint);
    M.Box({-30,0,106},{27,67,6},Dark,R(16,0,0));
    for(int K=0;K<4;++K) for(int J=0;J<8;++J)
        M.Box({-39+4.8*K,-25+7.*J,106.9+1.36*K},{3.3,5.4,1.55},K==3||J==7?Tint:Steel,R(16,0,0));

    const bool WeaponRack = Id==1;
    if(WeaponRack)
    {
        // Suspended carbine on a two-prong calibration bench.
        for(int S : {-1,1})
        {
            M.Box({9,44.*S,119},{13,9,36},Carbon);
            M.Box({7,44.*S,136},{19,10,7},Tint);
        }
        M.Box({6,-28,158},{16,74,24},Carbon);
        M.Box({6,-57,154},{19,31,32},Steel);
        M.Box({6,-12,162},{18,47,22},Chalk);
        M.Box({6,5,144},{13,13,30},Steel,R(0,0,-16));
        M.Box({6,-20,143},{11,10,25},Dark,R(0,0,14));
        M.Box({6,-7,177},{10,24,9},Dark);
        M.Box({6,-7,182},{11,14,3},Tint);
        M.Tube({6,8,158},{6,69,158},7,7,Steel,10);
        M.Tube({6,51,158},{6,71,158},9,9,Carbon,10);
        for(int J=0;J<6;++J)
            M.Box({6,15+5.*J,158},{18,3.4,20},J==5?Tint:Carbon);
        M.Box({-3.8,-9,162},{2,23,8},Dark);
        M.Box({-5,-9,162},{1,18,4},Tint);
        return;
    }
    bool Tall=Id==0||Id==2;
    const V Center(14,0,Tall?164:149);
    M.Box(Center,V(26,Tall?100:132,Tall?128:101),Carbon);
    M.Box(Center+V(-13,0,0),V(6,Tall?87:118,Tall?111:87),Steel);
    M.Box(Center+V(-16,0,0),V(3,Tall?79:109,Tall?101:78),Dark);
    for(int S : {-1,1})
    {
        M.Box(Center+V(0,S*(Tall?49.:65.),0),V(31,11,Tall?122:97),Chalk);
        M.Box(Center+V(-16,S*(Tall?49.:65.),0),V(5,8,62),Tint);
    }
    const V Panel=Center+V(-19,0,0);
    if(Id==0)
    {
        Arc(M,Panel,32,1.6,Tint);
        M.Oval(Panel+Z(8),V(4,14,16),Edge);
        M.Box(Panel+V(-4,0,9),V(2,25,8),Tint);
        M.Tube(Panel-Z(22),Panel-Z(11),21,12,Steel,12);
        M.Box(Panel+V(-1,0,-40),V(2,42,3),Tint);
    }
    else if(Id==2)
    {
        for(int J=-1;J<=1;++J) for(int S : {-1,1})
            M.Tube(Panel+Z(19*J+6),Panel+V(0,S*24.,19.*J-9),4.55,4.55,J==1?White:Tint,6);
        for(int S : {-1,1})
        {
            M.Tube({13,62.*S,98},{13,62.*S,196},9,9,Steel,10);
            for(int J=0;J<4;++J)
                M.Tube({13,62.*S,116+19.*J},{13,62.*S,127+19.*J},10,10,Tint,10);
        }
    }
    else if(Id==4)
    {
        for(int J=0;J<10;++J)
        {
            double H=13+(J*29)%42;
            M.Box(Panel+V(0,-40+9.*J,-25+H*.5),V(3,6,H),J%3?Edge:Tint);
        }
        M.Box(Panel-Z(30),V(3,93,2),Tint);
    }
    else
    {
        for(int J=-1;J<=1;++J)
        {
            V A=Panel+Z(J*20);
            M.Box(A,V(3,87,3),Edge);
            M.Box(A+V(-3,J==0?25.:-24.-J*8,0),V(5,10,13),Tint);
        }
    }
}

void Launch(FVMesh& M,uint32 Tint)
{
    Stand(M,115,Tint);
    M.Tube(Z(20),Z(76),55,77,Steel,12);
    M.Tube(Z(76),Z(82),78,78,Tint,12);
    M.Tube(Z(82),Z(95),80,94,Carbon,12);
    M.Tube(Z(95),Z(101),85,85,Chalk,12);
    M.Tube(Z(101),Z(106),71,71,Dark,32);
    for(int J=0;J<12;++J)
    {
        const R Spin(0,J*30,0);
        V P=Spin.RotateVector(V(1,0,0));
        M.Tube(P*83+Z(17),P*72+Z(75),12,8,Carbon,8);
        M.Tube(P*91+Z(29),P*82+Z(68),4,4,J%3?Edge:Tint,6);
        M.Box(P*83+Z(103),V(14,29,9),Steel,Spin);
    }
    for(int J=0;J<4;++J) Arc(M,Z(107),28+11*J,1.83,J==1?White:Tint,R(90,0,0));
    const V P=Z(202);
    for(int J=0;J<7;++J) Arc(M,P,64,1.09,Tint,R(0,J*(180./7.),-18));
    for(int J=-2;J<=2;++J)
    {
        double Elevation=J*UE_DOUBLE_PI/6;
        Arc(M,P+Z(64*FMath::Sin(Elevation)),64*FMath::Cos(Elevation),1.17,Tint,R(90,0,0));
    }
    Arc(M,P,89,1.96,White,R(67,26,0));
    Arc(M,P,113,1.39,Tint,R(64,167,0));
    for(int J=0;J<5;++J)
    {
        V Spot=P+R(67,26,0).RotateVector(Dial(J*1.238)*89);
        double Radius=J==1?10:6;
        M.Oval(Spot,V(Radius),J==1?Tint:White);
    }
    M.Tube(P-Z(33),P,0,23,White,6);
    M.Tube(P,P+Z(33),23,0,Tint,6);
    for(int S:{-1,1})
    {
        V A(23,113.*S,0);
        M.Tube(A+Z(6),A+Z(137),21,16,Carbon,8);
        M.Tube(A+Z(125),A+V(0,12.*S,222),17,9,Chalk,8);
        M.Box(A+V(-15,0,81),V(7,12,87),Tint);
        M.Oval(A+V(0,12.*S,222),V(9),Tint);
    }
}

void Portal(FVMesh& M,uint32 Tint,int Route)
{
    const V P=Z(139);
    Stand(M,92,Tint);
    Arc(M,P,132,10,Carbon);
    Arc(M,P,120,6,Steel);
    Arc(M,P,112,3.5,Tint);
    Arc(M,P,107,1.34,White);
    Arc(M,P,97,1.5,Tint);
    for(int J=0;J<12;++J)
    {
        const double Theta=J*30.;
        Arc(M,P,135,13,J%3==0?Chalk:Steel,R::ZeroRotator,Theta+3,Theta+27,5);
        Arc(M,P+V(-12,0,0),135,3.4,Tint,R::ZeroRotator,Theta+4,Theta+26,5);
        const V D=Dial(Theta*UE_DOUBLE_PI/180.);
        M.Tube(P+D*107,P+D*117,2.54,2.54,Tint,6);
    }
    for(int J=0;J<4;++J)
        Arc(M,P,82-6*J,1.7,Tint,R::ZeroRotator,J*90,J*90+65,10);
    for(int S : {-1,1})
    {
        M.Tube({0,S*124.,0},{0,S*144.,138},24,14,Carbon,6);
        M.Tube({-19,S*124.,17},{-11,S*144.,131},6,4,Tint,6);
        M.Oval({0,S*144.,138},{19,21,26},Steel);
        M.Oval({-15,S*144.,138},{7,9,11},Tint);
        if(Route==5)
            for(int J=-1;J<=1;++J)
                M.Tube(P+Z(J*21+9),P+V(0,S*23.,J*21.-6),3.4,3.4,J==1?White:Tint,6);
    }
    if(Route!=5)
    {
        M.Tube(P-Z(43),P-Z(8),4,4,White,6);
        for(int J=-1;J<=1;++J)
        {
            const V Node=P+V(0,37.*J,31.-13.*FMath::Abs(J));
            const uint32 C=VM::PathColors[J+1]|0xFF000000u;
            M.Tube(P-Z(8),Node,3.5,3.5,White,6);
            M.Oval(Node,{13,13,13},C);
            M.Oval(Node-V(8,0,0),{7,6,6},White);
        }
    }
    FRandomStream Dust(3023+Route);
    for(int J=0;J<65;++J)
    {
        V Q=P+Dial(Dust.FRandRange(0,UE_TWO_PI))*Dust.FRandRange(41,102);
        Q.X=Dust.FRandRange(-16,16);
        M.Tube(Q,Q+Z(Dust.FRandRange(1.8,6)),1.33,.5,J%4?Tint:White,5);
    }
}

void CacheBox(FVMesh& M,uint32 Tint)
{
    Stand(M,93,Tint);
    M.Box(Z(51),V(88,133,63),Carbon);
    M.Box(Z(79),V(94,144,10),Tint);
    M.Box(Z(94),V(98,146,23),Stripe);
    M.Box(Z(106),V(78,141,9),Steel);
    for(int S : {-1,1})
    {
        M.Box({0,65.*S,60},{102,17,95},Steel);
        M.Box({0,65.*S,94},{106,19,24},Chalk);
        M.Box({0,46.*S,52},{96,12,59},Edge);
        M.Box({0,46.*S,89},{106,14,45},Dark);
        M.Box({-54,46.*S,88},{5,9,24},Tint);
        M.Box({0,28.*S,55},{91,16,27},Stripe);
        M.Box({0,28.*S,111},{55,16,7},Tint);
    }
    M.Box({-48,0,73},{10,43,42},Dark);
    M.Box({-54,0,73},{4,21,21},Tint,R(0,0,45));
    M.Box({-57,0,73},{3,10,10},Carbon,R(0,0,45));
    Arc(M,Z(163),32,2,Tint,R(0,0,45),0,360,4);
    M.Tube(Z(148),Z(163),0,12,White,5);
    M.Tube(Z(163),Z(178),12,0,Tint,5);
}

}

void AVMState::RefreshProps()
{
    using namespace VMScenery;
    if(!Props.IsValid()) return;
    for(int I=0;I<Level.Stations.Num();++I)
    {
        const V Point=Level.Stations[I];
        const R Face=(Point-Level.Start).Rotation();
        FVMesh Model;
        uint32 Tint=0;
        if(Run.Stage==VM::Base)
        {
            Tint=VM::StationColors[I]|0xFF000000u;
            if(I==3) VMScenery::Launch(Model,Tint);
            else Terminal(Model,I,Tint);
        }
        else if(Run.Stage==VM::Reward && I==0)
        {
            Tint=VM::Gold|0xFF000000u;
            CacheBox(Model,Tint);
        }
        else if(Run.Stage==VM::Gate && Run.Cache() && I==0)
        {
            Tint=VM::Mint|0xFF000000u;
            Terminal(Model,2,Tint);
        }
        else if(Run.Stage==VM::Gate && I==1 && VMEcho::Site(Run))
        {
            const R Facing(0,Face.Yaw,0);
            Tint=VMEchoArt::Shrine(*this,Props->GetRootComponent(),Point,Facing);
            Spill(Props.Get(),Point+Facing.RotateVector(V(-64,0,135)),Tint,355.f);
            continue;
        }
        else if(Run.Stage==VM::Gate && I==2)
        {
            const int Route=Run.Path(1);
            Tint=(Route==5?VM::Gold:VM::Ice)|0xFF000000u;
            Portal(Model,Tint,Route);
        }
        else continue;
        // The smallest keycaps and indicator slots are only 1.5 cm thick.
        // A fine line preserves those gaps while picking out the housing.
        FVMInk::Finish(Model,.42);
        auto* Component=Model.Attach(Props->GetRootComponent());
        Component->SetRelativeLocationAndRotation(Point,Face);
        Spill(Props.Get(),Point+Face.RotateVector(V(-73,0,83)),Tint,Run.Stage==VM::Base?258.f:323.f);
    }
}
