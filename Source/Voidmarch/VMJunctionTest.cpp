#include "VMJunction.h"
#if !UE_BUILD_SHIPPING
#include "VMJunctionLayout.h"
#include "VMRouteMap.h"

bool VMJunction::Test(AVMState& S,AVMPilot& P)
{
    if(!S.Test || P.GetNetMode()!=NM_Standalone) return false;
    for(int Members=1;Members<=4;++Members)
        for(int A=0;A<=Members;++A)
            for(int B=0;B<=Members-A;++B)
            {
                const FVotes Votes{Members,A,B};
                if((Votes.Result()==Shelter)!=(A>Members-A) ||
                   (Votes.Result()==Overload)!=(B>Members-B)) return false;
            }
    TGuardValue<FVMKit> Kit(P.Kit,FVMKit());
    TGuardValue<FVMRun> Run(S.Run,FVMRun());
    TGuardValue<FVMLevel> Level(S.Level,FVMLevel());
    TGuardValue<TArray<FVMFoe>> Foes(S.Foes,{});
    TGuardValue<float> Guard(P.Guard,0),Harm(P.Harm,0),Volume(P.Volume,0),Msg(P.MessageTime,0);
    auto& R=S.Run;
    R.World=0; R.Leg=2; R.Stage=VM::Fight;
    R.VisitVersion=3; R.Seed=481537;
    FVMLevel Old;
    VMRouteMap::Preview(R,Old);
    if(Site(R) || Old.JunctionPath) return false;
    R.Junction=Overload;
    if(Valid(R)) return false;
    R.VisitVersion=4;
    R.Junction=0;
    if(!Site(R) || !Valid(R) || Enhanced(R)) return false;
    for(int I=0;I<144;++I)
    {
        R.Seed=481537+I*65;
        R.Route=I%3;
        R.VisitVersion=3;
        VMRouteMap::Preview(R,Old);
        R.VisitVersion=4;
        VMRouteMap::Preview(R,S.Level);
        const FVector At=Location(S);
        if(!S.Level.JunctionPath || S.Level.Spawns!=Old.Spawns || S.Level.Stations!=Old.Stations ||
           S.Level.Grades!=Old.Grades || !S.Clear(At+FVector(200,0,120),At+FVector(0,0,120)) ||
           At.Z!=S.Level.Floor(At)) return false;
        const double Z=At.Z+155;
        if(!S.Clear(S.Level.Start+FVector(0,0,Z),At+FVector(0,0,155)) ||
            !S.Clear(At+FVector(0,0,155),At+FVector(820,0,155))) return false;
    }
    using namespace VMJunctionLayout;
    if(Hit({53,176})!=0 || Hit({1100,410})!=1 || Hit({702,724})!=-1 ||
        Hit({148,741})!=2 || Hit({1000,761})!=3) return false;

    R.Leg=3; R.Route=3; R.ChoiceBits=3<<2;
    R.WaveBand=3; R.Countdown=0;
    VMRouteMap::Preview(R,S.Level);
    auto& Source=S.Foes.AddDefaulted_GetRef();
    Source.Boss=true;Source.HP=100;Source.Arrival=.25f;
    const FVector Here=P.GetActorLocation();
    R.Junction=Shelter;
    Step(S,.1f);
    if(R.GridTime>=0 || Protected(P)) return false;
    Source.Arrival=1;
    Step(S,.1f);
    if(R.GridTime!=Duration || !FMath::IsNearlyEqual(S.Level.Floor(R.GridPoint),R.GridPoint.Z)) return false;
    R.GridPoint=Here;
    P.Kit.HP=100;
    P.Wound(20);
    const float ShieldHit=100-P.Kit.HP;
    R.GridPoint=Here+FVector(0,ShelterRadius+1,0);
    if(Protected(P)) return false;
    P.Guard=0;
    const float Before=P.Kit.HP;
    P.Wound(20);
    if(ShieldHit<=0 || !FMath::IsNearlyEqual(2*ShieldHit,Before-P.Kit.HP,.01f)) return false;
    R.GridPoint=Here;
    Step(S,Duration);
    Step(S,1);
    if(Protected(P) || R.GridTime!=0) return false;

    P.Guard=0;
    R.Junction=Overload;
    R.ResetEncounter();
    Step(S,.016f);
    if(!Danger(P) || R.GridTime!=Warning || !Enhanced(R)) return false;
    const float HP=P.Kit.HP;
    Step(S,Warning-.01f);
    if(HP!=P.Kit.HP || !Danger(P)) return false;
    R.GridPoint+=FVector(0,ShockRadius+1,0);
    Source.Pos=R.GridPoint;
    Source.Attack=.4f;
    // Additions can move the array, so use indices after this point.
    FVMFoe Mob;
    Mob.Arrival=1;Mob.HP=100;Mob.Pos=R.GridPoint;
    S.Foes.Add(Mob);
    Mob.ControlLock=1;
    S.Foes.Add(Mob);
    Mob.ControlLock=0;
    Mob.Pos=Here;
    S.Foes.Add(Mob);
    Step(S,.02f);
    if(HP!=P.Kit.HP || Danger(P) || R.GridStrike!=1) return false;
    if(S.Foes[0].Attack>0 || S.Foes[0].Freeze!=.38f || S.Foes[1].Freeze!=1.6f ||
        S.Foes[2].Freeze>0 || S.Foes[3].Freeze>0) return false;
    Step(S,4.5f);
    if(!Danger(P)) return false;
    Step(S,Warning);
    if(P.Kit.HP>=HP || R.GridStrike!=2 || Danger(P) || S.Foes[3].Freeze>0) return false;
    S.Foes[0].HP=0;
    Step(S,5);
    if(R.GridTime>=0 || Danger(P)) return false;
    R.Stage=VM::Gate;
    const auto Depot=VMRouteMap::Next(R,0);
    UE_LOG(LogTemp,Display,TEXT("VM JUNCTION 144 paired layouts, shelter hit=%.1f, normal hit=%.1f, strike=%.1f"),
        ShieldHit,Before-HP,HP-P.Kit.HP);
    return !Depot.Junction && !Boss(Depot) && !Enhanced(Depot);
}
#endif
