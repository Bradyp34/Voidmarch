#include "VMObjective.h"
#include "VMGame.h"
#include "VMVisit.h"
#include "Components/CapsuleComponent.h"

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
    if(Step==3 || Step==4) Step=4-Step;
    return (Key%3+Step*((Key>>16)&1?1:2))%3;
}

bool Live(const FVMRun& R)
{
    return R.Stage==VM::Fight && R.Hold() && R.WaveBand>0 && R.Countdown<=0 && R.Charge<1;
}

// The vault takes six seconds. Each of the three relays takes 2.5 seconds.
float CaptureDuration(bool Relays){return Relays?7.5f:6.f;}
float CaptureGoal(const FVMRun& R,bool Relays){return Relays?(R.ObjectiveStep+1)/3.f:1.f;}
float CaptureLeft(const FVMRun& R,bool Relays)
{
    return FMath::Max(0.f,(CaptureGoal(R,Relays)-R.Charge)*CaptureDuration(Relays));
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

// The race starts once, on the first productive action. Losing a cell
// or missing a rune never refreshes the clock.
void Progress(AVMState* S)
{
    auto& R=S->Run;
    if(!R.Branched() || R.ObjectiveBonus>=FVMRun::EarnedBonus) return;
    if(R.ObjectiveBonus==FVMRun::Waiting)
    {
        R.BonusTime=BonusLimit(R);
        R.ObjectiveBonus=FVMRun::Racing;
        S->ForceNetUpdate();
    }
    if(R.Charge<1) return;
    R.ObjectiveBonus=FVMRun::EarnedBonus;
    R.BonusTime=0;
    S->ForceNetUpdate();
}

void Credit(AVMState* S,const FNode& Node)
{
    FVMRun& R=S->Run;
    R.ObjectiveMask|=1<<Node.Id;
    ++R.ObjectiveStep;
    // Reveal both previous symbols for the return trip of the echo.
    if(R.Destination()==5 && R.ObjectiveStep==3 && VMVisit::Alternate(R)) R.ObjectiveMask=1<<Node.Id;
    R.Charge=float(R.ObjectiveStep)/Steps(R);
    if(R.Charge>=1) R.ObjectiveTime=0;
    Progress(S);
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
        TEXT("Icebreak"),TEXT("Orbital sprint"),TEXT("Astral cipher"),
        TEXT("Gravity wells"),TEXT("Vent purge"),TEXT("Tide harvest"),TEXT("Storm circuit")};
    return World>=0 && World<int32(UE_ARRAY_COUNT(Titles))?Titles[World]:TEXT("");
}

FString Title(const FVMRun& R)
{
    constexpr const TCHAR* Titles[]={TEXT("Seed relay"),TEXT("Close circuit"),TEXT("Split cooling"),
        TEXT("Fault line"),TEXT("Drift harvest"),TEXT("Echo cipher"),
        TEXT("Gravity chain"),TEXT("Magma surge"),TEXT("Tide harvest"),TEXT("Chain lightning")};
    const int32 Id=R.Destination();
    return Id>=0 && Id<int32(UE_ARRAY_COUNT(Titles)) && VMVisit::Alternate(R)?FString(Titles[Id]):Title(Id);
}

int32 Steps(const FVMRun& R)
{
    // Earth uses continuous capture progress, including between relays.
    if(R.Destination()==0) return 1;
    if(R.Destination()==2) return 2;
    if(R.Destination()==5 && VMVisit::Alternate(R)) return 5;
    if(R.Destination()==7) return 6;
    if(R.Destination()==8) return 4;
    return 3;
}

bool Shootable(const FVMRun& R)
{
    const int32 Id=R.Destination();
    return Id==1 || Id==5 || Id==9;
}

bool BlocksShot(const FVMRun& R,const FNode& Node)
{
    // Unpowered rods are transparent to bullets. Wrong cipher symbols
    // remain valid contacts so the player still has to read the sequence.
    return !Node.Complete && (R.Destination()!=9 || Node.Active);
}

