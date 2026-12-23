#include "VMGame.h"
#if !UE_BUILD_SHIPPING
#include "VMAbilityAudio.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/FileHelper.h"
#include "UnrealClient.h"

// Staged visual review only. For independent machines in a single world,
// TestAbilities -Squad separately exercises four real network processes.
bool VMAbilityReview(AVMState* S,AVMPilot* P,APlayerController* PC,int32 Step)
{
    if(S->GetNetMode()!=NM_Standalone || !S->Test) return false;
    const FString Dir=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Abilities"));
    static TWeakObjectPtr<AVMPilot> Allies[3];
    static int32 Before=0;
    const int32 Tick=Step-1, Scene=Tick/100, Frame=Tick%100;
    static const bool Operators=FParse::Param(FCommandLine::Get(),TEXT("VMOperatorCasts"));
    if(Tick>=(Operators?1600:1400)) return true;
    constexpr int32 Ids[]={0,1,2,3,4,5,6,7,22,23,24,25,6,6};
    const int32 Id=Operators?(Scene<2?Scene:Scene-2+VMAbility::TacticalBase):Ids[Scene];
    if(Tick==0)
    {
        IFileManager::Get().MakeDirectory(*Dir,true);
        for(int32 I=0;I<VMAbility::Count;++I)
            for(int32 Beat=0;Beat<4;++Beat)
            {
                if(Beat==1 && !VM::IsGrenade(VMAbility::PowerIndex(I))) continue;
                const auto PCM=VMAbility::RenderCue(I,Beat);
                const auto Bytes=MakeArrayView(reinterpret_cast<const uint8*>(PCM.GetData()),PCM.Num()*int32(sizeof(int16)));
                const FString File=Dir/FString::Printf(TEXT("Cue-%02d-%d.pcm"),I,Beat);
                if(PCM.IsEmpty() || !FFileHelper::SaveArrayToFile(Bytes,*File)) return false;
            }
        UE_LOG(LogTemp,Display,TEXT("VM REEL START %.6f"),S->GetWorld()->GetTimeSeconds());
        S->Pending=0;
        S->Run.Remaining=1;
        S->Foes.SetNum(1);
        P->FOV=95;
        P->Guard=0;
        P->WantsScope=P->WantsSprint=false;
    }
    const FVector Origin=P->GetActorLocation()-FVector(0,0,90);
    const bool Together=!Operators && Scene>=12;
    if(Operators && !Frame)
    {
        S->Foes.SetNum(Id==14?4:1);
        S->Run.Remaining=S->Foes.Num();
    }
    auto& F=S->Foes[0];
    if(!Frame)
    {
        Before=S->AbilityEvents;
        P->Shake=(!Operators && Scene==13)?0:1;
        P->Kit=FVMKit();
        P->Kit.Power=VMAbility::IsPower(Id)?VMAbility::PowerIndex(Id):0;
        P->Kit.Op=VMAbility::IsPower(Id)?0:Id-VMAbility::TacticalBase;
        if(Operators)
        {
            if(Id==1) P->Kit.Op=2;
            const auto& Op=VM::Ops[P->Kit.Op];
            P->Kit.Blade=Op.Blade;
            P->Kit.Gun=Op.Gun;
            if(Id>=8) P->Kit.Power=Op.Power;
            P->Kit.Ammo=P->Kit.MaxAmmo();
            P->FireTimer=P->Reload=0;
        }
        P->Kit.HP=P->Kit.MaxHP()-(Id==7 || Id==9?45:0);
        P->Skill=P->Grenade=P->Buff=P->Guard=P->CueTime=P->HitMark=0;
        F.Pos=Origin+FVector(610,0,0);
        F.Burn=F.Slow=0;
        F.ElementMarks=0;
        F.RecoilTravel=FVector::ZeroVector;
        F.Freeze=100;
        F.HP=F.MaxHP=2000;
        F.Shield=F.MaxShield=Id==1?850:0;
        F.Wait=90;
        F.Pattern=4; // Charge
        F.Source=F.Pos;
        F.Target=Origin;
        F.Attack=0;
        F.Arrival=1;
        F.Spent=0;
        if(Operators && Id==14)
        {
            for(int I=1;I<4;++I)
            {
                S->Foes[I]=F;
                S->Foes[I].Pos=Origin+FVector(620+70*I,I==1?-223:I==2?221:439,0);
            }
        }
        PC->SetControlRotation(FRotator(Id==0 || Id==23?-21.:Operators?-6.:-9.,0,0));
        if(Together) for(int32 I=0;I<3;++I)
        {
            if(!Allies[I].IsValid())
            {
                FActorSpawnParameters Params;
                Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
                const FVector Positions[]={FVector(238,-180,90),FVector(345,196,90),FVector(403,-236,90)};
                Allies[I]=S->GetWorld()->SpawnActor<AVMPilot>(Origin+Positions[I],FRotator(0,I==1?-26:26,0),Params);
            }
            auto* A=Allies[I].Get();
            if(!A) return false;
            A->State=S;
            A->Kit.Power=I+2;
            A->Kit.Op=I+1;
            A->Kit.Gun=I+1;
            A->Grenade=0;
        }
    }
    if(Together)
    {
        F.Attack=Frame<68?.06f+.009f*Frame:0;
        F.Source=Origin+FVector(610,0,0);
        F.Target=Origin;
    }
    if(Operators && Id>=8 && Frame>=9 && Frame<=25)
    {
        const double Aim=Id==12 || Id==15 || Id==14?-7.:-16.;
        PC->SetControlRotation(FRotator(FMath::Lerp(-6.,Aim,FMath::SmoothStep(9.,25.,double(Frame))),0,0));
    }
    if(Operators && Frame==6)
    {
        P->Act(0,0,P->Eye->GetForwardVector());
        P->Kick=1;
        P->Recovery+=P->Kit.Arm().Recoil/P->Kit.Stability();
    }
    if(Frame==(Operators && Id>=8?26:12))
    {
        P->Act(VMAbility::IsPower(Id)?3:4,0,P->Eye->GetForwardVector());
        if(Together) for(int32 I=0;I<3;++I)
        {
            if(!Allies[I].IsValid()) return false;
            auto* A=Allies[I].Get();
            const FVector Aim=Origin+FVector(580+I*60,(I-1)*156,8);
            A->UseSkill(3,(Aim-A->Origin()).GetSafeNormal());
        }
    }
    if(Frame%2)
        FScreenshotRequest::RequestScreenshot(Dir/FString::Printf(TEXT("%s-%04d.png"),Operators?TEXT("Pilot"):TEXT("Cast"),Tick/2),false,false);
    if(Frame==99)
    {
        const int32 Events=S->AbilityEvents-Before;
        UE_LOG(LogTemp,Display,TEXT("VM REEL scene=%d id=%d motion=%d events=%d"),Scene,Id,int32(P->Shake),Events);
        return Events==(Together?4:1);
    }
    return true;
}
#endif // !UE_BUILD_SHIPPING
