#include "VMObjective.h"
#include "VMGame.h"

namespace VMObjective
{
namespace
{
constexpr const TCHAR* Runes[]={TEXT("Sun"),TEXT("Eye"),TEXT("Moon")};
constexpr uint32 RuneColors[]={0xFFBD47,0xFD74DF,0x83C1FF};

int32 Rune(const FVMRun& R,int32 Step)
{
    // Six possible orders. The layout seed is stable on peers and after resume.
    const uint32 Key=GetTypeHash(uint32(R.Layout())*2654435761u);
    return (Key%3+Step*((Key>>16)&1?1:2))%3;
}

bool Live(const FVMRun& R)
{
    return R.Stage==VM::Fight && R.Hold() && R.Countdown<=0 && R.Charge<1;
}

bool Occupied(const AVMState* S)
{
    const FVector Where=S->Level.Stations[0];
    return S->Foes.ContainsByPredicate([&](const FVMFoe& F){
        return F.HP>0 && F.Arrival>=1 && FVector::Dist2D(Where,F.Pos)<=400;
    });
}

bool Inside(const FNode& N,const AVMPilot* P)
{
    return P->Kit.HP>0 && FVector::Dist2D(P->GetActorLocation(),N.Pos)<=N.Radius;
}

// Use the same clear, reachable ground as the level's spawn validation.
// Seek opposite flanks without consuming combat or loot random numbers.
FVector Flank(const FVMLevel& L,FVector Ideal,FVector Previous)
{
    double Best=DBL_MAX;
    FVector Result=L.Stations[2];
    for(int I=1;I<L.Spawns.Num();I++)
    {
        const FVector A=L.Spawns[I];
        if(A==Previous) continue;
        const double Score=FVector::Dist2D(A,Ideal)+
            3*FMath::Max(0.,1500-FVector::Dist2D(A,Previous))+
            2*FMath::Max(0.,1200-FVector::Dist2D(A,L.Stations[0]));
        if(Score<Best) {Best=Score; Result=A;}
    }
    return Result;
}

void Credit(AVMState* S,const FNode& Node)
{
    FVMRun& R=S->Run;
    R.ObjectiveMask|=1<<Node.Id;
    ++R.ObjectiveStep;
    R.Charge=float(R.ObjectiveStep)/(R.World==2?2.f:3.f);
    if(R.Charge>=1) R.ObjectiveTime=0;
    const FVector C=Center(R,Node);
    S->FX(C,C,Node.Tint,120,R.Charge>=1?13:5);
    S->ForceNetUpdate();
}

void Restart(AVMState* S,const TCHAR* Why)
{
    auto& R=S->Run;
    R.ObjectiveStep=R.ObjectiveMask=0;
    R.Charge=R.ObjectiveTime=0;
    for(auto* P:S->Team()) P->Tell(Why,6);
    S->ForceNetUpdate();
}
}

bool Tour(const AVMState* S)
{
#if UE_BUILD_SHIPPING
    return false;
#else
    static const bool Enabled=FParse::Param(FCommandLine::Get(),TEXT("VMPlanetTour"));
    return Enabled && S->GetNetMode()==NM_Standalone;
#endif
}

FString Title(int32 World)
{
    constexpr const TCHAR* Titles[]={TEXT("Seed vault"),TEXT("Signal blackout"),TEXT("Core cooling"),
        TEXT("Icebreak"),TEXT("Orbital sprint"),TEXT("Astral cipher")};
    return World>=0 && World<6?Titles[World]:TEXT("");
}

FVector Center(const FVMRun& R,const FNode& Node)
{
    constexpr int Height[]={90,165,65,80,110,115};
    return Node.Pos+FVector(0,0,Height[R.World]);
}

TArray<FNode> Nodes(const AVMState* S)
{
    TArray<FNode> Out;
    const auto& R=S->Run;
    const auto& L=S->Level;
    if(!R.Hold() || R.Stage!=VM::Fight || L.Stations.Num()<4 || L.Spawns.Num()<3) return Out;
    auto Add=[&](FVector Pos,float Radius,FString Name,uint32 Tint,bool Enabled=true,bool Taken=false)
    {
        int I=Out.Num();
        const bool Done=Taken || (R.ObjectiveMask&(1<<I))!=0;
        Out.Add(FNode{Pos,Radius,Enabled && !Done,Done,MoveTemp(Name),Tint,I});
    };
    const FVector Hub=L.Stations[0];
    if(R.World==0)
    {
        Add(Hub,400,TEXT("Seed vault"),Occupied(S)?VM::Red:VM::Mint);
        return Out;
    }
    const FVector First=L.Spawns[0];
    const double Side=(R.Layout()&8?1:-1)*L.Bounds.Max.Y*.68;
    const FVector A=Flank(L,FVector(-320,Side,0),First);
    const FVector B=Flank(L,FVector(L.Bounds.Max.X*.58,-Side,0),A);
    if(R.World==2)
    {
        int32 Carried=0;
        for(auto* P:S->Team()) if(P->Kit.HP>0 && P->Cargo>=0 && P->Cargo<2) Carried|=1<<P->Cargo;
        Add(A,155,TEXT("Cell A"),VM::Ice,true,(Carried&1)!=0);
        Add(B,155,TEXT("Cell B"),VM::Ice,true,(Carried&2)!=0);
        Add(Hub,220,TEXT("Furnace"),0xFF9247,Carried!=0,R.Charge>=1);
        return Out;
    }
    const FVector Points[]={First,A,B};
    for(int32 I=0;I<3;++I)
    {
        switch(R.World)
        {
        case 1: Add(Points[I],51,FString::Printf(TEXT("Dish %d"),I+1),0xFBD965); break;
        case 3: Add(Points[I],55,FString::Printf(TEXT("Anchor %d"),I+1),0x74F6FF); break;
        case 4: Add(Points[I],190,FString::Printf(TEXT("Ring %d"),I+1),0xCAFF55,I==R.ObjectiveStep); break;
        case 5: Add(Points[I],55,Runes[I],RuneColors[I],I==Rune(R,R.ObjectiveStep)); break;
        }
    }
    return Out;
}

FString Instruction(const AVMState* S,const AVMPilot* P)
{
    const auto& R=S->Run;
    const int32 N=R.ObjectiveStep;
    if(R.Charge>=1) return R.Remaining>0?TEXT("Secured  /  Clear remaining hostiles"):TEXT("Secured");
    switch(R.World)
    {
    case 0:
        if(Occupied(S)) return TEXT("Contested  /  Clear the red circle");
        return FString::Printf(TEXT("Hold the circle  /  Keep it clear for %.1f s"),6*(1-R.Charge));
    case 1: return FString::Printf(TEXT("Shoot the gold dish cores  /  %d of 3"),N);
    case 2:
        if(P->Cargo>=0) return FString::Printf(TEXT("Carry cell %s into the furnace ring"),P->Cargo?TEXT("B"):TEXT("A"));
        if(!Nodes(S).ContainsByPredicate([](const FNode& Node){return Node.Id<2 && Node.Active;}))
            return TEXT("Escort your crew to the furnace");
        return FString::Printf(TEXT("Walk into a coolant cell  /  %d of 2 delivered"),N);
    case 3: return FString::Printf(TEXT("[%s] Melee the ice anchors  /  %d of 3"),*P->Button(VM::MeleeKey),N);
    case 4: return N?FString::Printf(TEXT("Cross ring %d of 3 before time runs out"),N+1):TEXT("Enter ring 1 to start the timed run");
    case 5: return FString::Printf(TEXT("Shoot %s  /  %s > %s > %s"),Runes[Rune(R,N)],
        Runes[Rune(R,0)],Runes[Rune(R,1)],Runes[Rune(R,2)]);
    }
    return FString();
}

void Strike(AVMPilot* P,const FNode& Target)
{
    AVMState* S=P->State;
    auto& R=S->Run;
    if(!S->HasAuthority() || !Live(R) || P->Kit.HP<=0 || Target.Complete ||
        (R.ObjectiveMask&(1<<Target.Id))!=0) return;
    if(R.World==5 && Target.Id!=Rune(R,R.ObjectiveStep))
    {
        Restart(S,TEXT("Wrong rune  /  Sequence reset"));
        return;
    }
    if(R.World==1 || R.World==3 || R.World==5) Credit(S,Target);
}

void Melee(AVMPilot* P,FVector Direction)
{
    AVMState* S=P->State;
    if(S->Run.World!=3 || !Live(S->Run)) return;
    for(const auto& N:Nodes(S))
    {
        if(!N.Active) continue;
        const FVector At=Center(S->Run,N);
        const FVector Delta=At-P->Origin();
        if(Delta.Size()>246 || ((Delta.GetSafeNormal()|Direction)<.60 && Delta.Size2D()>65)) continue;
        if(S->Clear(P->Origin(),At)) {Strike(P,N); return;}
    }
}

void Step(AVMState* S,float Dt)
{
    FVMRun& R=S->Run;
    if(!S->HasAuthority() || !Live(R) || (R.World!=0 && R.World!=2 && R.World!=4)) return;
    const auto Points=Nodes(S);
    if(Points.IsEmpty()) return;
    const auto Team=S->Team();
    if(R.World==0)
    {
        if(!Occupied(S) && Team.ContainsByPredicate([&](const AVMPilot* P){return Inside(Points[0],P);}))
        {
            R.Charge=FMath::Min(1.f,R.Charge+Dt/6);
            if(R.Charge>=1)
            {
                R.ObjectiveStep=R.ObjectiveMask=1;
                const FVector C=Center(R,Points[0]);
                S->FX(C,C,VM::Mint,240,13);
            }
        }
        return;
    }
    if(R.World==2)
    {
        // A cell lives either at its origin, on one living pilot, or in the
        // delivered mask. A down or disconnect automatically returns it.
        int32 Busy=R.ObjectiveMask;
        for(auto* P:Team)
        {
            if(P->Kit.HP<=0) P->Cargo=INDEX_NONE;
            if(P->Cargo>=0) Busy|=1<<P->Cargo;
        }
        for(auto* P:Team)
        {
            if(P->Cargo>=0)
            {
                if(Inside(Points[2],P))
                {
                    FNode Cell=Points[P->Cargo];
                    Cell.Pos=Points[2].Pos;
                    Credit(S,Cell);
                    P->Cargo=INDEX_NONE;
                }
                continue;
            }
            for(int32 I=0;I<2;++I)
            {
                if((Busy&(1<<I)) || !Inside(Points[I],P)) continue;
                Busy|=1<<I;
                P->Cargo=I;
                P->Tell(TEXT("Coolant acquired  /  Return to furnace"),5);
                break;
            }
        }
        return;
    }
    if(R.ObjectiveStep>0)
    {
        R.ObjectiveTime-=Dt;
        if(R.ObjectiveTime<=0) { Restart(S,TEXT("Time expired  /  Return to ring 1")); return; }
    }
    const auto& Next=Points[R.ObjectiveStep];
    for(auto* P:Team) if(Inside(Next,P))
    {
        // Any crewmate can take the next ring. Allow extra time for detours
        // through generated walls, then shorten the window later in the run.
        if(!R.ObjectiveStep)
        {
            const double Distance=FVector::Dist2D(Next.Pos,Points[1].Pos)+FVector::Dist2D(Points[1].Pos,Points[2].Pos);
            R.ObjectiveTime=FMath::CeilToFloat(Distance/600.)+8-R.Leg/4;
        }
        Credit(S,Next);
        break;
    }
}
}
