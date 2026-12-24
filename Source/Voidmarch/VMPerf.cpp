#include "VMGame.h"
#if !UE_BUILD_SHIPPING
#include "Components/BoxComponent.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "RenderTimer.h"
#include "Misc/FileHelper.h"

// Fixed simulation steps, measured wall time. Record in memory to keep disk
// logging out of the measured loop. Thread and GPU counters are asynchronous.
void VMPerf(AVMState* S)
{
    if(S->GetNetMode()!=NM_Standalone) return;
    auto Crew=S->Team();
    if(Crew.Num()!=1 || !Crew[0]->SawTitle || !Crew[0]->State) return;
    auto* P=Crew[0];
    auto* PC=Cast<APlayerController>(P->GetController());
    if(!PC) return;
    static int Frame=-90,Failures=0,Actors=0,Boxes=0;
    static FString CSV=TEXT("room,step,phase,wall,game,render,gpu,rebuild,rss,peak,actors,boxes,effects,live,shots\n");
    static double Last=0,Build=0;
    static uint64 Resident=0,Peak=0;
    constexpr int Duration=300;
    constexpr int Rooms=12;
    const double Now=FPlatformTime::Seconds();
    if(Frame>=1)
    {
        const int Prev=(Frame-1)%Duration;
        const bool Boss=((Frame-1)/Duration)%2==1;
        const TCHAR* Phase=Prev==0?TEXT("load"):Prev<12?TEXT("gate"):Prev<100?TEXT("arrivals"):
            Prev<250?(Boss?TEXT("boss"):TEXT("fire")):TEXT("loot");
        CSV+=FString::Printf(TEXT("%d,%d,%s,%.4f,%.4f,%.4f,%.4f,%.4f,%llu,%llu,%d,%d,%d,%d,%d\n"),
            (Frame-1)/Duration+1,Prev,Phase,1000*(Now-Last),FPlatformTime::ToMilliseconds(GGameThreadTime),
            FPlatformTime::ToMilliseconds(GRenderThreadTime),FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()),
            Build,Resident,Peak,Actors,Boxes,S->Effects.Num(),S->Run.Remaining-S->Pending,P->Kit.Shots);
    }
    Last=Now;
    Build=0;
    if(Frame>=Rooms*Duration)
    {
        const FString File=FPaths::ProjectSavedDir()/TEXT("Frames.csv");
        if(!FFileHelper::SaveStringToFile(CSV,*File,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)) ++Failures;
        UE_LOG(LogTemp,Display,TEXT("VM PERF COMPLETE rooms=%d shots=%d errors=%d"),Rooms,P->Kit.Shots,Failures);
        FPlatformMisc::RequestExitWithStatus(false,Failures?2:0);
        return;
    }
    P->Auto=true;
    P->Guard=60;
    if(Frame<0)
    {
        if(Frame==-90)
        {
            CSV.Reserve(500000);
            P->Menu(VM::None);
            S->Run.Seed=483404;
            FParse::Value(FCommandLine::Get(),TEXT("VMSeed="),S->Run.Seed);
            S->Run.VisitVersion=FVMRun::CurrentVisit;
            S->Run.Itinerary=VMTravel::Roll(S->Run.Seed);
        }
        ++Frame;
        return;
    }
    const int Room=Frame/Duration,Step=Frame%Duration;
    if(Step==0)
    {
        P->Menu(VM::None);
        S->Run.World=(Room/2)%3*2;
        S->Run.Elapsed=0;
        S->RunClock=0;
        const double Start=FPlatformTime::Seconds();
        S->Run.ChoiceBits=(3<<2)|(3<<8);
        S->SetRoom(Room%2?6:5,Room%2?3:2,false);
        Build=1000*(FPlatformTime::Seconds()-Start);
        S->Run.Countdown=.2f;
        TInlineComponentArray<UBoxComponent*> Colliders(S);
        Boxes=Colliders.Num();
        const int Expected=1+S->Level.Solids.Num()+S->Level.Roofs.Num()+S->Level.Grades.Num();
        if(Boxes!=Expected || S->Effects.Num() || S->Markers.Num() || S->Thrown.Num() || S->Puppets.Num()) ++Failures;
        for(auto* C:Colliders) if(!C->IsRegistered() || !C->IsCollisionEnabled()) ++Failures;
    }
    if(Step==12 || Step==240 || Step==299)
    {
        Actors=0;
        for(TActorIterator<AActor> It(S->GetWorld());It;++It) ++Actors;
        const auto Mem=FPlatformMemory::GetStats();
        Resident=Mem.UsedPhysical; Peak=Mem.PeakUsedPhysical;
    }
    if(Step==12){S->Run.Countdown=0; S->Run.WaveBand=3;}
    if(Step==100 && S->RoomMesh) ++Failures;
    if(Step>=100 && Step<250)
    {
        P->HeldTrigger=true;
        if(P->Kit.Ammo==0) P->Kit.Ammo=P->Kit.MaxAmmo();
        FVector Aim=PC->GetControlRotation().Vector();
        for(const auto& F:S->Foes) if(F.HP>0)
        {
            Aim=(F.Pos+FVector(0,0,60*F.Size())-P->Origin()).GetSafeNormal();
            break;
        }
        PC->SetControlRotation(Aim.Rotation());
        P->Shoot(Aim);
    }
    if(Step==250)
    {
        P->HeldTrigger=false;
        S->Pending=0;
        for(auto& F:S->Foes) F.HP=0;
        S->Run.Remaining=0;
        S->Grant();
        P->Menu(VM::Loot);
        if(!P->Kit.Shots) ++Failures;
    }
    if(Step==284 && (Room%3)==2) GEngine->ForceGarbageCollection(true);
    ++Frame;
}
#endif
