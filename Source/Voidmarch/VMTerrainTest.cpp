#include "VMGame.h"
#include "VMVisit.h"
#if !UE_BUILD_SHIPPING
#include "VMNav.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "UnrealClient.h"

extern bool VMNavTest(AVMState* State);

namespace VMWalk
{
using V=FVector;
struct FWalkScene
{
    int32 Planet;
    EVMPlan Plan;
    const TCHAR* Name;
    bool Ascend;
};
constexpr FWalkScene Scenes[]={
    {0,EVMPlan::Canyon,TEXT("Canyon"),true},
    {2,EVMPlan::Crescent,TEXT("Crescent"),false},
    {3,EVMPlan::Divide,TEXT("Divide"),true},
    {4,EVMPlan::Foundry,TEXT("Foundry"),false}
};
constexpr int32 Warm=12,Frames=180,Duration=Warm+Frames+6;

struct FRun
{
    int32 BaseSeed=0,Seed=0;
    V Low,High,Start,End,Axis;
    double Length=0,Pitch=0,Yaw=0;
    double MaxError=0,MaxStep=0,LastFloor=0,LastProgress=0;
    int32 Grounded=0,SurfaceSteps=0;
    FString Directory;
};

// Select a full ramp with room for the approach and the runout. Look for
// a clear view beyond the crest and, in industrial areas, a covered route.
// The candidates belong to the same deterministic seed grid as VMMapTest.
static bool Select(const FWalkScene& Scene,FRun& Run)
{
    double Best=-1;
    for(int32 Trial=0;Trial<40;++Trial)
    {
        FVMRun Candidate;
        Candidate.Leg=1;
        Candidate.World=Scene.Planet;
        Candidate.Seed=Run.BaseSeed+1867*Trial;
        FVMLevel L;
        Candidate.VisitVersion=1;
        L.VisitPlan=VMVisit::Plan(Candidate);
        L.Generate(Candidate.Layout(),Scene.Planet,nullptr);
        if(L.Plan!=Scene.Plan) continue;
        for(const FVMGrade& G:L.Grades)
        {
            if(G.B.X<=G.A.X || FMath::Abs(G.B.Z-G.A.Z)<200) continue;
            for(double Length:{1650.,1470.,1320.})
            for(double Approach:{240.,90.,420.})
            {
                if(G.A.X-Approach+Length<G.B.X+65) continue;
                for(double Y=-G.Width*.5+100;Y<=G.Width*.5-100;Y+=50)
                {
                    V A(G.A.X-Approach,Y,0),B(A.X+Length,Y,0);
                    if(!VMNav::Walkable(L,A,B,125)) continue;
                    A.Z=L.Floor(A);
                    B.Z=L.Floor(B);
                    const double Change=FMath::Abs(B.Z-A.Z);
                    if(Change<195) continue;
                    const V Mid=(A+B)*.5;
                    bool Under=false;
                    for(const auto& Roof:L.Roofs)
                        if(Mid.X>Roof.Min.X && Mid.X<Roof.Max.X && Y>Roof.Min.Y && Y<Roof.Max.Y) Under=true;
                    const bool Covered=Scene.Plan==EVMPlan::Foundry || Scene.Plan==EVMPlan::Divide;
                    if(Covered && !Under) continue;
                    double Score=Length*.2+Change*2;
                    for(float Margin:{180.f,240.f,310.f,390.f,465.f})
                        if(VMNav::Walkable(L,A,B,Margin)) Score+=33;
                    const bool Forward=Scene.Ascend==(B.Z>A.Z);
                    const V Out=Forward?B:A,Axis=Forward?V::ForwardVector:-V::ForwardVector;
                    for(double Extra:{350.,800.,1250.,1720.})
                        if(VMNav::Walkable(L,Out,Out+Axis*Extra,85)) Score+=77;
                    // Prefer a centered framing of both sides of a ravine.
                    const V Perp=V::RightVector;
                    double Left=0,Right=0;
                    while(Left<800 && VMNav::Walkable(L,Mid,Mid-Perp*(Left+50),60)) Left+=50;
                    while(Right<800 && VMNav::Walkable(L,Mid,Mid+Perp*(Right+50),60)) Right+=50;
                    Score-=.4*FMath::Abs(Left-Right);
                    if(Score>Best)
                    {
                        Best=Score;
                        Run.Seed=Candidate.Seed;
                        Run.Low=A.Z<B.Z?A:B;
                        Run.High=A.Z<B.Z?B:A;
                    }
                }
            }
        }
    }
    return Best>=0;
}
}

