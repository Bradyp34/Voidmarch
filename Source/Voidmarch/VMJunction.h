#pragma once

#include "VMGame.h"

namespace VMJunction
{
    constexpr int FocusId=8;
    enum ERoute : int32 { Bypass, Shelter, Overload };
    constexpr float ShelterRadius=480.f,ShockRadius=345.f,Warning=2.6f,Duration=18.f;
    inline bool Eligible(const FVMRun& R){return R.VisitVersion>=4 && R.Destination()==0 && R.Leg==2;}
    inline bool Site(const FVMRun& R){return Eligible(R) && R.Stage>=VM::Fight && R.Stage<=VM::Gate;}
    inline bool Arena(const FVMRun& R){return R.VisitVersion>=4 && R.Destination()==0 && R.Leg==3;}
    inline bool Enhanced(const FVMRun& R){return Arena(R) && R.Junction==Overload;}
    inline bool Boss(const FVMRun& R){return Arena(R) && R.Stage==VM::Fight && R.Junction!=Bypass;}
    inline bool Valid(const FVMRun& R){return R.Junction==Bypass ||
        ((Eligible(R) || Arena(R)) && (R.Junction==Shelter || R.Junction==Overload));}

    FVector Location(const AVMState& S);
    bool Near(const AVMPilot& P);
    bool Protected(const AVMPilot& P);
    bool Danger(const AVMPilot& P);
    struct FVotes
    {
        int Crew=0,Shield=0,Storm=0;
        int Needed() const {return Crew/2+1;}
        int Result() const {return Shield>=Needed()?Shelter:Storm>=Needed()?Overload:Bypass;}
    };
    int Choice(const AVMPilot& P);
    FVotes CountVotes(const AVMState& S);
    void Recount(AVMState& S);
    void Commit(AVMPilot& P,int Ballot);
    void Step(AVMState& S,float Dt);
#if !UE_BUILD_SHIPPING
    bool Test(AVMState& S,AVMPilot& P);
    void NetCheck(AVMState& S);
#endif
}
