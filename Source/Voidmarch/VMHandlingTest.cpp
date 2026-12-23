#include "VMGame.h"
#if !UE_BUILD_SHIPPING
#include "VMHandling.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "SceneView.h"

namespace
{
// Project the rendered world-space rings through Unreal's actual unconstrained
// camera projection. The view matrix maps forward/right/up to depth/X/Y.
double RingError(FMinimalViewInfo View,const FVMGun& Gun,int32 Width)
{
    FSceneViewProjectionData Projection;
    const FIntRect Rect(0,0,Width,1080);
    Projection.SetViewRectangle(Rect);
    FMinimalViewInfo::CalculateProjectionMatrixGivenViewRectangle(View,
        View.AspectRatioAxisConstraint.Get(AspectRatio_MaintainXFOV),Rect,Projection);
    double Error=0,Previous=0;
    for(const auto& Ring:{Gun.Sight(),Gun.SightFront()})
    {
        const auto Visible=View.TransformWorldToFirstPerson(Ring,false);
        const auto Local=View.Rotation.UnrotateVector(Visible-View.Location);
        if(Local.X<=GNearClippingPlane || Local.X<=Previous) return BIG_NUMBER;
        Previous=Local.X;
        const FVector4 Clip=Projection.ProjectionMatrix.TransformFVector4(FVector4(Local.Y,Local.Z,Local.X,1));
        const FVector2D PixelOffset(Width*.5*Clip.X/Clip.W,540.*Clip.Y/Clip.W);
        if(PixelOffset.ContainsNaN()) return BIG_NUMBER;
        Error=FMath::Max(Error,PixelOffset.Size());
    }
    return Error;
}

bool Cadence(float Period,int32 Rate)
{
    float Remaining=0;
    int32 Count=0;
    for(int32 Frame=0;Frame<Rate*3;Frame++)
    {
        if(Remaining<=0)
        {
            Remaining=VMHandling::AfterShot(Remaining,Period,Count!=0);
            ++Count;
        }
        Remaining-=1.f/Rate;
    }
    // There is no input at t=3 s. The last opportunity is 3 - 1/Rate.
    const int32 Expected=1+FMath::FloorToInt((3.f-1.f/Rate+.00001f)/Period);
    return FMath::Abs(Count*Period-(3.f+Remaining))<.0001f && Count==Expected;
}
}

