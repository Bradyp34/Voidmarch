#include "VMObjective.h"
#if !UE_BUILD_SHIPPING
#include "VMGame.h"
#include "VMNav.h"
#include "VMVisit.h"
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
        if(!N.Active || !Relevant(P,N)) continue;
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
    auto AlternateChecks=[&](const TArray<FNode>& Points)
    {
        if(R.World==0)
        {
            Place(Points[1].Pos);
            Step(S,3);
            if(R.Charge!=0) return false;
            for(int I=0;I<3;++I)
            {
                Place(Points[I].Pos);
                Step(S,1);
                const float Partial=R.Charge;
                FVMFoe& F=S->Foes.AddDefaulted_GetRef();
                F.HP=100; F.Arrival=1; F.Pos=Points[I].Pos;
                Step(S,3);
                if(R.Charge!=Partial || Nodes(S)[I].Tint!=VM::Red) return false;
                S->Foes.Reset();
                Step(S,2);
                if(R.ObjectiveStep!=I+1 || !Nodes(S)[I].Complete) return false;
            }
        }
        if(R.World==1)
        {
            for(const auto& N:Points)
            {
                Place(N.Pos-FVector(N.Halo+1,0,0));
                Strike(P,N);
                if(N.Halo<=0 || R.ObjectiveStep!=N.Id || InRange(P,N)) return false;
                Place(N.Pos-FVector(N.Halo-1,0,0));
                Strike(P,N);
            }
        }
        if(R.World==2)
        {
            for(int I:{1,0})
            {
                Place(Points[I].Pos);
                Step(S,.1f);
                if(P->Cargo!=I) return false;
                P->Kit.HP=0;
                Step(S,.1f);
                if(P->Cargo!=INDEX_NONE || !Nodes(S)[I].Active) return false;
                P->Kit.HP=100;
                Step(S,.1f);
                Place(Points[3-I].Pos);
                Step(S,.1f);
                if(P->Cargo!=I || Relevant(P,Points[3-I]) || !Relevant(P,Points[2+I])) return false;
                Place(Points[2+I].Pos);
                Step(S,.1f);
                if(P->Cargo!=INDEX_NONE || !Nodes(S)[2+I].Complete) return false;
            }
        }
        if(R.World==3)
        {
            Strike(P,Points[2]);
            if(R.ObjectiveStep) return false;
            for(int I=0;I<3;++I)
            {
                const auto Target=Nodes(S)[I];
                if(!Target.Active) return false;
                Place(Target.Pos-FVector(110,0,0));
                Melee(P,(Center(R,Target)-P->Origin()).GetSafeNormal());
            }
        }
        if(R.World==4)
        {
            for(int I:{2,2,0,1})
            {
                Place(Points[I].Pos);
                Step(S,120);
                if(R.ObjectiveTime!=0 || (I==2 && R.ObjectiveStep!=1)) return false;
            }
        }
        if(R.World==5)
        {
            int Sequence[5]={};
            for(int I=0;I<5;++I)
            {
                for(const auto& N:Nodes(S)) if(N.Active)
                {
                    Sequence[I]=N.Id;
                    Strike(P,N);
                }
                if(R.ObjectiveStep!=I+1 || (I<4 && R.Charge>=1)) return false;
            }
            if(Sequence[0]!=Sequence[4] || Sequence[1]!=Sequence[3]) return false;
        }
        return R.Charge==1 && R.ObjectiveMask==(R.World==2?3:7);
    };
    auto Check=[&](){
        for(bool Alt:{false,true})
        for(int32 World=0;World<6;++World)
        for(int32 Leg:{2,6,10})
        for(int32 Route:{0,1,2})
        {
            R.World=World; R.Leg=Leg; R.Route=Route;
            R.Seed=483404;
            R.VisitVersion=Alt?1:0;
            while(R.Seed<483504 && VMVisit::Alternate(R)!=Alt) ++R.Seed;
            if(VMVisit::Alternate(R)!=Alt || (Title(R)==Title(World))==Alt) return false;
            R.ResetEncounter();
            S->Level.Leg=Leg; S->Level.Route=Route;
            S->Level.VisitPlan=VMVisit::Plan(R);
            S->Level.Generate(R.Layout(),World,nullptr);
            const auto Points=Nodes(S);
            const int32 Expected=Alt?(World==2?4:3):(World==0?1:3);
            if(Points.Num()!=Expected || Title(R).IsEmpty() || Instruction(S,P).IsEmpty()) return false;
            for(const auto& A:Points)
            {
                if(!VMNav::Walkable(S->Level,A.Pos,A.Pos,45) || FMath::Abs(A.Pos.Z-S->Level.Floor(A.Pos))>1.) return false;
                for(const auto& B:Points) if(B.Id!=A.Id && FVector::Dist2D(A.Pos,B.Pos)<=A.Radius+B.Radius) return false;
            }
            ++Layouts;
            if(Leg!=2 || Route!=0) continue;
            if(Alt)
            {
                if(!AlternateChecks(Points)) return false;
                continue;
            }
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
    UE_LOG(LogTemp,Display,TEXT("VM OBJECTIVES verified %d/108 world=%d leg=%d route=%d seed=%d step=%d"),
        Layouts,R.World,R.Leg,R.Route,R.Seed,R.ObjectiveStep);
    return Ok;
}
}
#endif // !UE_BUILD_SHIPPING