// The only position override is the initial placement before each run.
// Exercise the pilot's ordinary walking, friction, gravity and floor sweeps
// in both directions. Optional review footage records the first pass only.
bool VMTerrainTest(AVMState* State,AVMPilot* P,APlayerController* PC,int32 Step,bool& Done)
{
    using namespace VMWalk;
    if(!State->Test || State->GetNetMode()!=NM_Standalone || Step<1) return false;
    static FRun Run;
    static const bool Capture=FParse::Param(FCommandLine::Get(),TEXT("VMTerrainCapture"));
    const int32 Take=(Step-1)/Duration;
    const int32 Index=Take/2;
    const int32 Tick=(Step-1)%Duration;
    const int32 Frame=Tick-Warm;
    const bool Reverse=(Take%2)!=0;
    if(Index>=int32(UE_ARRAY_COUNT(Scenes))) {Done=true;return true;}
    const FWalkScene& Scene=Scenes[Index];
    const bool Ascend=Scene.Ascend!=Reverse;
    auto* Movement=P->GetCharacterMovement();
    const double Half=P->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();

    if(Step==1)
    {
        Run.BaseSeed=State->Run.Seed;
        if(Capture)
        {
            Run.Directory=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Terrain"));
            IFileManager::Get().MakeDirectory(*Run.Directory,true);
            if(auto* Hud=PC->GetHUD()) Hud->bShowHUD=false;
        }
    }
    if(Tick==0)
    {
        if(!Reverse)
        {
            if(!Select(Scene,Run))
            {
                UE_LOG(LogTemp,Error,TEXT("VM WALK missing crossing world=%d plan=%s"),Scene.Planet,Scene.Name);
                return false;
            }
            State->Run.World=Scene.Planet;
            State->Run.VisitVersion=1;
            State->Run.Seed=Run.Seed;
            State->SetRoom(1,1,false);
            if(!VMNavTest(State)) return false;
            State->Pending=0;
            State->Run.Remaining=1;
            State->Drops.Reset();
        }
        State->Run.Countdown=60;
        Run.Start=Ascend?Run.Low:Run.High;
        Run.End=Ascend?Run.High:Run.Low;
        Run.Axis=(Run.End-Run.Start).GetSafeNormal2D();
        Run.Length=V::Dist2D(Run.Start,Run.End);
        Run.LastFloor=Run.Start.Z;
        Run.MaxError=Run.MaxStep=Run.LastProgress=0;
        Run.Grounded=Run.SurfaceSteps=0;
        Run.Pitch=Ascend?4.:-16.;
        Run.Yaw=Run.Axis.Rotation().Yaw;
        P->FaceStart();
        P->FOV=94;
        P->Shake=1;
        P->Guard=0;
        Movement->StopMovementImmediately();
        P->ConsumeMovementInputVector();
        P->SetActorLocationAndRotation(Run.Start+V(0,0,Half+2),FRotator(0,Run.Yaw,0),false,nullptr,ETeleportType::TeleportPhysics);
        Movement->SetMovementMode(MOVE_Walking);
        UE_LOG(LogTemp,Display,TEXT("VM WALK scene=%d world=%s plan=%s seed=%d layout=%d direction=%s start=%s end=%s"),
            Index,VM::Worlds[Scene.Planet],Scene.Name,Run.Seed,State->Run.Layout(),
            Ascend?TEXT("up"):TEXT("down"),*Run.Start.ToString(),*Run.End.ToString());
    }

    const V At=P->GetActorLocation();
    const double Floor=State->Level.Floor(At);
    const double Progress=(At-Run.Start)|Run.Axis;
    const double Remaining=Run.Length-Progress;

    // Ease the view up onto the incline and then look beyond its far lip.
    // The movement vector stays on the lane even during the head turn.
    const double Ahead=State->Level.Floor(At+Run.Axis*490);
    const double Desired=FMath::RadiansToDegrees(FMath::Atan2(Ahead-Floor,490.))*.8-6.;
    Run.Pitch+=.066*(Desired-Run.Pitch);
    const double Turn=FMath::SmoothStep(.12,.99,Progress/Run.Length);
    PC->SetControlRotation(FRotator(Run.Pitch,Run.Yaw+(Index%2?-1:1)*(Turn*11.-5.),0));
    if(Frame>=0 && Remaining>2)
    {
        const float Input=float(FMath::Min(Run.Length/1680.,Remaining/65.));
        P->AddMovementInput(Run.Axis,Input);
    }

    if(Frame>=0)
    {
        const double Error=FMath::Abs(At.Z-Half-Floor);
        const double Advance=Progress-Run.LastProgress;
        Run.MaxError=FMath::Max(Run.MaxError,Error);
        Run.MaxStep=FMath::Max(Run.MaxStep,FMath::Abs(Advance));
        if(Movement->IsMovingOnGround()) ++Run.Grounded;
        if((Floor-Run.LastFloor)*(Ascend?1:-1)>.4) ++Run.SurfaceSteps;
        Run.LastFloor=Floor;
        Run.LastProgress=Progress;
        if(Error>11 || Advance>13 || Advance<-1 || FMath::Abs(At.Y-Run.Start.Y)>4)
        {
            UE_LOG(LogTemp,Error,TEXT("VM WALK step=%d floor=%.2f feet=%.2f delta=%.2f position=%s"),
                Step,Floor,At.Z-Half,Advance,*At.ToString());
            return false;
        }
        if(Capture && !Reverse && Frame<Frames && Frame%2==1)
        {
            const int32 Number=(Index*Frames+Frame)/2;
            FScreenshotRequest::RequestScreenshot(Run.Directory/FString::Printf(TEXT("Walk-%04d.png"),Number),false,false);
        }
    }
    if(Tick==Duration-1)
    {
        const bool Success=Run.Grounded==Duration-Warm && Run.SurfaceSteps>=40 &&
            FMath::Abs(Remaining)<12 && FMath::Abs(Run.End.Z-Floor)<3;
        UE_LOG(LogTemp,Display,TEXT("VM WALK %s scene=%d distance_cm=%.1f change_cm=%.1f grade_steps=%d grounded=%d/%d max_gap_cm=%.2f max_step_cm=%.2f"),
            Success?TEXT("PASS"):TEXT("FAIL"),Index,Progress,Floor-Run.Start.Z,Run.SurfaceSteps,
            Run.Grounded,Duration-Warm,Run.MaxError,Run.MaxStep);
        Done=Take+1==2*int32(UE_ARRAY_COUNT(Scenes));
        return Success;
    }
    return true;
}
#endif // !UE_BUILD_SHIPPING