float BonusLimit(const FVMRun& R)
{
    // Measured from first contact, allowing more time for longer routes.
    constexpr float Limits[][2]={
        {10,24},{10,19},{37,34},{18,21},{19,16},
        {11,17},{19,22},{19,19},{25,25},{18,22}
    };
    static_assert(UE_ARRAY_COUNT(Limits)==VMTravel::Count);
    return Limits[FMath::Clamp(R.Destination(),0,VMTravel::Count-1)][int(VMVisit::Alternate(R))];
}

bool InRange(const AVMPilot* P,const FNode& Node)
{
    return Node.Halo<=0 || FVector::Dist2D(Node.Pos,P->GetActorLocation())<=Node.Halo;
}

bool Contests(const AVMState* S,const FVMFoe& F,const FNode& N)
{
    const auto& R=S->Run;
    if(R.Destination()!=0 || !Live(R) || !N.Active || N.Id!=R.ObjectiveStep ||
        F.HP<=0 || F.Arrival<1 || F.Freeze>0 || F.Perch!=INDEX_NONE ||
        FVector::DistSquared2D(N.Pos,F.Pos)>FMath::Square(N.Radius)) return false;
    // The ring follows the terrain. A foe up a ramp can stand in it, but a
    // foe on cover, mid-vault or across a solid wall cannot block the pad.
    if(FMath::Abs(F.Pos.Z-S->Level.Floor(F.Pos))>24.) return false;
    const FVector Lift(0,0,36);
    return S->Clear(N.Pos+Lift,F.Pos+Lift);
}

bool Relevant(const AVMPilot* P,const FNode& Node,bool Escort)
{
    if(!P->State || P->State->Run.Destination()!=2) return true;
    if(P->Cargo<0) return (Node.Id>=2)==Escort;
    return Node.Id>=2 && (!VMVisit::Alternate(P->State->Run) || Node.Id==P->Cargo+2);
}

FVector Center(const FVMRun& R,const FNode& Node)
{
    constexpr int Height[]={90,165,65,80,110,115,90,47,83,176};
    const int32 Id=R.Destination();
    return Node.Pos+FVector(0,0,Id>=0 && Id<int32(UE_ARRAY_COUNT(Height))?Height[Id]:90);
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
    const bool Alt=VMVisit::Alternate(R);
    if(R.Destination()==0 && !Alt)
    {
        Add(Hub,400,TEXT("Seed vault"),R.ObjectiveTime>0?VM::Red:VM::Mint);
        return Out;
    }
    const FVector First=L.Spawns[0];
    const double Side=(R.Layout()&8?1:-1)*L.Bounds.Max.Y*.68;
    const FVector A=Flank(L,FVector(-320,Side,0),First);
    const FVector B=Flank(L,FVector(L.Bounds.Max.X*.58,-Side,0),A);
    if(R.Destination()==0)
    {
        const FVector Beds[]={Hub,A,B};
        for(int32 I=0;I<3;++I)
        {
            const bool Active=I==R.ObjectiveStep;
            Add(Beds[I],235,FString::Printf(TEXT("Relay %d"),I+1),
                Active && R.ObjectiveTime>0?VM::Red:VM::Mint,Active);
        }
        return Out;
    }
    if(R.Destination()==2)
    {
        int32 Carried=0;
        for(auto* P:S->Team()) if(P->Kit.HP>0 && P->Cargo>=0 && P->Cargo<2) Carried|=1<<P->Cargo;
        if(Alt)
        {
            // Both pickup rings fit the hub clearance. Two pilots can leave
            // together, each with their own independently recoverable cell.
            const uint32 Colors[]={VM::Ice,0xFFBF58};
            for(int I=0;I<2;++I)
            {
                FVector Cell=Hub+FVector(0,I?180:-180,0);
                Cell.Z=L.Floor(Cell);
                Add(Cell,145,I?TEXT("Cell B"):TEXT("Cell A"),Colors[I],true,(Carried&(1<<I))!=0);
            }
            for(int I=0;I<2;++I)
                Add(I?B:A,205,I?TEXT("Sink B"):TEXT("Sink A"),Colors[I],(Carried&(1<<I))!=0,
                    (R.ObjectiveMask&(1<<I))!=0);
            return Out;
        }
        Add(A,155,TEXT("Cell A"),VM::Ice,true,(Carried&1)!=0);
        Add(B,155,TEXT("Cell B"),VM::Ice,true,(Carried&2)!=0);
        Add(Hub,220,TEXT("Furnace"),0xFF9247,Carried!=0,R.Charge>=1);
        return Out;
    }
    const FVector Points[]={First,A,B};
    for(int32 I=0;I<3;++I)
    {
        switch(R.Destination())
        {
        case 1:
            Add(Points[I],51,FString::Printf(TEXT("Dish %d"),I+1),0xFBD965);
            if(Alt) Out.Last().Halo=240;
            break;
        case 3:
            Add(Points[I],55,FString::Printf(TEXT("Anchor %d"),I+1),0x74F6FF,!Alt || I==R.ObjectiveStep);
            break;
        case 4:
            Add(Points[I],190,FString::Printf(TEXT("%s %d"),Alt?TEXT("Ore"):TEXT("Ring"),I+1),0xCAFF55,Alt || I==R.ObjectiveStep);
            break;
        case 5: Add(Points[I],55,Runes[I],RuneColors[I],I==Rune(R,R.ObjectiveStep)); break;
        case 6:
            Add(Points[I],215,FString::Printf(TEXT("Well %d"),I+1),0xEB94FF,!Alt || I==R.ObjectiveStep);
            break;
        case 7:
        {
            // A vent is still a live target after priming until everyone
            // leaves its rim. Never require one particular pilot to exit.
            const bool Open=R.ObjectiveStep/2==I;
            const bool Primed=Open && R.ObjectiveStep%2;
            Add(Points[(Alt?2-I:I)],195,FString::Printf(TEXT("%s %d"),Primed?TEXT("Leave vent"):TEXT("Vent"),I+1),
                Primed?VM::Red:0xFFBE41,Open);
            break;
        }
        case 8: Add(Points[I],175,FString::Printf(TEXT("Sample %d"),I+1),0xB8F678);break;
        case 9:
            Add(Points[I],54,FString::Printf(TEXT("Rod %d"),I+1),0x74EDFF,!Alt || I==R.ObjectiveStep);
            break;
        }
    }
    if(R.Destination()==8) Add(Hub,235,TEXT("Purifier"),0xFFCA60,R.ObjectiveStep==3);
    return Out;
}

