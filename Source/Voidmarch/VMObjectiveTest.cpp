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
        const int32 Dest=S->Run.Destination();
        const bool Aim=Shootable(S->Run) || Dest==3;
        FVector A=N.Pos;
        if(Aim) A.X-=120;
        if(Dest==7 && S->Run.ObjectiveStep%2) A=S->Level.Start;
        A.Z=S->Level.Floor(A)+(Dest==6?170:92);
        P->GetCharacterMovement()->StopMovementImmediately();
        P->SetActorLocation(A,false,nullptr,ETeleportType::TeleportPhysics);
        if(!Aim) return;
        TGuardValue<FVMKit> Restore(P->Kit,P->Kit);
        TGuardValue<float> Timer(P->FireTimer,0),Swing(P->Swing,0),Reload(P->Reload,0);
        P->Kit.Ammo=P->Kit.MaxAmmo();
        FVector D=(Center(S->Run,N)-P->Origin()).GetSafeNormal();
        if(Dest==3) P->UseSkill(2,D);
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
    auto CaptureCheck=[&](const FNode& N,float Seconds)
    {
        Place(N.Pos);
        if(!Instruction(S,P).Contains(FString::Printf(TEXT("%.1f s"),Seconds))) return false;
        FVMFoe F;
        F.Pos=N.Pos;
        F.HP=100;
        if(Contests(S,F,N)) return false; // Still arriving.
        F.Arrival=1;
        F.Pos.Z+=160;
        if(Contests(S,F,N)) return false;
        F.Pos=N.Pos+FVector(100,0,0);
        F.Pos.Z=S->Level.Floor(F.Pos);
        if(!Contests(S,F,N)) return false;
        S->Level.Solids.Emplace(N.Pos+FVector(35,-40,-200),N.Pos+FVector(65,40,200));
        const bool ThroughWall=Contests(S,F,N);
        S->Level.Solids.Pop(EAllowShrinking::No);
        if(ThroughWall) return false;

        // Freezing just one blocker cannot clear a crowded pad. Freezing
        // both starts the clock. A thaw pauses it without losing progress.
        const float Before=R.Charge;
        F.Pos=N.Pos;
        F.Freeze=1;
        S->Foes.Add(F);
        F.Freeze=0;
        F.RootTime=2;
        S->Foes.Add(F);
        Step(S,.25f);
        if(R.Charge!=Before || !FMath::IsNearlyEqual(R.ObjectiveTime,Seconds,.0001f) ||
            Nodes(S)[N.Id].Tint!=VM::Red || !Instruction(S,P).Contains(TEXT("Freeze"))) return false;
        S->Foes[1].Freeze=1;
        Step(S,.5f);
        const float Partial=R.Charge;
        if(Partial<=Before || R.ObjectiveTime!=0 || Nodes(S)[N.Id].Tint!=VM::Mint ||
            Instruction(S,P).Contains(TEXT("Freeze"))) return false;
        S->Foes[0].Freeze=0;
        Step(S,3);
        if(R.Charge!=Partial || !FMath::IsNearlyEqual(R.ObjectiveTime,Seconds-.5f,.0001f) ||
            !Instruction(S,P).Contains(FString::Printf(TEXT("%.1f s"),Seconds-.5f))) return false;
        S->Foes.Reset();
        Step(S,Seconds-.6f);
        if(R.ObjectiveStep!=N.Id || R.ObjectiveTime!=0) return false;
        Step(S,.2f);
        return R.ObjectiveStep==N.Id+1 && Nodes(S)[N.Id].Complete;
    };
    auto SpawnCheck=[&]()
    {
        TGuardValue<FVMLevel> Saved(S->Level,FVMLevel{});
        TGuardValue<int32> Pending(S->Pending,2),Index(S->SpawnIndex,0),Budget(S->OpeningBudget,2);
        auto& L=S->Level;
        L.Start=FVector(-1300,0,0);
        Place(L.Start);
        L.Stations.Init(FVector::ZeroVector,4);
        L.Spawns={FVector::ZeroVector,FVector(3000,0,0),L.Start};
        L.SpawnMasks={7,7,7};
        auto SpawnAt=[&](int32 Slot)
        {
            S->Pending=2;
            S->SpawnIndex=0;
            S->SpawnFoe(false);
            const bool Ok=S->Pending==1 && S->SpawnIndex==1 && S->Foes.Num()==1 && S->Foes[0].Pos==L.Spawns[Slot];
            S->Foes.Reset();
            return Ok;
        };
        // The usual first portal would put a foe directly on the vault.
        // Prefer the open flank, then keep the vault over an unsafe flank.
        if(!SpawnAt(1)) return false;
        L.SpawnMasks[1]=0;
        return SpawnAt(0);
    };
    auto AlternateChecks=[&](const TArray<FNode>& Points)
    {
        if(R.World==0)
        {
            Place(Points[1].Pos);
            Step(S,3);
            if(R.Charge!=0) return false;
            for(int I=0;I<3;++I)
                if(!CaptureCheck(Nodes(S)[I],2.5f)) return false;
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
                if(!SpawnCheck() || !CaptureCheck(Points[0],6.f) || R.Charge!=1 || R.ObjectiveMask!=1) return false;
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
                for(const auto& N:Nodes(S)) if(!N.Complete && !N.Active)
                {
                    if(!BlocksShot(R,N)) return false;
                    Strike(P,N);
                }
                if(R.ObjectiveStep!=0 || R.Charge!=0 || R.ObjectiveMask) return false;
            }
        }
        // Exercise real rolled destinations at their actual map depths. The
        // legacy matrix above protects the original save schedules.
        R.VisitVersion=FVMRun::CurrentVisit;
        R.Leg=2;
        for(int32 Dest=6;Dest<VMTravel::Count;++Dest)
        for(bool Alt:{false,true})
        for(R.Route=0;R.Route<3;++R.Route)
        {
            for(R.Seed=1;R.Seed<=256;++R.Seed)
            {
                R.Itinerary=VMTravel::Roll(R.Seed);
                for(R.World=0;R.World<VMTravel::Stops && R.Destination()!=Dest;++R.World) {}
                if(R.World<VMTravel::Stops && VMVisit::Alternate(R)==Alt) break;
            }
            if(R.Seed>256) return false;
            R.ResetEncounter();
            S->Level.Leg=R.Leg;
            S->Level.Route=R.Route;
            S->Level.VisitPlan=VMVisit::Plan(R);
            S->Level.LongRoute=true;
            S->Level.Generate(R.Layout(),R.Destination(),nullptr);
            const auto Points=Nodes(S);
            if(Points.Num()!=(Dest==8?4:3) || Title(R).IsEmpty() || Instruction(S,P).IsEmpty() ||
                Shootable(R)!=(Dest==9)) return false;
            for(const auto& N:Points)
            {
                if(!VMNav::Walkable(S->Level,N.Pos,N.Pos,45) || FMath::Abs(N.Pos.Z-S->Level.Floor(N.Pos))>1.) return false;
                for(const auto& Q:Points) if(Q.Id!=N.Id && FVector::Dist2D(N.Pos,Q.Pos)<=Q.Radius+N.Radius) return false;
            }
            if(Dest==6)
            {
                for(const auto& N:Points)
                {
                    Place(N.Pos);
                    Step(S,.1f);
                    if(R.ObjectiveStep!=N.Id) return false;
                    Place(N.Pos+FVector(0,0,72));
                    Step(S,.1f);
                    if(R.ObjectiveStep!=N.Id+1) return false;
                }
            }
            if(Dest==7)
            {
                for(const auto& N:Points)
                {
                    Place(N.Pos);
                    Step(S,.1f);
                    Step(S,3.f);
                    if(R.ObjectiveStep!=N.Id*2+1 || Nodes(S)[N.Id].Tint!=VM::Red) return false;
                    Place(S->Level.Start);
                    Step(S,.1f);
                    if(R.ObjectiveStep!=N.Id*2+2) return false;
                }
            }
            if(Dest==8)
            {
                Place(Points[3].Pos);
                Step(S,5);
                if(R.Charge>0) return false;
                for(int I:{2,0,2,1})
                {
                    Place(Points[I].Pos);
                    Step(S,.1f);
                }
                if(R.Charge!=.75f || R.ObjectiveStep!=3) return false;
                Place(Points[3].Pos);
                Step(S,2);
                Place(S->Level.Start);
                Step(S,6);
                if(R.Charge!=.875f) return false;
                Place(Points[3].Pos);
                Step(S,2);
            }
            if(Dest==9)
            {
                Strike(P,Points[0]);
                Strike(P,Points[0]);
                if(R.ObjectiveStep!=1 || R.BonusTime!=BonusLimit(R) || R.ObjectiveBonus!=FVMRun::Racing) return false;
                if(BlocksShot(R,Nodes(S)[0]) || BlocksShot(R,Nodes(S)[2])==Alt) return false;
                Step(S,R.BonusTime-.2f);
                Strike(P,Nodes(S)[1]);
                if(R.BonusTime>.21f || R.ObjectiveStep!=2) return false;
                Step(S,.25f);
                if(R.ObjectiveMask!=3 || R.Charge!=2.f/3 || R.ObjectiveBonus!=FVMRun::MissedBonus) return false;
                Strike(P,Nodes(S)[2]);
                R.Stage=VM::Reward;
                if(R.Charge!=1 || R.BonusTime!=0 || R.BonusCache()) return false;
                R.Stage=VM::Fight;
                R.ResetEncounter();
                if(R.ObjectiveBonus!=FVMRun::Waiting) return false;
                if(Alt)
                {
                    Strike(P,Points[1]);
                    if(R.ObjectiveStep || R.BonusTime>0) return false;
                }
                for(int I=0;I<3;++I) Strike(P,Nodes(S)[I]);
                if(R.BonusTime!=0 || R.ObjectiveBonus!=FVMRun::EarnedBonus) return false;
            }
            if(R.Charge!=1 || R.ObjectiveStep!=Steps(R) || R.ObjectiveMask!=(Dest==8?15:7)) return false;
            R.Stage=VM::Reward;
            if(!R.BonusCache()) return false;
            R.Stage=VM::Fight;
            ++Layouts;
        }
        return true;
    };
    const bool Ok=Check();
    P->SetActorLocation(Start,false,nullptr,ETeleportType::TeleportPhysics);
    UE_LOG(LogTemp,Display,TEXT("VM OBJECTIVES verified %d/132 world=%d leg=%d route=%d seed=%d step=%d"),
        Layouts,R.World,R.Leg,R.Route,R.Seed,R.ObjectiveStep);
    return Ok;
}
}
#endif // !UE_BUILD_SHIPPING
