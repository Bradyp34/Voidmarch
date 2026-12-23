#include "VMGame.h"
#if !UE_BUILD_SHIPPING
#include "VMHandling.h"
#include "VMWeaponPose.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Misc/FileHelper.h"
#include "UnrealClient.h"

namespace VMArmory::ReloadAudio { TArray<int16> Render(int32 Family,int32 Beat); }

// Fixed 60 Hz. Two matching passes use the real rigs and authority actions.
// Pin the runner in the lane so the second camera can see the same arm motion
// throughout. The loopback test separately checks the replicated muzzle.
bool VMWeaponReview(AVMState* S,AVMPilot* P,APlayerController* PC,int32 Step,float Dt)
{
    constexpr int32 Frames=276;
    const int32 Tick=Step-1;
    if(Tick>=12*Frames) return true;
    const int32 Frame=Tick%Frames, Family=(Tick/Frames)%6;
    const bool Observer=Tick>=6*Frames;
    const FString Dir=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Armory"));
    static FVector Mark;
    if(Step==1)
    {
        IFileManager::Get().MakeDirectory(*Dir,true);
        S->Run.Stage=VM::Gate;
        S->Foes.Reset();
        Mark=P->GetActorLocation();
        if(auto* HUD=PC->GetHUD()) HUD->bShowHUD=false;
        P->FOV=95;
        P->Shake=1;
        P->Kit=FVMKit();
        P->Swing=P->Grenade=P->Buff=0;
    }
    if(Tick==6*Frames)
    {
        auto* Camera=S->GetWorld()->SpawnActor<ACameraActor>();
        if(!Camera) return false;
        const FVector Location=Mark+FVector(104,-151,59);
        Camera->SetActorLocationAndRotation(Location,(Mark+FVector(37,0,38)-Location).Rotation());
        Camera->GetCameraComponent()->SetFieldOfView(59.f);
        PC->SetViewTarget(Camera);
    }
    if(!Frame)
    {
        P->Kit.Gun=Family;
        P->Kit.Ammo=P->Kit.MaxAmmo();
        P->PitchKick=P->Recovery=P->Kick=P->FireTimer=P->Aim=0;
        PC->SetControlRotation(FRotator::ZeroRotator);
        if(!Observer) for(int32 Beat=0;Beat<4;++Beat)
        {
            // Export the original mono PCM for deterministic video mixing.
            const auto Clip=VMArmory::ReloadAudio::Render(Family,Beat);
            const auto Bytes=MakeArrayView(reinterpret_cast<const uint8*>(Clip.GetData()),Clip.Num()*int32(sizeof(int16)));
            if(!FFileHelper::SaveArrayToFile(Bytes,*(Dir/FString::Printf(TEXT("Cue-%d-%d.pcm"),Family,Beat)))) return false;
            UE_LOG(LogTemp,Display,TEXT("VM CUE %d %d %.6f"),Family,Beat,
                (Tick+128)/60.f+P->Kit.ReloadTime()*VMArmory::ReloadBeat(Family,Beat));
        }
    }
    P->SetActorLocation(Mark,false,nullptr,ETeleportType::TeleportPhysics);
    P->WantsSprint=Frame>=32 && Frame<62;
    P->WantsScope=Frame>=62 && Frame<128;
    P->Stance(P->WantsSprint,P->WantsScope);
    P->GetCharacterMovement()->Velocity=P->WantsSprint?FVector(740,0,0):FVector::ZeroVector;
    if(Observer) P->Body.Update(P,Dt);
    if(Frame>=100 && Frame<119 && P->FireTimer<=0)
    {
        P->HeldTrigger=Frame>100;
        P->Act(0,0,P->Eye->GetForwardVector());
        P->Kick=1;
        P->Recovery+=P->Kit.Arm().Recoil*.62f/P->Kit.Stability();
        if(!Observer) UE_LOG(LogTemp,Display,TEXT("VM DISCHARGE %d %.6f"),Family,Tick/60.f);
    }
    if(Frame==128) P->Act(1,0,P->Eye->GetForwardVector());
    if(Frame%2==1)
    {
        const FString Name=FString::Printf(TEXT("%s-%04d.png"),Observer?TEXT("Side"):TEXT("Eye"),(Tick%(6*Frames))/2);
        FScreenshotRequest::RequestScreenshot(Dir/Name,false,false);
    }
    if(Frame==96 && (!P->Weapon.SightVisible() || P->Aim<1)) return false;
    if(Frame==130 && (P->Kit.Ammo>=P->Kit.MaxAmmo() || P->Reload<=0)) return false;
    return Frame!=Frames-1 || (P->Reload==0 && P->Kit.Ammo==P->Kit.MaxAmmo() && P->Weapon.ContactError()<.01 &&
        (!Observer || P->Body.ContactError()<.01f));
}
#endif // !UE_BUILD_SHIPPING
