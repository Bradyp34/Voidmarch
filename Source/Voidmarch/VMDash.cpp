#include "VMDash.h"
#include "VMGame.h"
#include "VMAwaken.h"
#include "VMSurge.h"
#include "VMEchoPower.h"
#include "VMFollow.h"
#include "VMCrown.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"

namespace VMDash
{
    static const FName SourceName(TEXT("VoidmarchDash"));
    constexpr float Duration=.18f;
    constexpr float Speed=2000.f;

    // Both peers start the exact same source. Character movement handles capsule
    // sweeps, steps, slopes and corrections, including dashes that go off a ledge.
    static bool Start(AVMPilot& P,uint16 Yaw)
    {
        auto Source=MakeShared<FRootMotionSource_ConstantForce>();
        Source->InstanceName=SourceName;
        Source->AccumulateMode=ERootMotionAccumulateMode::Override;
        Source->Priority=10;
        Source->Duration=Duration;
        Source->Force=FRotator(0,FRotator::DecompressAxisFromShort(Yaw),0).Vector()*Speed;
        Source->Settings.SetFlag(ERootMotionSourceSettingsFlags::IgnoreZAccumulate);
        Source->Settings.UnSetFlag(ERootMotionSourceSettingsFlags::DisablePartialEndTick);
        Source->FinishVelocityParams.Mode=ERootMotionFinishVelocityMode::ClampVelocity;
        Source->FinishVelocityParams.ClampVelocity=620;
        const uint16 Id=P.GetCharacterMovement()->ApplyRootMotionSource(Source);
        if(Id==uint16(ERootMotionSourceID::Invalid)) return false;
        P.DashCooldown=Period(P.Kit.DashRate);
        VMEvade::Start(P);
        VMSurge::Trigger(P,VMSurge::Wake,P.GetActorLocation());
        VMRedline::Arm(P,VMRedline::Splitstream);
        VMFollow::Try(P,VMFollow::Dash);
        VMCrown::Use(P,VMCrown::Dash);
        VMAwaken::Fire(P,VMAwaken::Dash,Source->Force.GetSafeNormal());
        VMEchoPower::Fire(P,VMEchoPower::Dash,P.GetActorLocation(),INDEX_NONE,Source->Force.GetSafeNormal());
        return true;
    }
}

bool AVMPilot::CanDash() const
{
    return State && Controller && Kit.HP>0 && Screen==VM::None && DashCooldown<=0 &&
        State->Run.Stage<VM::Lost && State->Run.Countdown<=0 && GetCharacterMovement()->IsMovingOnGround();
}

bool AVMPilot::TryDash(float Forward,float Right)
{
    if(!CanDash()) return false;
    // Tiny residual stick drift should still produce a forward dash.
    const float Angle=Forward*Forward+Right*Right<.04f?0.f:FMath::RadiansToDegrees(FMath::Atan2(Right,Forward));
    const uint16 Yaw=FRotator::CompressAxisToShort(GetActorRotation().Yaw+Angle);
    if(!VMDash::Start(*this,Yaw)) return false;
    if(!HasAuthority()) RequestDash(Yaw,State->Run.Serial);
    if(IsLocallyControlled()) State->Sound(12,.39f,.76f);
    return true;
}

void AVMPilot::RequestDash_Implementation(uint16 Yaw,int32 Room)
{
    // Only send heading and room. The server supplies distance, time and eligibility.
    if(!CanDash() || Room!=State->Run.Serial || !VMDash::Start(*this,Yaw))
        RejectDash(DashCooldown,Room);
}

void AVMPilot::RejectDash_Implementation(float Remaining,int32 Room)
{
    if(!State || Room!=State->Run.Serial) return;
    CancelDash();
    DashCooldown=Remaining;
}

void AVMPilot::CancelDash()
{
    VMEvade::Cancel(*this);
    GetCharacterMovement()->RemoveRootMotionSource(VMDash::SourceName);
}

#if !UE_BUILD_SHIPPING
bool VMDash::Test(AVMPilot* P)
{
    if(!P || !P->CanDash() || P->State->Run.Stage!=VM::Base) return false;
    auto* M=P->GetCharacterMovement();
    const FVector OriginPoint=P->GetActorLocation(),Velocity=M->Velocity;
    bool Ok=true;
    {
        TGuardValue<float> Wait(P->State->Run.Countdown,1.f);
        Ok&=!P->TryDash(1,0);
    }
    {
        TGuardValue<float> Down(P->Kit.HP,0.f);
        Ok&=!P->TryDash(0,1);
    }
    // Step genuine CharacterMovement against the dock's collision, with a
    // partial last tick both at 30 and 120 Hz. Repeat beside the rear wall.
    auto Trial=[&](FVector At,float X,float Y,int Hz)
    {
        P->ResetDash();
        M->StopMovementImmediately();
        P->SetActorLocation(At);
        Ok&=P->TryDash(X,Y) && P->DashCooldown==Cooldown && !P->TryDash(-X,-Y);
        const int Steps=FMath::CeilToInt(Duration*Hz);
        auto Advance=[&](){ M->TickComponent(1.f/Hz,LEVELTICK_All,&M->PrimaryComponentTick); };
        for(int I=0;I<Steps;++I) Advance();
        const auto Travel=P->GetActorLocation()-At;
        Advance(); // Character movement retires completed sources on the following tick.
        Ok&=M->IsMovingOnGround() && !M->GetRootMotionSource(SourceName).IsValid();
        return Travel;
    };
    const auto Straight=Trial(OriginPoint,0,0,30);
    const auto Diagonal=Trial(OriginPoint,-1,1,120);
    const double Wall=P->State->Level.Bounds.Min.X;
    const auto Blocked=Trial(FVector(Wall+180,0,OriginPoint.Z),-1,0,60);
    Ok&=Straight.Equals(FVector(Speed*Duration,0,0),2.) &&
        Diagonal.Equals(FVector(-1,1,0).GetSafeNormal()*(Speed*Duration),2.) &&
        Blocked.X>-149 && Blocked.X<-141;
    UE_LOG(LogTemp,Display,TEXT("VM DASH forward=%.1f diagonal=%.1f wall=%.1f ok=%d"),
        Straight.Size2D(),Diagonal.Size2D(),-Blocked.X,int(Ok));
    P->ResetDash();
    P->SetActorLocation(OriginPoint);
    M->Velocity=Velocity;
    return Ok;
}
#endif
