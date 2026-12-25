#include "VMGame.h"
#include "VMAwaken.h"
#include "VMPair.h"
#include "VMScore.h"
#include "VMBuild.h"
#include "VMEchoPower.h"
#include "VMFollow.h"
#include "VMCrown.h"
#include "VMRouteMap.h"
#include "VMGate.h"
#include "VMEchoLayout.h"
#include "VMJunctionLayout.h"
#include "VMConversion.h"
#include "VMRedlineShop.h"
#include "VMSpeciesArt.h"
#include "VMArmory.h"
#include "VMTactics.h"
#include "VMCacheLayout.h"
#include "VMControls.h"
#include "VMHandling.h"
#include "VMMovement.h"
#include "VMMelee.h"
#include "VMWeaponPose.h"
#include "VMReloadAudio.h"
#include "VMRange.h"
#include "VMesh.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"

AVMPilot::AVMPilot(const FObjectInitializer& Initializer)
    : Super(Initializer.SetDefaultSubobjectClass<UVMMovement>(ACharacter::CharacterMovementComponentName))
{
    PrimaryActorTick.bCanEverTick=true;
    bUseControllerRotationYaw=true;
    GetCapsuleComponent()->InitCapsuleSize(34,90);
    GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn,ECR_Ignore);
    Eye=CreateDefaultSubobject<UCameraComponent>(TEXT("View"));
    Eye->SetupAttachment(RootComponent);
    Eye->SetRelativeLocation(FVector(0,0,68));
    Eye->SetFieldOfView(95);
    Eye->bConstrainAspectRatio=false;
    Eye->SetAspectRatio(16.f/9.f);
    Eye->bOverrideAspectRatioAxisConstraint=true;
    Eye->SetAspectRatioAxisConstraint(AspectRatio_MaintainYFOV);
    Eye->SetEnableFirstPersonScale(true);
    Eye->SetFirstPersonScale(VMHandling::DepthScale);
    Eye->PostProcessSettings.bOverride_MotionBlurAmount=true;
    Eye->PostProcessSettings.MotionBlurAmount=0;
    Eye->PostProcessSettings.bOverride_VignetteIntensity=true;
    Eye->PostProcessSettings.VignetteIntensity=.27f;
    Eye->PostProcessSettings.bOverride_BloomIntensity=true;
    Eye->PostProcessSettings.BloomIntensity=.32f;
    auto* M=GetCharacterMovement();
    M->MaxWalkSpeed=600;
    M->MaxAcceleration=6200;
    M->BrakingDecelerationWalking=4800;
    // Use each movement mode's friction. A fixed braking coefficient also
    // brakes midair when the player releases W or pulls up the sights.
    M->bUseSeparateBrakingFriction=false;
    M->BrakingFrictionFactor=.5f;
    M->BrakingSubStepTime=1.f/75.f;
    M->GroundFriction=8.f;
    M->AirControl=.58f;
    M->AirControlBoostMultiplier=1;
    M->JumpZVelocity=575;
    M->GravityScale=1.64f;
    M->MaxStepHeight=34;
    M->NavAgentProps.bCanCrouch=true;
    M->SetCrouchedHalfHeight(58);
    M->MaxWalkSpeedCrouched=345;
}
void AVMPilot::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AVMPilot,Kit); DOREPLIFETIME(AVMPilot,Reload);
    DOREPLIFETIME_CONDITION(AVMPilot,Combo,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(AVMPilot,Follow,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(AVMPilot,TraitProgress,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(AVMPilot,LinkCharge,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(AVMPilot,RedlineState,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(AVMPilot,LastStand,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(AVMPilot,CrownUntil,COND_OwnerOnly);
    DOREPLIFETIME(AVMPilot,PrimeFoe);
    DOREPLIFETIME(AVMPilot,OrdnanceCore);
    DOREPLIFETIME_CONDITION(AVMPilot,BladeHits,COND_OwnerOnly);
    DOREPLIFETIME(AVMPilot,PrimeTime);
    DOREPLIFETIME(AVMPilot,PrimeWeak);
    DOREPLIFETIME(AVMPilot,Cargo);
    DOREPLIFETIME(AVMPilot,AwakeTime);
    DOREPLIFETIME(AVMPilot,JunctionBallot);
    DOREPLIFETIME(AVMPilot,GateBallot);
    DOREPLIFETIME_CONDITION(AVMPilot,GateEcho,COND_OwnerOnly);
    DOREPLIFETIME(AVMPilot,Grenade); DOREPLIFETIME(AVMPilot,Skill);
    DOREPLIFETIME(AVMPilot,ThrowTime);
    DOREPLIFETIME(AVMPilot,TacticalTime); DOREPLIFETIME(AVMPilot,CastPower);
    DOREPLIFETIME(AVMPilot,Buff); DOREPLIFETIME(AVMPilot,Guard);
    DOREPLIFETIME(AVMPilot,Energy); DOREPLIFETIME(AVMPilot,Revive);
    DOREPLIFETIME_CONDITION(AVMPilot,DashCooldown,COND_OwnerOnly);
    DOREPLIFETIME(AVMPilot,Swing); DOREPLIFETIME(AVMPilot,Sprinting);
    DOREPLIFETIME(AVMPilot,Scoped); DOREPLIFETIME(AVMPilot,Rush);
}
void AVMPilot::EndPlay(const EEndPlayReason::Type Reason)
{
    VMCore::ClearVisual(*this);
    Super::EndPlay(Reason);
}

void AVMPilot::BeginPlay()
{
    Super::BeginPlay();
    State=GetWorld()->GetGameState<AVMState>();
}
void AVMPilot::FaceStart_Implementation()
{
    ResetDash();
    AwakeFlash=0; AwakeLast=INDEX_NONE;
    EvadeFlash=0; EvadeId=INDEX_NONE; Evade={};
    MasteryFlash=0; MasteryLast=INDEX_NONE;
    if(Controller) Controller->SetControlRotation(FRotator::ZeroRotator);
    SetActorRotation(FRotator::ZeroRotator);
    Recoil={};
    HipSpread={};
    Aim=Kick=LocalDelay=RunAlpha=Land=0;
    Moving=Lean=Stride=LandingSpeed=SprintDelay=JumpBuffer=Grace=0;
    EyeHeightSmooth=bIsCrouched?40.f:68.f;
    WasDown=bIsCrouched;
    HeldTrigger=WantsSprint=WantsScope=false;
    StopJumping();
    BlockTrigger=true;
    Harm=MessageTime=HitMark=0;
    VMHit::Reset(*this);
    TraitFlash=0;
    UnCrouch();
    Menu(VM::None);
}
void AVMPilot::Landed(const FHitResult& HitResult)
{
    LandingSpeed=FMath::Clamp(float(-GetVelocity().Z-110.)/530.f,0.f,1.f);
    LandingAge=0;
    if(LandingSpeed>.1f && IsLocallyControlled() && State) State->Sound(12,.17f+.2f*LandingSpeed);
    Super::Landed(HitResult);
}
FVector AVMPilot::Origin() const
{
    if(IsLocallyControlled()) return Eye->GetComponentLocation();
    return GetActorLocation()+FVector(0,0,HasAuthority()?EyeHeightSmooth:bIsCrouched?40.f:68.f);
}
void AVMPilot::Tick(float Dt)
{
    Super::Tick(Dt);
    if(!State) State=GetWorld()->GetGameState<AVMState>();
    if(!State || State->Seen<0) return;
    if(!IsLocallyControlled()) Body.Update(this,Dt);
    Dt=FMath::Min(Dt,.08f);
    const bool bFreeze=IsLocallyControlled() && GetNetMode()==NM_Standalone && Screen!=VM::None;
    if(!bFreeze && (HasAuthority() || IsLocallyControlled())) HipSpread.Advance(Dt);
    if(HasAuthority() && !IsLocallyControlled()) UpdateEyeHeight(Dt);
    if(HasAuthority() && !bFreeze) Drive(Dt);
    if(!HasAuthority() && IsLocallyControlled()) DashCooldown=FMath::Max(0.f,DashCooldown-Dt);
    if(DashCooldown>0 && (Kit.HP<=0 || State->Run.Stage>=VM::Lost)) CancelDash();
    VMHit::Tick(*this,bFreeze?0.f:Dt);
    VMWeaponTrait::Tick(*this,bFreeze?0.f:Dt);
    VMLink::Tick(*this,bFreeze?0.f:Dt);
    VMBlade::Tick(*this,bFreeze?0.f:Dt);
    if(!bFreeze && EvadeFlash>0) EvadeFlash=FMath::Max(0.f,EvadeFlash-Dt);
    if(!bFreeze && MasteryFlash>0) MasteryFlash=FMath::Max(0.f,MasteryFlash-Dt);
    if(!bFreeze && AwakeFlash>0) AwakeFlash=FMath::Max(0.f,AwakeFlash-Dt);
    if(HasAuthority() && Kit.HP>0 && !LastStand.IsEmpty()) VMReport::Clear(*this);
    if(!bFreeze && GetNetMode()!=NM_DedicatedServer) ReloadAudio();
    if(!IsLocallyControlled()) return;
    auto* PC=Cast<APlayerController>(Controller);
    if(!PC) return;
    if(!HasAuthority() && Participant.IsEmpty())
    {
        GConfig->GetString(TEXT("Voidmarch"),TEXT("GuestId"),Participant,GGameUserSettingsIni);
        FGuid Guid;
        if(!FGuid::ParseExact(Participant,EGuidFormats::Digits,Guid) || !Guid.IsValid())
        {
            Participant=FGuid::NewGuid().ToString(EGuidFormats::Digits);
            GConfig->SetString(TEXT("Voidmarch"),TEXT("GuestId"),*Participant,GGameUserSettingsIni);
            GConfig->Flush(false,GGameUserSettingsIni);
        }
        JoinWithArchive();
    }
    if(LastRoom!=State->Seen || LastStage!=State->Run.Stage)
    {
        if(LastRoom!=State->Seen || State->Run.Stage>=VM::Lost || Screen==VM::Loot) Menu(VM::None);
        if(State->Run.Stage>=VM::Lost && HasAuthority())
        {
            PC->bShowMouseCursor=true;
            PC->SetInputMode(FInputModeGameAndUI());
        }
        else if(LastStage>=VM::Lost && Screen==VM::None)
        {
            PC->bShowMouseCursor=false;
            PC->SetInputMode(FInputModeGameOnly());
        }
        LastRoom=State->Seen; LastStage=State->Run.Stage;
    }
    // A guest can reopen the trial picker while a ready request is in flight.
    if(Screen==VM::EchoVault && VMGate::View(*this).Choice>=0) Menu(VM::RouteMap);
    if(!SawTitle)
    {
        SawTitle=true;
        if(!State->Test) LoadControls();
        if(auto* Settings=UGameUserSettings::GetGameUserSettings())
        {
            bool CustomRate=false;
            if(!State->Test && GConfig->GetBool(TEXT("Voidmarch"),TEXT("CustomRate"),CustomRate,GGameUserSettingsIni) && CustomRate)
                IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS"))->Set(Settings->GetFrameRateLimit(),ECVF_SetByCode);
            else if(!State->Test) Settings->SetFrameRateLimit(120.f);
        }
        if(GetNetMode()==NM_Standalone && State->Run.Stage==VM::Base && !VM::NetCheck())
        {
            State->Lobby.Start(*this);
        }
    }
    State->Lobby.LocalTick(*this);
#if !UE_BUILD_SHIPPING
    static const bool CheckScore=FParse::Param(FCommandLine::Get(),TEXT("VMScoreCheck"));
    if(CheckScore && GetNetMode()==NM_Standalone) VMScore::Check(*this,Dt);
    else
#endif
    if(!State->Test) VMScore::Tick(*this,State->Run,Dt);
#if !UE_BUILD_SHIPPING
    static const bool TestLobby=FParse::Param(FCommandLine::Get(),TEXT("VMLobbyCheck"));
    if(TestLobby)
    {
        extern void VMLobbyTest(AVMPilot&);
        VMLobbyTest(*this);
    }
#endif
    if(!bFreeze) { CueTime=FMath::Max(0.f,CueTime-Dt); UpdateCues(); }
    static_assert(UE_ARRAY_COUNT(VM::Powers)<=16);
    const int32 Insignia=VMSpecies::PathKey(Kit.Path,Kit.Rank);
    const int32 VisualKey=Kit.Gun+32*(Kit.Blade+5*(ActivePower()+16*(Kit.Coat+8*(Kit.Op+16*Insignia))));
    if(Rendered!=VisualKey)
    {
        Rendered=VisualKey;
        Weapon.Build(Eye,Kit.Gun,Kit.Blade,ActivePower(),Kit.Coat,Kit.Op,Insignia);
    }
    MessageTime-=Dt;
    Harm=FMath::Max(0.f,Harm-Dt*2.5f);
    HitMark=FMath::Max(0.f,HitMark-Dt*4.f);
    LocalDelay=FMath::Max(-Dt,LocalDelay-Dt);
    SprintDelay=FMath::Max(0.f,SprintDelay-Dt);
    if(!Auto) ReadInput(Dt,PC); else View(Dt,0,0);
    Showcase(Dt);
#if !UE_BUILD_SHIPPING
    static const bool RejoinCheck=FParse::Param(FCommandLine::Get(),TEXT("VMRejoin"));
    if(RejoinCheck)
    {
        extern void VMRejoinCheck(AVMPilot*);
        VMRejoinCheck(this);
    }
#endif
}
void AVMPilot::UpdateEyeHeight(float Dt)
{
    // The capsule moves its center 32 cm on crouch. Cancel that step before
    // easing to the new height. The host runs the same filter for guest shots.
    if(WasDown!=bool(bIsCrouched))
    {
        EyeHeightSmooth+=bIsCrouched?32:-32;
        WasDown=bIsCrouched;
    }
    const float Target=Kit.HP<=0?-42.f:bIsCrouched?40.f:68.f;
    EyeHeightSmooth=Target+(EyeHeightSmooth-Target)*FMath::Exp(-Dt*19.f);
}
void AVMPilot::RecoilShot()
{
    Kick=1;
    if(!WantsScope)
    {
        // Shoot records the actual round on the host. Only a remote player
        // predicts this locally, without waiting for a replication update.
        if(!HasAuthority()) HipSpread.Fire(Kit.Gun,State->Run.Serial);
        return;
    }
    const auto& Arm=Kit.Arm();
    Recoil.Fire(Kit.Gun,Arm.Family,Arm.Recoil,VMHandling::Blend(Aim),Kit.Stability(),bIsCrouched);
}

void AVMPilot::View(float Dt,float DX,float DY)
{
    if(Dt<=0) return;
    auto Ease=[Dt](float V,float Target,float Rate){return Target+(V-Target)*FMath::Exp(-Dt*Rate);};
    const auto& Sight=VMHandling::Sights[Kit.Arm().Family];
    const bool bAds=WantsScope && !Casting() && Reload<=0 && Swing<=0 && Screen==VM::None && Kit.HP>0;
    Aim=FMath::Clamp(Aim+(bAds?Dt/Sight.RaiseSeconds:-Dt/Sight.LowerSeconds),0.f,1.f);
    // Exact frame boundaries (e.g. rail at 120 Hz) can land one float short.
    // Keep the input state, physical sight and HUD on the same endpoint.
    if(Aim>1.f-1.e-6f) Aim=1;
    else if(Aim<1.e-6f) Aim=0;
    const float Blend=VMHandling::Blend(Aim);
    const bool bGround=GetCharacterMovement()->IsMovingOnGround();
    const float Speed=GetVelocity().Size2D();
    const float Walk=bGround?FMath::Min(1.f,Speed/600.f):0.f;
    Moving=Ease(Moving,Walk,18.f);
    const bool Running=WantsSprint && !Casting() && !bAds && !bIsCrouched && bGround && Kit.HP>0 && Swing<=0;
    RunAlpha=Ease(RunAlpha,Running?Walk:0.f,Running?13.f:24.f);
    // Derive landing compression and the smaller rebound from the impact time.
    LandingAge=FMath::Min(1.f,LandingAge+Dt);
    Land=LandingSpeed*1.94f*FMath::Exp(-14.f*LandingAge)*FMath::Sin(28.f*LandingAge);
    if(Aim<=0 || (Recoil.Gun!=INDEX_NONE && Recoil.Gun!=Kit.Gun)) Recoil={};
    else Recoil.Advance(Dt);
    Kick=Ease(Kick,0,18);
    const float HipFOV=FMath::Clamp(FOV,80.f,110.f);
    const float Lens=FMath::Lerp(HipFOV,Sight.TargetFOV,Blend);
    const float Factor=VMHandling::LookScale(HipFOV,Lens)*FMath::Lerp(1.f,ADSSens,Blend);
    float YawDelta=DX*Sens*Factor,PitchDelta=DY*Sens*Factor;
    if(Aim>=1) Recoil.Counter(YawDelta,PitchDelta);
    auto Control=Controller->GetControlRotation().GetNormalized();
    Control.Yaw+=YawDelta;
    Control.Pitch=FMath::Clamp(Control.Pitch+PitchDelta,-86.,86.);
    Control.Roll=0;
    Controller->SetControlRotation(Control);
    SetActorRotation(FRotator(0,Control.Yaw,0));
    const float Side=FMath::Clamp(float(GetActorRightVector()|GetVelocity())/670.f,-1.f,1.f);
    Lean=Ease(Lean,Side,16.f);
    const float Motion=(1-Blend)*Shake;
    const float LastStride=Stride;
    Stride=FMath::Fmod(Stride+Dt*(9.1f*Moving+2.5f*RunAlpha),UE_TWO_PI);
    if(bGround && Walk>.33f && ((LastStride<UE_PI && Stride>=UE_PI) || Stride<LastStride))
        State->Sound(12,.135f,FMath::FRandRange(.87f,1.14f));
    UpdateEyeHeight(Dt);
    const float Lift=(.12f*Moving*FMath::Sin(2*Stride)-Land*.85f)*Motion;
    Eye->SetRelativeLocation(FVector(0,0,EyeHeightSmooth+Lift));
    Eye->SetWorldRotation(FRotator(FMath::Min(89.,Control.Pitch+Recoil.Pitch*Blend),Control.Yaw+Recoil.Yaw*Blend,-Lean*.62f*Motion));
    Eye->SetFieldOfView(Lens+RunAlpha*4.f*Motion);
    Weapon.Animate(Dt,Blend,Moving,Lean,RunAlpha,YawDelta/Dt,PitchDelta/Dt,Kick,
        Reload>0?1-Reload/Kit.ReloadTime():0,Swing>0?1-Swing/VMMelee::Stats[Kit.Blade].Interval:0,Land,
        ThrowPhase(),Shake,Kit.ReloadTime(),Stride,Kit.Alt?VMTactics::Visual(Kit.Op):Kit.Op,TacticalPhase());
}
void AVMPilot::Motion(float Dt,bool Running,bool Aiming)
{
    auto* M=GetCharacterMovement();
    float Speed=VM::Ops[Kit.Op].Speed*VMBuild::MoveSpeed(Kit);
    if(Rush>0) Speed*=1.27f;
    if(Buff>0 && (Kit.Op==2 || Kit.Op==3 || Kit.Op==9)) Speed*=1.23f;
    if(Kit.HP<=0 || State->Run.Stage>=VM::Lost) Speed=0;
    const int32 Planet=State->Run.Destination();
    M->GravityScale=(Planet==1 || Planet==6)?1.05f:Planet==4?1.23f:1.64f;
    M->GroundFriction=Planet==3?4.65f:8.f;
    M->BrakingDecelerationWalking=Planet==3?3500.f:4800.f;
    M->MaxWalkSpeed=Speed*(Aiming?349.f:Running?926.f:620.f);
    M->MaxWalkSpeedCrouched=Speed*(Aiming?221.f:330.f);
}
void AVMPilot::Stance_Implementation(bool Fast,bool Ads)
{
    Scoped=Ads && !Casting() && Reload<=0 && Swing<=0;
    Sprinting=Fast && Energy>.03f && !Scoped;
}
void AVMPilot::ReloadAudio()
{
    if(Reload<=0)
    {
        ReloadGun=-1;
        return;
    }
    const float Phase=1.f-Reload/Kit.ReloadTime();
    if(ReloadGun!=Kit.Gun || Phase+.45f<CuePhase)
    {
        NextCue=0;
        ReloadGun=Kit.Gun;
    }
    CuePhase=Phase;
    const int32 Family=Kit.Arm().Family;
    // On a delayed replication sample skip stale beats instead of playing
    // several transients at once. Do not re-trigger on small corrections.
    int32 Beat=-1;
    while(NextCue<4 && Phase>=VMArmory::ReloadBeat(Family,NextCue)) Beat=NextCue++;
    if(Beat<0 || Phase-VMArmory::ReloadBeat(Family,Beat)>.16f) return;
    float Gain=.6f;
    if(!IsLocallyControlled())
    {
        const APawn* Listener=UGameplayStatics::GetPlayerPawn(this,0);
        if(!Listener) return;
        Gain=.29f*FMath::Clamp(1.f-GetDistanceTo(Listener)/1500.f,0.f,1.f);
    }
    if(Gain>0) VMArmory::PlayReloadCue(State,Family,Beat,Gain);
}

void AVMPilot::Drive(float Dt)
{
    auto Dec=[Dt](float& V){V=FMath::Max(0.f,V-Dt);};
    VMCore::Tick(*this,Dt);
    Dec(DashCooldown); Dec(AwakeTime);
    if(State->Run.Stage==VM::Fight) Kit.AdvanceBarrier(Dt);
    else Kit.ClearBarrier();
    VMRedline::Tick(*this,Dt);
    Dec(Grenade); Dec(ThrowTime); Dec(TacticalTime); ReleaseSpell(); Dec(Skill); Dec(Buff); Dec(Guard); Dec(Swing); Dec(Rush);
    FireTimer=FMath::Max(-.25f,FireTimer-Dt);
    if(Reload>0)
    {
        Dec(Reload);
        if(Reload<=0)
        {
            const bool Empty=!Kit.Ammo;
            Kit.Ammo=Kit.MaxAmmo();
            if(Empty) VMSurge::Trigger(*this,VMSurge::Bell,Origin());
            if(Empty) VMEchoPower::Fire(*this,VMEchoPower::Empty,Origin());
            VMFollow::Try(*this,VMFollow::Reload);
            VMCrown::Use(*this,VMCrown::Reload);
            VMAwaken::Fire(*this,VMAwaken::Reload);
        }
    }
    if(Sprinting && GetVelocity().Size2D()>300)
    {
        Energy=FMath::Max(0.f,Energy-Dt/5.5f);
        if(Energy<=0) Sprinting=false;
    } else Energy=FMath::Min(1.f,Energy+Dt*(Kit.Op==2 && !Kit.Trait?.5f:.31f));
    Motion(Dt,Sprinting,Scoped);
    if(Rescue.IsValid())
    {
        auto* P=Rescue.Get();
        if(P->Kit.HP<=0 && Kit.HP>0 && FVector::Dist(P->GetActorLocation(),GetActorLocation())<235 && State->Clear(Origin(),P->GetActorLocation()))
        {
            Revive+=Dt;
            if(Revive>=1.6f)
            {
                P->Kit.HP=P->Kit.MaxHP()*.45f; P->Guard=3; Kit.Rescues++;
                P->Tell(TEXT("Revived   /   Guard active"),13);
                Rescue.Reset(); Revive=0;
            }
        }
        else {Rescue.Reset(); Revive=0;}
    }
    if(GetActorLocation().Z < -220) SetActorLocation(State->Level.Start+FVector(0,0,110));
}
void AVMPilot::ReadInput(float Dt,APlayerController* PC)
{
    if(PadChange)
    {
        const bool Lost=PadChange<0;
        PadChange=0;
        // Clear a held trigger, revive, or pending binding without moving the
        // current row. Keyboard and mouse remain live during reconnection.
        PC->FlushPressedKeys();
        Rebinding=SwapWith=-1;
        StickDirection=VolumeDirection=0;
        StickRepeat=VolumeRepeat=0;
        WaitNeutral=BlockTrigger=true;
        Modes.Reset();
        PadActive=HeldTrigger=WantsScope=WantsSprint=false;
        UnCrouch();
        JumpBuffer=0;
        StopJumping();
        Stance(false,false);
        Act(8,0,FVector::ForwardVector);
        Tell(Lost?TEXT("Controller lost. Keyboard and mouse active."):TEXT("Controller connected. Release sticks and buttons."),6);
        return;
    }
    float MoveX=0,MoveY=0,LookX=0,LookY=0,DX=0,DY=0;
    PC->GetInputAnalogStickState(EControllerAnalogStick::CAS_LeftStick,MoveX,MoveY);
    PC->GetInputAnalogStickState(EControllerAnalogStick::CAS_RightStick,LookX,LookY);
    PC->GetInputMouseDelta(DX,DY);
    bool PadMotion=FMath::Max(FMath::Abs(MoveX),FMath::Abs(MoveY))>.1f ||
        FMath::Max(FMath::Abs(LookX),FMath::Abs(LookY))>.1f;
    bool PadPress=PC->WasInputKeyJustPressed(EKeys::Gamepad_Special_Right);
    bool PadHeld=PC->IsInputKeyDown(EKeys::Gamepad_Special_Right);
    for(const auto& Pair:VMControls::PadButtons())
    {
        PadPress|=PC->WasInputKeyJustPressed(Pair.Key);
        if(WaitNeutral) PadHeld|=PC->IsInputKeyDown(Pair.Key);
    }
    if(WaitNeutral)
    {
        WaitNeutral=PadHeld || PadPress || PadMotion;
        MoveX=MoveY=LookX=LookY=0;
    }
    else if(PadPress || PadMotion) PadActive=true;
    auto Tap=[&](FKey K){return K.IsValid() && (!WaitNeutral || !K.IsGamepadKey()) && PC->WasInputKeyJustPressed(K);};
    auto Pressed=[&](int32 I){return Tap(Binds[I]) || Tap(PadBinds[I]);};
    auto Down=[&](int32 I){return ActionHeld(PC,I);};
    if(PadActive)
    {
        if(FMath::Abs(DX)+FMath::Abs(DY)>.2f || Tap(EKeys::LeftMouseButton) || Tap(EKeys::RightMouseButton) ||
            Tap(EKeys::P) || Tap(EKeys::Escape) || Tap(EKeys::Enter) || Tap(EKeys::Up) || Tap(EKeys::Down) ||
            Tap(EKeys::Left) || Tap(EKeys::Right) || Tap(EKeys::MouseScrollDown) || Tap(EKeys::MouseScrollUp) ||
            Tap(EKeys::W) || Tap(EKeys::S) || Tap(EKeys::Tab) || Tap(EKeys::Delete)) PadActive=false;
        for(FKey K:Binds) if(Tap(K)) {PadActive=false;break;}
    }
    if(ReadBind(PC)) return;
    const bool ConfirmKey=Tap(EKeys::Enter) || Tap(EKeys::Gamepad_FaceButton_Bottom);
    const bool Back=Tap(EKeys::Escape) || Tap(EKeys::P) || Tap(EKeys::Gamepad_Special_Right) ||
        (Screen!=VM::None && (Tap(EKeys::Gamepad_FaceButton_Right) || Tap(EKeys::RightMouseButton)));
    if(State->Run.Stage>=VM::Lost)
    {
        int32 Choice=INDEX_NONE;
        if(Tap(EKeys::LeftMouseButton))
        {
            int32 VX=0,VY=0;
            float MX=0,MY=0;
            PC->GetViewportSize(VX,VY);
            const float Scale=FMath::Min(VX/1440.f,VY/810.f);
            if(PC->GetMousePosition(MX,MY) && Scale>0)
                Choice=VMControls::DebriefHit((MX-VX*.5f)/Scale,(MY-VY*.5f)/Scale);
        }
        const bool TitleKey=Tap(EKeys::M) || Tap(EKeys::Gamepad_FaceButton_Top) || Choice==1;
        if(HasAuthority() && (ConfirmKey || TitleKey || Choice==0))
        {
            Act(90,0,FVector::ForwardVector);
            if(TitleKey) {LastRoom=State->Seen;LastStage=State->Run.Stage;Menu(VM::Title);}
        }
        return;
    }
    auto Released=[&](FKey K){return K.IsValid() && PC->WasInputKeyJustReleased(K);};
    if((Released(Binds[VM::UseKey]) || Released(PadBinds[VM::UseKey])) && !Down(VM::UseKey))
        Act(8,0,FVector::ForwardVector);
    if(Back)
    {
        if(VMArmory::Back(*this)) return;
        if(Screen==VM::EchoVault) Menu(VM::RouteMap);
        else if(Screen==VM::Keys) Menu(VM::Settings);
        else if(Screen==VM::Squad) Menu(VM::Pause);
        else if(Screen==VM::Settings) Menu(FromPage);
        else if(Screen==VM::JoinLan || Screen==VM::HostLobby) State->Lobby.Back(*this);
        else if(Screen==VM::ReviewCrew || Screen==VM::Restart) Menu(VM::Launch);
        else if(Screen!=VM::Title) Menu(Screen?VM::None:VM::Pause);
        return;
    }
    if(Pressed(VM::PackKey) && Screen==VM::None && State->Run.Stage!=VM::Base && !VMRange::Active(*State))
    {Menu(VM::Backpack);return;}
    if(Screen==VM::Backpack && Tap(EKeys::I)) {Menu(VM::None);return;}
    if(Screen==VM::JoinLan || Screen==VM::HostLobby)
    {
        State->Lobby.Input(*this,*PC,Dt,MoveX,MoveY,ConfirmKey);
        return;
    }
    if(Screen!=VM::None)
    {
        if(Screen==VM::Roster || Screen==VM::Bench || Screen==VM::Archive)
        {
            const int KeysHeld=int(PC->IsInputKeyDown(EKeys::D))-int(PC->IsInputKeyDown(EKeys::A));
            const float StickTurn=FMath::Abs(LookX)>.18f?LookX:0.f;
            InspectYaw=FRotator::NormalizeAxis(InspectYaw+125.f*FMath::Clamp(KeysHeld+StickTurn,-1.f,1.f)*Dt);
        }
        int32 CountNow=Count();
        if(CountNow<=0) return;
        if(Screen==VM::Keys && (Tap(EKeys::Delete) || Tap(EKeys::Gamepad_FaceButton_Left)))
        {
            if(Selected<First || Selected>=First+9){First=FMath::Clamp(Selected-4,0,FMath::Max(0,CountNow-9));return;}
            ClearBinding(BindAction(Selected));
            return;
        }
        auto PadDirection=[&](FKey K){return !WaitNeutral && (PC->IsInputKeyDown(K) || Tap(K));};
        auto SetLevel=[&](float Value)
        {
            float& Gain=Selected==VMControls::Sound?Volume:Music;
            if(Gain==Value) return;
            Gain=Value;
            SaveKeys();
            if(Selected==VMControls::Sound) State->Sound(7,.3f);
        };
        // A held direction repeats without wrapping past mute. Bumpers and
        // Tab still switch pages while the highlighted row is a volume bar.
        if(Screen==VM::Settings && Panel && VMControls::IsVolume(Selected))
        {
            const bool Less=PC->IsInputKeyDown(EKeys::Left) || Tap(EKeys::Left) || PadDirection(EKeys::Gamepad_DPad_Left);
            const bool More=PC->IsInputKeyDown(EKeys::Right) || Tap(EKeys::Right) || PadDirection(EKeys::Gamepad_DPad_Right);
            const int32 Change=FVMInputModes::MenuStep(0,Less,More,Dt,VolumeDirection,VolumeRepeat);
            if(Change) SetLevel(VMControls::VolumeStep(Selected==VMControls::Sound?Volume:Music,Change));
            if(Less || More) return;
        }
        else VolumeDirection=0;
        const bool Pair=Screen==VM::EchoVault || Screen==VM::Junction;
        const float Axis=Pair && FMath::Abs(MoveX)>FMath::Abs(MoveY)?-MoveX:MoveY;
        const int32 Stick=FVMInputModes::MenuStep(Axis,PadDirection(EKeys::Gamepad_DPad_Up),
            PadDirection(EKeys::Gamepad_DPad_Down),Dt,StickDirection,StickRepeat);
        const bool Prev=Tap(EKeys::Left) || Tap(EKeys::Gamepad_DPad_Left) || Tap(EKeys::Gamepad_LeftShoulder);
        const bool NextTab=Tap(EKeys::Right) || Tap(EKeys::Gamepad_DPad_Right) || Tap(EKeys::Gamepad_RightShoulder);
        const bool Lower=Tap(EKeys::S) || Tap(EKeys::Down);
        const bool Higher=Tap(EKeys::W) || Tap(EKeys::Up);
        const int32 Wheel=int32(Tap(EKeys::MouseScrollDown))-int32(Tap(EKeys::MouseScrollUp));
        int32 Step=Lower?1:Higher?-1:Stick;
        if(Pair)
        {
            const bool Locked=Screen==VM::Junction?State->Run.Junction!=0:Kit.EchoTrial>=0;
            if(Screen==VM::Junction && Locked) Selected=State->Run.Junction-1;
            if(Screen==VM::EchoVault && !Locked)
            {
                if(Tap(EKeys::Three)){Choose(2);return;}
                if(Tap(EKeys::One)) Selected=0;
                else if(Tap(EKeys::Two)) Selected=1;
                else if(Prev || Tap(EKeys::A) || Step<0) Selected=(Selected+2)%3;
                else if(NextTab || Tap(EKeys::D) || Step>0) Selected=(Selected+1)%3;
            }
            else if(!Locked)
            {
                if(Prev || Tap(EKeys::A) || Tap(EKeys::One) || Step<0) Selected=0;
                if(NextTab || Tap(EKeys::D) || Tap(EKeys::Two) || Step>0) Selected=1;
            }
            if(ConfirmKey){Choose(Selected);return;}
            int VX=0,VY=0;
            float MX=0,MY=0;
            PC->GetViewportSize(VX,VY);
            const float Scale=FMath::Min(VX/1440.f,VY/810.f);
            if(Tap(EKeys::LeftMouseButton) && Scale>0 && PC->GetMousePosition(MX,MY))
            {
                const FVector2D At((MX-VX*.5f)/Scale+720,(MY-VY*.5f)/Scale+405);
                const int Hit=Screen==VM::Junction?VMJunctionLayout::Hit(At):VMEchoLayout::Hit(At);
                if(Hit==2) Menu(Screen==VM::EchoVault?VM::RouteMap:VM::None);
                else if(Hit==4 && Screen==VM::EchoVault) Choose(2);
                else if(Hit==3) Choose(Selected);
                else if(Hit>=0 && !Locked){Selected=Hit;State->Sound(6,.26f);}
            }
            return;
        }
        const bool ExtraHand=Screen==VM::Loot && State->Run.BonusCache();
        if(ExtraHand && (Tap(EKeys::Tab) || Tap(EKeys::Gamepad_LeftShoulder) || Tap(EKeys::Gamepad_RightShoulder)))
        {
            Panel=1-Panel;
            State->Sound(6,.34f);
            return;
        }
        if((Screen==VM::Loot || Screen==VM::RouteMap) && (NextTab || Prev)) Step=Prev?-1:1;
        const int Vote=Screen==VM::RouteMap || Screen==VM::Departure?VMGate::View(*this).Choice:INDEX_NONE;
        if(Vote>=0) Selected=Vote;
        else FVMMenuPointer::Navigate(CountNow,Step,Wheel,First,Selected);
        if(Step) State->Sound(6,.26f);
        const bool ChangeTab=PageTabs()>1 && (Tap(EKeys::Tab) || Prev || NextTab);
        if(ChangeTab)
        {
            Panel=(Panel+(Prev?PageTabs()-1:1))%PageTabs();
            First=Selected=0;
            State->Sound(6,.34f);
            return;
        }
        const bool RedlinePage=Screen==VM::Shop && Panel==VMRedlineShop::Panel;
        FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine};
        for(int I=0;I<9;I++) if(Tap(Keys[I]) && I+First<CountNow)
        {
            PadActive=false;
            if(Vote>=0) return;
            if(Screen==VM::RouteMap || RedlinePage) Selected=I; else Choose(I+First);
            return;
        }
        int32 VX=0,VY=0;
        float MX=0,MY=0;
        PC->GetViewportSize(VX,VY);
        float Scale=FMath::Min(VX/1440.f,VY/810.f);
        if(PC->GetMousePosition(MX,MY) && Scale>0)
        {
            FVector2D Next(MX/Scale,MY/Scale);
            const bool Clicked=Tap(EKeys::LeftMouseButton);
            const bool Pointing=MenuPointer.Hover(Next,Dt,Step!=0,Clicked,Wheel!=0);
            if(ExtraHand && Clicked)
            {
                const int Tab=VMCacheLayout::PageAt((MX-VX*.5f)/Scale,(MY-VY*.5f)/Scale);
                if(Tab!=INDEX_NONE)
                {
                    Panel=Tab;
                    State->Sound(6,.34f);
                    return;
                }
            }
            if(Screen==VM::RouteMap && Clicked)
            {
                // A route stays pinned when the pointer crosses another card on its way to Travel.
                const FVector2D Chart((MX-VX*.5f)/Scale+720,(MY-VY*.5f)/Scale+405);
                if(VMRouteMap::Travel(Chart)) Choose(Selected);
                else if(const int Row=VMRouteMap::Hit(Chart,CountNow); Vote<0 && Row!=INDEX_NONE)
                {
                    Selected=Row;
                    State->Sound(6,.26f);
                }
                return;
            }
            if(Clicked && Screen==VM::Bench && VMArmory::BackHit(Next) && VMArmory::Back(*this)) return;
            if(Screen==VM::Backpack && Panel==PageTabs()-1 && Clicked)
            {
                if(VMEchoLayout::Action(Next,VX/Scale)){Choose(Selected);return;}
            }
            else if(Screen==VM::Backpack && Panel && Panel<VMBuild::Tabs(Kit) && Clicked)
            {
                const float Width=VX/Scale;
                if(VMBuild::Tree(Kit,Panel)>=0)
                    for(int I=0;I<VMBuild::Nodes;++I)
                    {
                        if((Next-VMBuild::Position(Width,I)).Size()>21) continue;
                        Selected=I;
                        First=FMath::Clamp(Selected-4,0,FMath::Max(0,CountNow-9));
                        State->Sound(6,.26f);
                        return;
                    }
                if(Next.X>=Width-664 && Next.X<=Width-86 && Next.Y>=646 && Next.Y<691)
                {
                    Choose(Selected);
                    return;
                }
            }
            if(PageTabs()>1 && Next.X>=48 && Next.X<643 && Next.Y>=149 && Next.Y<=186 && Clicked)
            {
                Panel=FMath::Clamp(FMath::FloorToInt((Next.X-48)*PageTabs()/595.),0,PageTabs()-1);
                First=Selected=0;
                State->Sound(6,.34f);
                return;
            }
            if(RedlinePage && Clicked)
            {
                // Pin the preview while the pointer crosses the other offers.
                if(VMRedlineShop::Confirm(Next,VX/Scale)) Choose(Selected);
                else if(const int Row=VMRedlineShop::Hit(Next); Row>=0 && Row<CountNow)
                {
                    PadActive=false;
                    Selected=Row;
                    State->Sound(6,.26f);
                }
                return;
            }
            const int32 Row=Screen==VM::Loot ?
                VMCacheLayout::Hit((MX-VX*.5f)/Scale,(MY-VY*.5f)/Scale) :
                Screen==VM::Bench?VMArmory::Hit(Panel,Next):
                (Next.X>=48 && Next.X<=643?FMath::FloorToInt((Next.Y-209)/52):INDEX_NONE);
            const bool Inspect=Screen==VM::Backpack && Panel;
            if(!RedlinePage && Screen!=VM::RouteMap && (Inspect?Clicked:Pointing) && Row>=0 && Row<9 && Row+First<Count())
            {
                PadActive=false;
                if(Vote>=0 && Row+First!=Vote) return;
                Selected=Row+First;
                if(Clicked && Screen==VM::Settings && Panel && VMControls::IsVolume(Selected) &&
                    Next.X>=VMControls::TrackLeft-10 && Next.X<=VMControls::TrackRight+10)
                {
                    SetLevel(VMControls::TrackValue(Next.X));
                    return;
                }
                // Keep a purchase pinned on the way to the confirmation button.
                if(Inspect){State->Sound(6,.26f);return;}
                if(Clicked){Choose(Selected);return;}
            }
        }
        else if(Step || Wheel) MenuPointer=FVMMenuPointer();
        if(ConfirmKey || Tap(EKeys::E))
        {
            // Don't spend points or rebind a control the player cannot see.
            if(Selected<First || Selected>=First+9) First=FMath::Clamp(Selected-4,0,FMath::Max(0,CountNow-9));
            else Choose(Selected);
        }
        return;
    }
    if(Kit.HP<=0){Modes.Reset(); View(Dt,0,0);return;}
    if(VMRange::Active(*State) && VMRange::Input(*this,*PC)) return;
    if(((Tap(EKeys::Enter) && !Binds.Contains(EKeys::Enter)) ||
        (Tap(EKeys::Gamepad_DPad_Right) && !PadBinds.Contains(EKeys::Gamepad_DPad_Right))) &&
        VMGate::Invited(*this))
    {
        Menu(State->Run.Departure()?VM::Departure:VM::RouteMap);
        return;
    }
    if(Pressed(VM::UseKey) && !VMRange::Active(*State)){Interact(); if(LastRoom!=State->Run.Serial) return;}
    if(Screen) return;
    bool Hub=State->Run.Stage==VM::Base;
    if(Hub && Tap(EKeys::Enter) && Near(3)) {Menu(VM::Launch);return;}
    float X=FMath::Clamp(float(Down(VM::Forward))-float(Down(VM::Backward))+MoveY,-1.f,1.f);
    float Y=FMath::Clamp(float(Down(VM::Right))-float(Down(VM::Left))+MoveX,-1.f,1.f);
    if(!Down(VM::FireKey)) BlockTrigger=false;
    bool Fire=!BlockTrigger && (Down(VM::FireKey)||Pressed(VM::FireKey));
    const bool Ctrl=Binds[VM::CrouchKey]==EKeys::C && !Binds.Contains(EKeys::LeftControl);
    const bool Shift=Binds[VM::SprintKey]==EKeys::LeftShift && !Binds.Contains(EKeys::RightShift);
    if(Energy<=.002f) Modes.CancelSprint();
    const auto Intent=Modes.Read(Dt,X,
        {Down(VM::SprintKey) || (Shift && PC->IsInputKeyDown(EKeys::RightShift)),Pressed(VM::SprintKey) || (Shift && Tap(EKeys::RightShift))},
        {Down(VM::CrouchKey) || (Ctrl && PC->IsInputKeyDown(EKeys::LeftControl)),Pressed(VM::CrouchKey) || (Ctrl && Tap(EKeys::LeftControl))},
        {Down(VM::AimKey),Pressed(VM::AimKey)},Tap(PadBinds[VM::CrouchKey]),GetCharacterMovement()->IsMovingOnGround(),Reload>0);
    const bool Dashed=(Intent.Dash || Pressed(VM::DashKey)) && TryDash(X,Y);
    const bool CrouchHeld=Intent.Crouch;
    const bool AimDown=Intent.Aim;
    const bool AimHeld=AimDown && !Casting() && Reload<=0 && Swing<=0;
    if(Reload>0) SprintDelay=0;
    else if(Fire) SprintDelay=.14f;
    if(!Fire || Reload>0 || Swing>0) HeldTrigger=false;
    const bool Fast=Intent.Sprint && SprintDelay<=0 && !Casting() && !bIsCrouched && Swing<=0 && Energy>(WantsSprint?.002f:.22f);
    if(Fast!=WantsSprint || AimHeld!=WantsScope)
    {
        WantsSprint=Fast;
        WantsScope=AimHeld;
        Stance(Fast,AimHeld);
    }
    Motion(Dt,Fast,AimHeld);
    if(CrouchHeld) Crouch(); else UnCrouch();
    if(GetCharacterMovement()->IsMovingOnGround()) Grace=.085f; else Grace-=Dt;
    if(Dashed) JumpBuffer=0;
    else if(Pressed(VM::JumpKey)) JumpBuffer=.12f; else JumpBuffer-=Dt;
    if(JumpBuffer>0 && Grace>0)
    {
        if(GetCharacterMovement()->IsFalling()) LaunchCharacter(FVector(0,0,575),false,true);
        else Jump();
        Grace=JumpBuffer=0;
    }
    else if(!Down(VM::JumpKey)) StopJumping();
    // Supply stick rotation in degrees per second before the common ADS
    // lens adjustment. Mouse sensitivity remains independent of the stick.
    const float Rate=Dt*StickRate/FMath::Max(.01f,Sens);
    View(Dt,DX+LookX*FMath::Abs(LookX)*Rate,DY+Modes.Pitch(LookY)*FMath::Abs(LookY)*Rate*.78f);
    AddMovementInput(GetActorForwardVector(),X);
    AddMovementInput(GetActorRightVector(),Y);
    FVector D=Eye->GetForwardVector();
    ReloadRetry=Reload>0 || Kit.Ammo>0?0:FMath::Max(0.f,ReloadRetry-Dt);
    auto RequestReload=[&]()
    {
        if(Reload>0 || Swing>0 || Casting() || ReloadRetry>0) return;
        Act(1,0,D);
        // Limit repeated reliable requests while waiting for the host's timer.
        ReloadRetry=.25f;
    };
    if(Pressed(VM::ReloadKey)) RequestReload();
    if(State->Run.Countdown>0) return;
    if(!Hub)
    {
        if(Pressed(VM::MeleeKey)) Act(2,0,D);
        if(Pressed(VM::CastKey) || (Binds[VM::CastKey]==EKeys::Q && !Binds.Contains(EKeys::G) && Tap(EKeys::G))) Act(3,0,D);
        if(Pressed(VM::SkillKey)) Act(4,0,D);
    }
    if(Fire && (HasAuthority()?FireTimer:LocalDelay)<=0 && Reload<=0 && Swing<=0)
    {
        if(Kit.Ammo<=0){RequestReload();return;}
        Act(0,0,D);
        RecoilShot();
        LocalDelay=VMHandling::AfterShot(LocalDelay,Kit.Period()*(Buff>0?.77f:1),HeldTrigger);
        HeldTrigger=true;
        State->Sound(Kit.Arm().Family,.54f,FMath::FRandRange(.94f,1.04f));
    }
}
void AVMPilot::Tell_Implementation(const FString& Text,int32 Cue)
{
    if(!Text.IsEmpty()){Notice=Text; MessageTime=2.15f;}
    if(Cue==8) Harm=1;
    if(State) State->Sound(Cue,.58f);
}
void AVMPilot::Confirm(float Amount,bool Critical,bool Kill)
{
    // Local response starts immediately. The damage receipts play one
    // sound per batch instead of one overlapping sound for each pellet.
    const bool SameBurst=HitMark==1;
    ShownDamage=SameBurst?ShownDamage+Amount:Amount;
    Crit=Critical || Kill || (SameBurst && Crit);
    HitMark=1;
}
