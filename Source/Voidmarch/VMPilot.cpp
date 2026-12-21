#include "VMGame.h"
#include "VMesh.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"

AVMPilot::AVMPilot()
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
    Eye->PostProcessSettings.bOverride_MotionBlurAmount=true;
    Eye->PostProcessSettings.MotionBlurAmount=0;
    Eye->PostProcessSettings.bOverride_VignetteIntensity=true;
    Eye->PostProcessSettings.VignetteIntensity=.27f;
    Eye->PostProcessSettings.bOverride_BloomIntensity=true;
    Eye->PostProcessSettings.BloomIntensity=.32f;
    auto* M=GetCharacterMovement();
    M->MaxWalkSpeed=600;
    M->MaxAcceleration=5100;
    M->BrakingDecelerationWalking=3600;
    M->GroundFriction=7.2f;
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
    DOREPLIFETIME(AVMPilot,Grenade); DOREPLIFETIME(AVMPilot,Skill);
    DOREPLIFETIME(AVMPilot,Buff); DOREPLIFETIME(AVMPilot,Guard);
    DOREPLIFETIME(AVMPilot,Energy); DOREPLIFETIME(AVMPilot,Revive);
    DOREPLIFETIME(AVMPilot,Swing); DOREPLIFETIME(AVMPilot,Sprinting);
    DOREPLIFETIME(AVMPilot,Scoped); DOREPLIFETIME(AVMPilot,Rush);
}
void AVMPilot::BeginPlay()
{
    Super::BeginPlay();
    State=GetWorld()->GetGameState<AVMState>();
}
void AVMPilot::FaceStart_Implementation()
{
    if(Controller) Controller->SetControlRotation(FRotator::ZeroRotator);
    SetActorRotation(FRotator::ZeroRotator);
    PitchKick=Recovery=Aim=Kick=LocalDelay=RunAlpha=Land=0;
    WantsSprint=WantsScope=false;
    BlockTrigger=true;
    Harm=MessageTime=HitMark=0;
    UnCrouch();
    Menu(VM::None);
}
void AVMPilot::Landed(const FHitResult& HitResult)
{
    Land=FMath::Clamp(-GetVelocity().Z/730.f,.2f,1.f);
    if(IsLocallyControlled() && State) State->Sound(12,.37f);
    Super::Landed(HitResult);
}
FVector AVMPilot::Origin() const
{
    if(IsLocallyControlled()) return Eye->GetComponentLocation();
    return GetActorLocation()+FVector(0,0,bIsCrouched?40:68);
}
void AVMPilot::Tick(float Dt)
{
    Super::Tick(Dt);
    if(!State) State=GetWorld()->GetGameState<AVMState>();
    if(!State || State->Seen<0) return;
    if(!IsLocallyControlled()) Body.Update(this,Dt);
    Dt=FMath::Min(Dt,.08f);
    const bool bFreeze=IsLocallyControlled() && GetNetMode()==NM_Standalone && Screen!=VM::None;
    if(HasAuthority() && !bFreeze) Drive(Dt);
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
        Identify(Participant);
    }
    if(LastRoom!=State->Seen || LastStage!=State->Run.Stage)
    {
        if(LastRoom!=State->Seen || State->Run.Stage>=VM::Lost || Screen==VM::Loot) Menu(VM::None);
        LastRoom=State->Seen; LastStage=State->Run.Stage;
    }
    if(!SawTitle)
    {
        SawTitle=true;
        TArray<FKey> Loaded;
        for(int32 I=0;I<VM::BindCount;I++)
        {
            FString Key;
            if(!GConfig->GetString(TEXT("Voidmarch"),*FString::Printf(TEXT("Key%d"),I),Key,GGameUserSettingsIni)) break;
            FKey Candidate{FName(*Key)};
            if(!Candidate.IsValid() || Loaded.Contains(Candidate)) break;
            Loaded.Add(Candidate);
        }
        if(Loaded.Num()==VM::BindCount && !State->Test) Binds=MoveTemp(Loaded);
        GConfig->GetFloat(TEXT("Voidmarch"),TEXT("Sensitivity"),Sens,GGameUserSettingsIni);
        GConfig->GetFloat(TEXT("Voidmarch"),TEXT("Sound"),Volume,GGameUserSettingsIni);
        GConfig->GetFloat(TEXT("Voidmarch"),TEXT("FieldOfView"),FOV,GGameUserSettingsIni);
        GConfig->GetFloat(TEXT("Voidmarch"),TEXT("Motion"),Shake,GGameUserSettingsIni);
        if(auto* Settings=UGameUserSettings::GetGameUserSettings())
        {
            bool CustomRate=false;
            if(!State->Test && GConfig->GetBool(TEXT("Voidmarch"),TEXT("CustomRate"),CustomRate,GGameUserSettingsIni) && CustomRate)
                IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS"))->Set(Settings->GetFrameRateLimit(),ECVF_SetByCode);
            else if(!State->Test) Settings->SetFrameRateLimit(120.f);
        }
        if(GetNetMode()==NM_Standalone && State->Run.Stage==VM::Base && !FParse::Param(FCommandLine::Get(),TEXT("VMNetCheck"))) Menu(VM::Title);
    }
    const int32 VisualKey=Kit.Gun+32*(Kit.Blade+5*(Kit.Power+8*Kit.Coat));
    if(Rendered!=VisualKey)
    {
        Rendered=VisualKey;
        Weapon.Build(Eye,Kit.Gun,Kit.Blade,Kit.Power,Kit.Coat);
    }
    MessageTime-=Dt;
    Harm=FMath::Max(0.f,Harm-Dt*2.5f);
    HitMark=FMath::Max(0.f,HitMark-Dt*4.f);
    LocalDelay=FMath::Max(-.009f,LocalDelay-Dt);
    if(!Auto) ReadInput(Dt,PC); else View(Dt,0,0);
    Showcase(Dt);
}
void AVMPilot::View(float Dt,float DX,float DY)
{
    auto Ease=[Dt](float V,float Target,float Rate){return FMath::Lerp(V,Target,1.f-FMath::Exp(-Dt*Rate));};
    const bool bAds=WantsScope && Reload<=0 && Swing<=0 && Screen==VM::None && Kit.HP>0;
    Aim=FMath::Clamp(Aim+Dt*(bAds?(Kit.Arm().Family==2?4.6f:5.75f):-7.f),0.f,1.f);
    const float Blend=Aim*Aim*(3-2*Aim);
    const bool bGround=GetCharacterMovement()->IsMovingOnGround();
    const float Walk=FMath::Min(1.f,float(GetVelocity().Size2D())/570.f);
    RunAlpha=Ease(RunAlpha,WantsSprint && bGround && !bAds?Walk:0,13);
    Land=Ease(Land,0,13);
    PitchKick=Ease(PitchKick,Recovery,35);
    Recovery=Ease(Recovery,0,9);
    Kick=Ease(Kick,0,19);
    const float Zoom=Kit.Arm().Family==2?53:71;
    const float Factor=FMath::Lerp(1.f,Zoom/FOV*.91f,Blend);
    auto Control=Controller->GetControlRotation().GetNormalized();
    Control.Yaw+=DX*Sens*Factor;
    Control.Pitch=FMath::Clamp(Control.Pitch+DY*Sens*Factor,-86.,86.);
    Control.Roll=0;
    Controller->SetControlRotation(Control);
    SetActorRotation(FRotator(0,Control.Yaw,0));
    const float Side=FVector::DotProduct(GetActorRightVector(),GetVelocity())/670;
    const float Bob=(1-Blend)*Shake*(bGround?Walk:0);
    Stride+=Dt*(8+RunAlpha*3)*Walk;
    // Cancel the instant capsule resize, then move the camera continuously.
    if(WasDown!=bool(bIsCrouched))
    {
        EyeHeightSmooth+=bIsCrouched?32:-32;
        WasDown=bIsCrouched;
    }
    EyeHeightSmooth=Ease(EyeHeightSmooth,Kit.HP<=0?-42.f:bIsCrouched?40.f:68.f,16);
    FVector V(0,0,EyeHeightSmooth);
    V.Z+=.12f*Bob*FMath::Sin(2*Stride)-Land*.7f*Shake*(1-Blend);
    Eye->SetRelativeLocation(V);
    Eye->SetWorldRotation(FRotator(Control.Pitch+PitchKick,Control.Yaw,Side*-.83f*(1-Blend)*Shake));
    Eye->SetFieldOfView(FMath::Lerp(FOV+RunAlpha*5.f*Shake,Zoom,Blend));
    Weapon.Animate(Dt,Blend,bGround?Walk:0,Side,RunAlpha,DX*Sens/Dt,DY*Sens/Dt,Kick,
        Reload>0?1-Reload/Kit.ReloadTime():0,Swing>0?1-Swing/.52f:0,Land,VMArmory::CastProgress(Grenade,Kit.Power));
    if(bGround && Walk>.33f)
    {
        Foot-=Dt;
        if(Foot<=0){State->Sound(12,.135f,FMath::FRandRange(.87f,1.14f)); Foot=.346f-.085f*RunAlpha;}
    }
}
void AVMPilot::Motion(float Dt,bool Running,bool Aiming)
{
    auto* M=GetCharacterMovement();
    float Speed=VM::Ops[Kit.Op].Speed;
    if(Rush>0) Speed*=1.27f;
    if(Buff>0 && (Kit.Op==2 || Kit.Op==3 || Kit.Op==9)) Speed*=1.23f;
    if(Kit.HP<=0 || State->Run.Stage>=VM::Lost) Speed=0;
    const int32 Planet=State->Run.World;
    M->GravityScale=Planet==1?1.05f:Planet==4?1.23f:1.64f;
    M->GroundFriction=Planet==3?4.65f:7.2f;
    M->MaxWalkSpeed=Speed*(Aiming?349.f:Running?926.f:620.f);
    M->MaxWalkSpeedCrouched=Speed*(Aiming?221.f:330.f);
}
void AVMPilot::Stance_Implementation(bool Fast,bool Ads)
{
    Scoped=Ads && Reload<=0 && Swing<=0;
    Sprinting=Fast && Energy>.03f && !Scoped;
}
void AVMPilot::Drive(float Dt)
{
    auto Dec=[Dt](float& V){V=FMath::Max(0.f,V-Dt);};
    Dec(Grenade); Dec(Skill); Dec(Buff); Dec(Guard); Dec(Swing); Dec(Rush);
    FireTimer=FMath::Max(-.25f,FireTimer-Dt);
    if(Reload>0)
    {
        const float Old=Reload;
        Dec(Reload);
        if(Reload<=0) Kit.Ammo=Kit.MaxAmmo();
        if(Old>Kit.ReloadTime()*.24f && Reload<=Kit.ReloadTime()*.24f) Tell(TEXT(""),14);
    }
    if(Sprinting && GetVelocity().Size2D()>300)
    {
        Energy=FMath::Max(0.f,Energy-Dt/5.5f);
        if(Energy<=0) Sprinting=false;
    } else Energy=FMath::Min(1.f,Energy+Dt*(Kit.Op==2?.5f:.31f));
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
    auto Down=[PC](FKey K){return PC->IsInputKeyDown(K);};
    auto Tap=[PC](FKey K){return PC->WasInputKeyJustPressed(K);};
    if(AwaitRelease)
    {
        if(!Down(EKeys::Enter) && !Down(EKeys::E) && !Down(EKeys::LeftMouseButton)) AwaitRelease=false;
        return;
    }
    if(ReadBind(PC)) return;
    bool Back=Tap(EKeys::Escape) || Tap(EKeys::P);
    if(State->Run.Stage>=VM::Lost)
    {
        if(Tap(EKeys::Enter) || Tap(EKeys::M))
        {
            Act(90,0,FVector::ForwardVector);
            if(Tap(EKeys::M) && IsLocallyControlled() && HasAuthority()) {LastRoom=State->Seen;LastStage=State->Run.Stage;Menu(VM::Title);}
        }
        return;
    }
    if(PC->WasInputKeyJustReleased(Binds[VM::UseKey])) Act(8,0,FVector::ForwardVector);
    if(Back)
    {
        if(Screen==VM::Keys) { Menu(VM::Settings); Selected=6; }
        else if(Screen==VM::Settings) Menu(FromPage);
        else if(Screen!=VM::Title) Menu(Screen?VM::None:VM::Pause);
        return;
    }
    if(Tap(EKeys::I) && (Screen==VM::None || Screen==VM::Backpack) && State->Run.Stage!=VM::Base)
    {Menu(Screen?VM::None:VM::Backpack);return;}
    if(Screen!=VM::None)
    {
        int32 CountNow=Count();
        int32 Step=int32(Tap(EKeys::S)||Tap(EKeys::Down)||Tap(EKeys::MouseScrollDown))-int32(Tap(EKeys::W)||Tap(EKeys::Up)||Tap(EKeys::MouseScrollUp));
        if(Step){Selected=(Selected+Step+CountNow)%CountNow; State->Sound(6,.26f);}
        if(PageTabs()>1 && (Tap(EKeys::Tab)||Tap(EKeys::Left)||Tap(EKeys::Right)))
        {Panel=(Panel+(Tap(EKeys::Left)?PageTabs()-1:1))%PageTabs(); First=Selected=0; State->Sound(6,.34f);}
        FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine};
        for(int I=0;I<9;I++) if(Tap(Keys[I]) && I+First<CountNow){Choose(I+First);return;}
        int32 VX=0,VY=0;
        float MX=0,MY=0;
        PC->GetViewportSize(VX,VY);
        float Scale=FMath::Min(VX/1440.f,VY/810.f);
        if(PC->GetMousePosition(MX,MY) && Scale>0)
        {
            FVector2D Next(MX/Scale,MY/Scale);
            if(PageTabs()>1 && Next.X>=48 && Next.X<643 && Next.Y>=149 && Next.Y<=186 && Tap(EKeys::LeftMouseButton))
            {
                Panel=FMath::Clamp(FMath::FloorToInt((Next.X-48)*PageTabs()/595.),0,PageTabs()-1);
                First=Selected=0;
                State->Sound(6,.34f);
                return;
            }
            int32 Row=FMath::FloorToInt((Next.Y-209)/52);
            if(Next.X>=48 && Next.X<=643 && Row>=0 && Row<9 && Row+First<Count()
                && (Tap(EKeys::LeftMouseButton) || (Cursor.X>=0 && !Next.Equals(Cursor,.2))))
            {
                Selected=Row+First;
                if(Tap(EKeys::LeftMouseButton)){Choose(Selected);return;}
            }
            Cursor=Next;
        }
        First=FMath::Clamp(First,FMath::Max(0,Selected-8),Selected);
        if(Tap(EKeys::Enter)||Tap(EKeys::E)) Choose(Selected);
        return;
    }
    if(Kit.HP<=0){View(Dt,0,0);return;}
    if(Tap(Binds[VM::UseKey])){Interact(); if(LastRoom!=State->Run.Serial) return;}
    if(Screen) return;
    bool Hub=State->Run.Stage==VM::Base;
    if(Hub && Tap(EKeys::Enter) && Near(3)) {Menu(VM::Launch);return;}
    float X=float(Down(Binds[VM::Forward]))-float(Down(Binds[VM::Backward]));
    float Y=float(Down(Binds[VM::Right]))-float(Down(Binds[VM::Left]));
    if(!Down(Binds[VM::FireKey])) BlockTrigger=false;
    bool Fire=!Hub && !BlockTrigger && (Down(Binds[VM::FireKey])||Tap(Binds[VM::FireKey]));
    bool AimHeld=Down(Binds[VM::AimKey]) && Reload<=0 && Swing<=0;
    bool Fast=(Down(Binds[VM::SprintKey])||(!Binds.Contains(EKeys::RightShift) && Down(EKeys::RightShift))) && X>.1f && !Fire && !AimHeld && Energy>(WantsSprint?.002f:.22f) && !bIsCrouched;
    if(Fast!=WantsSprint || AimHeld!=WantsScope)
    {
        WantsSprint=Fast;
        WantsScope=AimHeld;
        Stance(Fast,AimHeld);
    }
    Motion(Dt,Fast,AimHeld);
    if((!Binds.Contains(EKeys::LeftControl) && Down(EKeys::LeftControl))||Down(Binds[VM::CrouchKey])) Crouch(); else UnCrouch();
    if(GetCharacterMovement()->IsMovingOnGround()) Grace=.085f; else Grace-=Dt;
    if(Tap(Binds[VM::JumpKey])) JumpBuffer=.12f; else JumpBuffer-=Dt;
    if(JumpBuffer>0 && Grace>0)
    {
        if(GetCharacterMovement()->IsFalling()) LaunchCharacter(FVector(0,0,575),false,true);
        else Jump();
        Grace=JumpBuffer=0;
    }
    else if(!Down(Binds[VM::JumpKey])) StopJumping();
    float DX,DY;
    PC->GetInputMouseDelta(DX,DY);
    View(Dt,DX,DY);
    AddMovementInput(GetActorForwardVector(),X);
    AddMovementInput(GetActorRightVector(),Y);
    if(Hub) return;
    FVector D=Eye->GetForwardVector();
    if(Tap(Binds[VM::ReloadKey])) Act(1,0,D);
    if(State->Run.Countdown>0) return;
    if(Tap(Binds[VM::MeleeKey])) Act(2,0,D);
    if(Tap(Binds[VM::CastKey]) || (!Binds.Contains(EKeys::G) && Tap(EKeys::G))) Act(3,0,D);
    if(Tap(Binds[VM::SkillKey])) Act(4,0,D);
    if(Fire && LocalDelay<=0 && Reload<=0 && Swing<=0)
    {
        if(Kit.Ammo<=0){Act(1,0,D);return;}
        Act(0,0,D);
        Kick=1;
        Recovery+=Kit.Arm().Recoil*(1-.38f*Aim)/Kit.Stability();
        LocalDelay+=Kit.Period()*(Buff>0?.77f:1);
        State->Sound(Kit.Arm().Family,.54f,FMath::FRandRange(.94f,1.04f));
    }
}
void AVMPilot::Tell_Implementation(const FString& Text,int32 Cue)
{
    if(!Text.IsEmpty()){Notice=Text; MessageTime=2.15f;}
    if(Cue==8) Harm=1;
    if(State) State->Sound(Cue,.58f);
}
void AVMPilot::Confirm_Implementation(float Amount,bool Critical,bool Kill)
{
    HitMark=1; Crit=Critical || Kill; ShownDamage=Amount;
    if(State) State->Sound(Kill?10:9,Kill?.51f:.22f,Critical?1.35f:1);
}