// Dedicated -VMVerify -VMHandlingTest session. This intentionally mutates a
// disposable encounter and exits instead of advancing the campaign fixture.
bool VMHandlingTest(AVMState* S,AVMPilot* P)
{
    if(S->Foes.IsEmpty() || S->Puppets.IsEmpty() || !S->Puppets[0].Actor.IsValid()) return false;
    int32 Cases=0,CloseHits=0,Blocked=0;
    double MaxError=0,MaxDepth=0;
    bool Passed=true;
    P->Sens=.1f;
    P->Shake=1;
    for(int32 Family=0;Family<UE_ARRAY_COUNT(VMHandling::Sights);++Family)
    {
        P->Kit.Gun=Family;
        if(P->Kit.Arm().Family!=Family) return false;
        P->Weapon.Build(P->Eye,Family,P->Kit.Blade,P->Kit.Power);
        const auto& Sight=VMHandling::Sights[Family];
        for(int32 Rate:{30,60,120})
        for(float FOV:{80.f,110.f})
        for(int32 Width:{1920,2560})
        {
            const float Dt=1.f/Rate;
            P->FOV=FOV;
            P->Aim=P->Recovery=P->PitchKick=P->Kick=P->Reload=P->Swing=0;
            P->WantsScope=false;
            P->WantsSprint=true;
            auto* Move=P->GetCharacterMovement();
            Move->Velocity=FVector(926,0,0);
            P->GetController()->SetControlRotation(FRotator::ZeroRotator);
            bool OK=Cadence(P->Kit.Period(),Rate);
            auto CheckDepth=[&](){
                FMinimalViewInfo View;
                P->Eye->GetCameraView(0,View);
                // A vertical face at capsule contact is 34 cm away. Include
                // the flash beyond the muzzle and measure the worst direction.
                const double Depth=FVector::Dist(View.TransformWorldToFirstPerson(P->Weapon.Muzzle(),false),View.Location)
                    +19.*View.FirstPersonScale;
                MaxDepth=FMath::Max(MaxDepth,Depth);
                OK&=Depth<34 && Depth>5;
            };
            for(int32 I=0;I<Rate/3;++I) P->View(Dt,0,0);
            CheckDepth();
            OK&=P->RunAlpha>.9f && !P->Weapon.SightVisible();
            P->WantsSprint=false;
            P->WantsScope=true;
            Move->Velocity=FVector(0,300,0);
            int32 Frames=0;
            while(P->Aim<1 && Frames<Rate)
            {
                P->View(Dt,90*Dt,-10*Dt);
                ++Frames;
                OK&=P->Weapon.SightVisible()==(P->Aim>=1);
                CheckDepth();
            }
            OK&=FMath::Abs(Frames*Dt-Sight.RaiseSeconds)<Dt+.0001f;
            P->LandingAge=0;
            P->LandingSpeed=P->Kick=1;
            P->Recovery=P->Kit.Arm().Recoil*.62f;
            const float InitialPitch=P->Recovery;
            for(int32 I=0;I<Rate/2;++I)
            {
                P->View(Dt,310*Dt,40*Dt);
                FMinimalViewInfo View;
                P->Eye->GetCameraView(0,View);
                const double Error=RingError(View,P->Weapon,Width);
                MaxError=FMath::Max(MaxError,Error);
                OK&=Error<.05 && P->Weapon.SightVisible() && FMath::IsNearlyEqual(View.FOV,Sight.TargetFOV,.001f);
                if(I+1==Rate/10)
                    OK&=FMath::Abs(P->PitchKick-InitialPitch*46.f/36.f*(FMath::Exp(-1.f)-FMath::Exp(-4.6f)))<.0001f;
                CheckDepth();
            }
            OK&=P->PitchKick<.02f;
            // Check obstruction with the same solids and trace used by Shoot.
            const FVector Origin=P->Origin(),Axis=P->Eye->GetForwardVector();
            const FVector BehindCover=S->Puppets[0].Model.WeakSpot()-Axis*400;
            P->Eye->SetWorldLocation(BehindCover);
            const double Side=Axis.X>=0?1.:-1.;
            const FVector Plane=BehindCover+FVector(35*Side,0,0),Size(1,200,200);
            S->Level.Solids.Add(FBox(Plane-Size,Plane+Size));
            const float Wall=S->Trace(P->Origin(),Axis,500);
            OK&=FMath::IsNearlyEqual(float(Wall*FMath::Abs(Axis.X)),34.f,.1f);
            P->Kit.Ammo=P->Kit.MaxAmmo();
            P->Stance(false,true);
            P->FireTimer=0;
            S->Foes[0].Shield=5000;
            P->Act(0,0,Axis);
            if(S->Foes[0].Shield==5000 && P->Kit.Ammo==P->Kit.MaxAmmo()-1) ++Blocked;
            else OK=false;
            S->Level.Solids.Pop();
            // Exercise the real camera trace, ammo and shield damage at 56 cm.
            Move->Velocity=FVector::ZeroVector;
            P->Eye->SetWorldLocation(S->Puppets[0].Model.WeakSpot()-Axis*56);
            const int32 Weak=P->Kit.WeakHits;
            S->Foes[0].Shield=5000;
            P->FireTimer=0;
            P->Act(0,0,Axis);
            if(P->Kit.WeakHits>Weak && S->Foes[0].Shield<5000 && P->Kit.Ammo==P->Kit.MaxAmmo()-2) ++CloseHits;
            else OK=false;
            P->Eye->SetWorldLocation(Origin);
            P->Act(1,0,Axis);
            OK&=P->Reload>0;
            for(int32 I=0;I<Rate*3;++I)
            {
                P->Drive(Dt);
                P->View(Dt,0,0);
                if(P->Reload>0 && P->Reload<P->Kit.ReloadTime()*.5f)
                    OK&=P->Aim==0 && !P->Weapon.SightVisible();
                CheckDepth();
            }
            OK&=P->Weapon.SightVisible() && P->Aim==1 && P->Reload==0 && P->Kit.Ammo==P->Kit.MaxAmmo();
            if(!OK)
            {
                UE_LOG(LogTemp,Error,TEXT("VM HANDLING FAIL family=%d hz=%d width=%d fov=%.0f raise=%d wall=%.2f cadence=%d"),
                    Family,Rate,Width,FOV,Frames,Wall,int32(Cadence(P->Kit.Period(),Rate)));
                Passed=false;
            }
            ++Cases;
        }
    }
    UE_LOG(LogTemp,Display,TEXT("VM HANDLING cases=%d weak_hits=%d blocked=%d max_error_px=%.6f max_depth_cm=%.3f"),
        Cases,CloseHits,Blocked,MaxError,MaxDepth);
    return Passed && Cases==72 && CloseHits==Cases && Blocked==Cases;
}
#endif // !UE_BUILD_SHIPPING
