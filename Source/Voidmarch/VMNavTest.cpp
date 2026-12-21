#include "VMGame.h"

namespace VMNav
{
    FVector Project(FVector P, const TArray<FBox>& Boxes, float Extent);
    int32 Choose(const FVMFoe& F,float Distance,bool ChargingLane);
    bool Shoots(int32 Pattern);
    FVector Orb(const FVMFoe& F,const FVMStrike& Shot,float Progress);

    static bool AttackTest()
    {
        TSet<int32> Seen;
        FVMFoe F;
        F.Source=FVector(0,0,0);
        F.Target=FVector(900,120,0);
        F.MaxHP=100;
        for(int Role=0;Role<3;Role++)
        for(int Form=0;Form<18;Form++)
        for(int Phase=0;Phase<=3;Phase++)
        for(int Seq=0;Seq<3;Seq++)
        for(float Distance:{100.f,450.f,950.f})
        {
            F.Type=Role;
            F.Variant=Form;
            F.Boss=Phase>0;
            F.HP=Phase==0?100.f:130.f-Phase*33.f;
            if(F.Phase()!=FMath::Max(0,Phase-1)) return false;
            F.Sequence=Seq;
            F.Pattern=Choose(F,Distance,true);
            if(Seen.Contains(F.Pattern)) continue;
            Seen.Add(F.Pattern);
            const auto Strikes=F.Strikes();
            if(Strikes.IsEmpty() || Strikes.Num()>5 || !F.SkillName()[0]) return false;
            for(const auto& Zone:Strikes)
            {
                if(Zone.At<=.2f || Zone.At>=1 || Zone.Radius<=0 ||
                    Zone.A.ContainsNaN() || Zone.B.ContainsNaN()) return false;
                if(!Shoots(F.Pattern)) continue;
                const FVector Middle=Orb(F,Zone,(Zone.At+.2f)*.5f);
                const FVector End=Orb(F,Zone,Zone.At);
                if(Middle.Z<30 || FVector::Dist(End,Zone.B+FVector(0,0,14))>.1) return false;
            }
        }
        UE_LOG(LogTemp,Display,TEXT("VMNavTest reached %d distinct attack patterns across 3 roles and 3 boss phases"),Seen.Num());
        return Seen.Num()==12;
    }
}

// Test the deployed geometry without moving a live player or consuming
// stream state. A Bulwark walks from each arrival to the deployment lane
// in short strides, using the same line tests and steering as Simulate.
bool VMNavTest(AVMState* State)
{
    if (!State || State->Level.Spawns.IsEmpty()) return false;
    if (!VMNav::AttackTest())
    {
        UE_LOG(LogTemp,Error,TEXT("VMNavTest invalid attack geometry or phase selection"));
        return false;
    }
    const FVMLevel& L=State->Level;
    const FVector Eye=L.Start+FVector(0,0,156);
    const float FloorDistance=State->Trace(Eye,-FVector::UpVector,2000);
    const float WallDistance=State->Trace(Eye,-FVector::ForwardVector,2000);
    if (FMath::Abs(FloorDistance-156)>.1f ||
        FMath::Abs(WallDistance-(Eye.X-L.Bounds.Min.X))>.1 ||
        State->Clear(Eye,Eye-FVector(640,0,0)) ||
        !State->Clear(Eye,Eye+FVector(0,0,512)))
    {
        UE_LOG(LogTemp,Error,TEXT("VMNavTest ray mismatch floor=%.2f wall=%.2f"),FloorDistance,WallDistance);
        return false;
    }
    int32 Routed=0;
    for (int32 I=0;I<L.Spawns.Num();++I)
    {
        FVector Pos=L.Spawns[I];
        constexpr float Width=53;
        if (!State->Clear(Pos,L.Start,Width)) ++Routed;
        for (int32 Step=0; Step<240 && FVector::Dist2D(Pos,L.Start)>115; ++Step)
        {
            const FVector Goal=State->Clear(Pos,L.Start,Width-.5f) ? L.Start : State->Waypoint(Pos,L.Start);
            const FVector Next=VMNav::Project(Pos+(Goal-Pos).GetClampedToMaxSize(58),L.Solids,Width);
            if (!State->Clear(Pos,Next,Width-1))
            {
                UE_LOG(LogTemp,Error,TEXT("VMNavTest obstruction at spawn %d step %d"),I,Step);
                return false;
            }
            Pos=Next;
        }
        if (FVector::Dist2D(Pos,L.Start)>115)
        {
            UE_LOG(LogTemp,Error,TEXT("VMNavTest no route from spawn %d layout %d"),I,State->Run.Layout());
            return false;
        }
    }
    UE_LOG(LogTemp,Display,TEXT("VMNavTest rays passed, %d spawns reached start, %d required pathfinding"),L.Spawns.Num(),Routed);
    return true;
}