FString Instruction(const AVMState* S,const AVMPilot* P)
{
    const auto& R=S->Run;
    const int32 N=R.ObjectiveStep;
    if(R.Charge>=1) return R.Remaining>0?TEXT("Finish off the remaining enemies."):TEXT("Secured");
    const bool Alt=VMVisit::Alternate(R);
    if(R.Destination()==0)
    {
        const bool Blocked=R.ObjectiveTime>0;
        const float Seconds=FMath::Max(.1f,Blocked?R.ObjectiveTime:CaptureLeft(R,Alt));
        if(Alt)
        {
            if(Blocked) return FString::Printf(TEXT("Freeze or kill foes on relay %d. %.1f s left."),N+1,Seconds);
            return FString::Printf(TEXT("Hold relay %d/3 for %.1f s"),N+1,Seconds);
        }
        if(Blocked) return FString::Printf(TEXT("Freeze or kill foes in the ring. %.1f s left."),Seconds);
        return FString::Printf(TEXT("Stay in the ring for %.1f s"),Seconds);
    }
    switch(R.Destination())
    {
    case 6: return Alt?TEXT("Jump inside the lit rings in order."):TEXT("Jump inside each purple ring.");
    case 7: return N%2?TEXT("Everyone out of the red ring!"):TEXT("Step into the glowing vent to prime it.");
    case 8: return N<3?TEXT("Run through the green sample pods."):
        FString::Printf(TEXT("Hold the gold purifier for %.1f s."),FMath::Max(.1f,16.f*(1-R.Charge)));
    case 9:
        return Alt?FString::Printf(TEXT("Shoot the glowing core on rod %d."),N+1):
            N==2?TEXT("Shoot the last glowing core."):TEXT("Shoot all three glowing cores in any order.");
    }
    if(Alt)
    {
        switch(R.Destination())
        {
        case 1:
            for(const auto& Node:Nodes(S)) if(Node.Active && InRange(P,Node))
                return FString::Printf(TEXT("Shoot dish %d from inside its ring"),Node.Id+1);
            return TEXT("Enter a gold ring, then shoot its dish");
        case 2:
            if(P->Cargo>=0) return P->Cargo?TEXT("Deliver cell B to gold sink B"):TEXT("Deliver cell A to blue sink A");
            if(!Nodes(S).ContainsByPredicate([](const FNode& Node){return Node.Id<2 && Node.Active;}))
                return TEXT("Escort your crew to the marked sinks");
            return TEXT("Take a cell from the central depot");
        case 3: return FString::Printf(TEXT("[%s] Melee lit anchor %d of 3"),*P->Button(VM::MeleeKey),N+1);
        case 4: return TEXT("Run through the ore rings in any order.");
        case 5: return FString::Printf(TEXT("Shoot %s  /  %s > %s > %s > %s > %s"),Runes[Rune(R,N)],
            Runes[Rune(R,0)],Runes[Rune(R,1)],Runes[Rune(R,2)],Runes[Rune(R,3)],Runes[Rune(R,4)]);
        }
    }
    switch(R.Destination())
    {
    case 1: return FString::Printf(TEXT("Shoot the gold dish cores. %d of 3 hit."),N);
    case 2:
        if(P->Cargo>=0) return FString::Printf(TEXT("Carry cell %s into the furnace ring."),P->Cargo?TEXT("B"):TEXT("A"));
        if(!Nodes(S).ContainsByPredicate([](const FNode& Node){return Node.Id<2 && Node.Active;}))
            return TEXT("Escort your crew to the furnace");
        return FString::Printf(TEXT("Pick up a coolant cell. %d of 2 delivered."),N);
    case 3: return FString::Printf(TEXT("[%s] Smash the ice anchors. %d of 3 broken."),*P->Button(VM::MeleeKey),N);
    case 4:
        if(R.Branched()) return FString::Printf(TEXT("Run through ring %d of 3."),N+1);
        return N?FString::Printf(TEXT("Cross ring %d of 3 before time runs out"),N+1):TEXT("Enter ring 1 to start the timed run");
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
    if(!InRange(P,Target) || (R.Destination()==3 && VMVisit::Alternate(R) && Target.Id!=R.ObjectiveStep)) return;
    if(R.Destination()==5 && Target.Id!=Rune(R,R.ObjectiveStep))
    {
        Restart(S,TEXT("Wrong rune. Start the sequence again."));
        return;
    }
    if(R.Destination()==9)
    {
        if(!Target.Active || (VMVisit::Alternate(R) && Target.Id!=R.ObjectiveStep)) return;
        // Missing the bonus leaves the circuit charged.
    }
    if(Shootable(R) || R.Destination()==3) Credit(S,Target);
}

void Melee(AVMPilot* P,FVector Direction)
{
    AVMState* S=P->State;
    if(S->Run.Destination()!=3 || !Live(S->Run)) return;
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
    if(!S->HasAuthority() || !Live(R)) return;
    const int32 Dest=R.Destination();
    if(R.ObjectiveBonus==FVMRun::Racing)
    {
        R.BonusTime=FMath::Max(0.f,R.BonusTime-Dt);
        if(R.BonusTime<=0)
        {
            R.ObjectiveBonus=FVMRun::MissedBonus;
            S->ForceNetUpdate();
        }
    }
    if(Dest==9) return;
    if(Dest!=0 && Dest!=2 && Dest!=4 && Dest!=6 && Dest!=7 && Dest!=8) return;
    const auto Points=Nodes(S);
    if(Points.IsEmpty()) return;
    const auto Team=S->Team();
    const bool Alt=VMVisit::Alternate(R);
    if(Dest==6)
    {
        for(const auto& N:Points)
        {
            if(!N.Active) continue;
            for(const auto* P:Team)
            {
                if(!Inside(N,P)) continue;
                const FVector At=P->GetActorLocation();
                const double Feet=At.Z-P->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
                if(Feet-S->Level.Floor(At)<38) continue;
                Credit(S,N);
                break;
            }
        }
        return;
    }
    if(Dest==7)
    {
        if(!Points.IsValidIndex(R.ObjectiveStep/2)) return;
        const auto& N=Points[R.ObjectiveStep/2];
        const bool Occupied=Team.ContainsByPredicate([&](const AVMPilot* P){return Inside(N,P);});
        if(R.ObjectiveStep%2)
        {
            if(!Occupied) Credit(S,N);
        }
        else if(Occupied)
        {
            ++R.ObjectiveStep;
            R.Charge=float(R.ObjectiveStep)/Steps(R);
            Progress(S);
            S->FX(N.Pos,N.Pos,0xFF5C31,195,5);
            S->ForceNetUpdate();
        }
        return;
    }
    if(Dest==8)
    {
        for(const auto& N:Points)
        {
            if(!N.Active || !Team.ContainsByPredicate([&](const AVMPilot* P){return Inside(N,P);})) continue;
            if(N.Id==3)
            {
                // Hold for four seconds in total. Charging pauses if the squad
                // leaves, and additional pilots never multiply the rate.
                R.Charge=FMath::Min(1.f,R.Charge+Dt/16.f);
                if(R.Charge<1) return;
            }
            Credit(S,N);
        }
        return;
    }
    if(R.Destination()==0)
    {
        if(!Points.IsValidIndex(R.ObjectiveStep)) return;
        const auto& Bed=Points[R.ObjectiveStep];
        // Freeze timers only exist on the host. Replicate the paused time
        // for this pad so its ring and HUD agree on every machine. Zero
        // means clear. There is no countdown to replicate while blocked.
        const bool Blocked=S->Foes.ContainsByPredicate([&](const FVMFoe& F){return Contests(S,F,Bed);});
        R.ObjectiveTime=Blocked?CaptureLeft(R,Alt):0.f;
        if(!Blocked && Team.ContainsByPredicate([&](const AVMPilot* P){return Inside(Bed,P);}))
        {
            // Unoccupied pads retain progress. A squad cannot charge more
            // than one relay per tick by standing at all three in advance.
            const float Goal=CaptureGoal(R,Alt);
            R.Charge=FMath::Min(Goal,R.Charge+Dt/CaptureDuration(Alt));
            Progress(S);
            if(R.Charge>=Goal)
            {
                ++R.ObjectiveStep;
                R.ObjectiveMask|=1<<Bed.Id;
                const FVector C=Center(R,Bed);
                S->FX(C,C,VM::Mint,240,R.Charge>=1?13:5);
                S->ForceNetUpdate();
            }
        }
        return;
    }
    if(R.Destination()==2)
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
                const auto& Sink=Points[Alt?P->Cargo+2:2];
                if(Inside(Sink,P))
                {
                    FNode Cell=Points[P->Cargo];
                    Cell.Pos=Sink.Pos;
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
                Progress(S);
                P->Tell(Alt?(I?TEXT("Take cell B to the gold sink."):TEXT("Take cell A to the blue sink.")):
                    TEXT("Take the coolant to the furnace."),5);
                break;
            }
        }
        return;
    }
    if(Alt)
    {
        for(const auto& N:Points)
            if(N.Active && Team.ContainsByPredicate([&](const AVMPilot* P){return Inside(N,P);})) Credit(S,N);
        return;
    }
    if(!R.Branched() && R.ObjectiveStep>0)
    {
        R.ObjectiveTime-=Dt;
        if(R.ObjectiveTime<=0) { Restart(S,TEXT("Time expired. Return to ring 1.")); return; }
    }
    const auto& Next=Points[R.ObjectiveStep];
    for(auto* P:Team) if(Inside(Next,P))
    {
        // Any crewmate can take the next ring. Allow extra time for detours
        // through generated walls, then shorten the window later in the run.
        if(!R.Branched() && !R.ObjectiveStep)
        {
            const double Distance=FVector::Dist2D(Next.Pos,Points[1].Pos)+FVector::Dist2D(Points[1].Pos,Points[2].Pos);
            R.ObjectiveTime=FMath::CeilToFloat(Distance/600.)+8-R.Leg/4;
        }
        Credit(S,Next);
        break;
    }
}
}
