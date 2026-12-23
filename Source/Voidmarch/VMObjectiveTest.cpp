#include "VMObjective.h"
#if !UE_BUILD_SHIPPING
#include "VMGame.h"
#include "VMNav.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace VMObjective
{
// The accelerated campaign keeps its own ammo and shot accounting. Exercise
// the real combat contacts without carrying test trigger pulls into that ledger.
void DriveTest(AVMState* S,AVMPilot* P)
{
    static const bool Planets=FParse::Param(FCommandLine::Get(),TEXT("VMPlanetTest")) &&
        FParse::Param(FCommandLine::Get(),TEXT("VMNetCheck"));
    if((!S->Test && !Planets) || !S->HasAuthority() || S->Run.Charge>=1) return;
    const auto Targets=Nodes(S);
    for(const auto& N:Targets)
    {
        if(!N.Active || (S->Run.World==2 && ((N.Id==2)!=(P->Cargo>=0)))) continue;
        const bool Aim=S->Run.World==1 || S->Run.World==3 || S->Run.World==5;
        FVector A=N.Pos;
        if(Aim) A.X-=120;
        A.Z=S->Level.Floor(A)+92;
        P->GetCharacterMovement()->StopMovementImmediately();
        P->SetActorLocation(A,false,nullptr,ETeleportType::TeleportPhysics);
        if(!Aim) return;
        TGuardValue<FVMKit> Restore(P->Kit,P->Kit);
        TGuardValue<float> Timer(P->FireTimer,0),Swing(P->Swing,0),Reload(P->Reload,0);
        P->Kit.Ammo=P->Kit.MaxAmmo();
        FVector D=(Center(S->Run,N)-P->Origin()).GetSafeNormal();
        if(S->Run.World==3) P->UseSkill(2,D);
        else P->Shoot(D);
        return;
    }
}

bool Test(AVMState* S,AVMPilot* P)
{
    if(!S->Test || S->GetNetMode()!=NM_Standalone || !P->State) return false;
    TGuardValue<FVMRun> SaveRun(S->Run,FVMRun{});
    TGuardValue<FVMLevel> SaveLevel(S->Level,FVMLevel{});
    TGuardValue<TArray<FVMFoe>> SaveFoes(S->Foes,TArray<FVMFoe>{});
    TGuardValue<FVMKit> SaveKit(P->Kit,FVMKit{});
    TGuardValue<float> Mute(P->Volume,0),NoticeTime(P->MessageTime,0);
    TGuardValue<FString> Message(P->Notice,FString{});
    TGuardValue<int32> SaveCargo(P->Cargo,INDEX_NONE);
    const FVector Start=P->GetActorLocation();
    auto Place=[&](FVector Foot){P->SetActorLocation(Foot+FVector(0,0,92),false,nullptr,ETeleportType::TeleportPhysics);};
    auto& R=S->Run;
    R.Stage=VM::Fight;
    int32 Layouts=0;
    auto Check=[&](){
        for(int32 World=0;World<6;++World)
        for(int32 Leg:{2,6,10})
        for(int32 Route:{0,1,2})
        {
            R.World=World; R.Leg=Leg; R.Route=Route;
            R.Seed=483404;
            R.ResetEncounter();
            S->Level.Leg=Leg; S->Level.Route=Route;
            S->Level.Generate(R.Layout(),World,nullptr);
            const auto Points=Nodes(S);
            if(Points.Num()!=(World==0?1:3) || Title(World).IsEmpty() || Instruction(S,P).IsEmpty()) return false;
            for(const auto& A:Points)
            {
                if(!VMNav::Walkable(S->Level,A.Pos,A.Pos,45) || FMath::Abs(A.Pos.Z-S->Level.Floor(A.Pos))>1.) return false;
                for(const auto& B:Points) if(B.Id!=A.Id && FVector::Dist2D(A.Pos,B.Pos)<=A.Radius+B.Radius) return false;
            }
            ++Layouts;
            if(Leg!=2 || Route!=0) continue;
            Place(Points[0].Pos);
            if(World==0)
            {
                FVMFoe& F=S->Foes.AddDefaulted_GetRef();
                F.HP=100; F.Arrival=1; F.Pos=Points[0].Pos;
                Step(S,.1f);
                if(R.Charge!=0) return false;
                S->Foes.Reset();
                Step(S,.1f);
                if(R.Charge<=0 || R.Charge>=1) return false;
            }
            if(World==1)
            {
                R.Countdown=2;
                Strike(P,Points[0]);
                if(R.ObjectiveStep!=0) return false;
                R.Countdown=0;
                Strike(P,Points[2]);
                Strike(P,Points[2]);
                if(R.ObjectiveStep!=1 || R.ObjectiveMask!=4) return false;
            }
            if(World==2)
            {
                Step(S,.1f);
                if(P->Cargo!=0 || R.Charge!=0) return false;
                P->Kit.HP=0;
                Step(S,.1f);
                if(P->Cargo!=INDEX_NONE || !Nodes(S)[0].Active) return false;
                P->Kit.HP=100;
            }
            if(World==3)
            {
                Place(Points[0].Pos-FVector(380,0,0));
                Melee(P,FVector::ForwardVector);
                Place(Points[0].Pos-FVector(115,0,0));
                Melee(P,-FVector::ForwardVector);
                if(R.ObjectiveStep) return false;
            }
            if(World==4)
            {
                Place(Points[1].Pos);
                Step(S,.1f);
                if(R.Charge!=0) return false;
                Place(Points[0].Pos);
                Step(S,.1f);
                if(R.ObjectiveTime<=0 || R.ObjectiveStep!=1) return false;
                Step(S,R.ObjectiveTime+.1f);
                if(R.Charge!=0 || R.ObjectiveTime!=0 || R.ObjectiveMask!=0) return false;
            }
            if(World==5)
            {
                for(const auto& N:Points) if(N.Active) Strike(P,N);
                if(R.ObjectiveStep!=1) return false;
                for(const auto& N:Nodes(S)) if(!N.Complete && !N.Active) Strike(P,N);
                if(R.ObjectiveStep!=0 || R.Charge!=0 || R.ObjectiveMask) return false;
            }
        }
        return true;
    };
    const bool Ok=Check();
    P->SetActorLocation(Start,false,nullptr,ETeleportType::TeleportPhysics);
    UE_LOG(LogTemp,Display,TEXT("VM OBJECTIVES verified %d/54 world=%d leg=%d route=%d"),Layouts,R.World,R.Leg,R.Route);
    return Ok;
}
}
#endif // !UE_BUILD_SHIPPING
