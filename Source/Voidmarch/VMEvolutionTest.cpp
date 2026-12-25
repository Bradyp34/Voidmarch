#include "VMEvolution.h"
#if !UE_BUILD_SHIPPING
#include "VMGame.h"
#include "VMFollow.h"
#include "VMReward.h"

bool VMEvolution::TestChoices()
{
    using VMReward::EKind;
    using VMReward::FCard;
    FVMRun R;
    R.Stage=VM::Reward;
    R.VisitVersion=FVMRun::CurrentVisit;
    R.Route=3;
    int32 Hands=0,Upgrades=0;
    TSet<FString> Names;
    for(int Id=0;Id<VMFollow::Count;++Id)
    for(int Risk=0;Risk<3;++Risk)
    {
        R.Seed=100000+Id*71+Risk;
        R.Itinerary=VMTravel::Roll(R.Seed);
        R.World=Id%VMTravel::Stops;
        R.ChoiceBits=((Risk+1)<<2)|((Risk+1)<<8);
        R.Leg=3;
        FVMKit Start;
        Start.Op=Id/2;
        Start.Gun=VM::Ops[Start.Op].Gun;
        Start.Power=VM::Ops[Start.Op].Power;
        const int Path=Id%2;
        if(VMReward::Apply({EKind::Path,Path,1,1},Start) ||
            !VMReward::Apply({EKind::Path,Path,0,1},Start) || Choice(Start)) return false;
        R.Leg=6;
        const auto Cards=VMReward::Deal(R,Start);
        const auto Again=VMReward::Deal(R,Start);
        const int Slot=VMReward::BonusSlot(R,Cards);
        if((Risk>0 && (Slot<0 || Cards[Slot].Roll.Level<=0)) || (!Risk && Slot>=0)) return false;
        int Seen=0;
        for(int I=0;I<3;++I)
        {
            const auto& C=Cards[I];
            if(C!=Again[I]) return false;
            if(C.Kind!=EKind::Path) continue;
            if(C.Id!=Path || C.Tier!=2 || C.Mod<1 || C.Mod>2 || I==Slot) return false;
            Seen|=1<<C.Mod;
            const auto& Effect=Info(Id,C.Mod,2);
            const auto& Master=Info(Id,C.Mod,3);
            if(VMReward::Name(C,Start)!=Effect.Name || VMReward::Detail(C,Start)!=Effect.Effect ||
                !*Effect.Name || !*Effect.Effect || !FCString::Strcmp(Effect.Effect,Master.Effect)) return false;
            Names.Add(Effect.Name);
            auto K=Start;
            if(VMReward::Apply({EKind::Path,Path,0,2},K) || VMReward::Apply({EKind::Path,Path,3,2},K) ||
                !VMReward::Apply(C,K) || Choice(K)!=C.Mod || K.Rank!=2 || K.Path!=Path ||
                VMReward::Apply(C,K) || VMReward::Apply({EKind::Path,Path,3-C.Mod,3},K)) return false;
            const auto Next=VMReward::Deal(R,K);
            int Locked=0;
            for(const FCard& Offer:Next)
            {
                if(Offer.Kind!=EKind::Path) continue;
                if(Offer.Mod!=C.Mod || Offer.Id!=Path || Offer.Tier!=3 || VMReward::Detail(Offer,K)!=Master.Effect ||
                    !VMReward::Apply(Offer,K) || K.Rank!=3 || Choice(K)!=C.Mod) return false;
                ++Locked;
            }
            if(Locked!=1) return false;
            for(const auto& Offer:VMReward::Deal(R,K)) if(Offer.Kind==EKind::Path) return false;
            ++Upgrades;
        }
        if(Seen!=6) return false;
        // A pilot who earned rank two before evolutions still gets to choose.
        auto Legacy=Start;
        Legacy.Rank=2;
        Seen=0;
        for(const auto& C:VMReward::Deal(R,Legacy))
        {
            if(C.Kind!=EKind::Path) continue;
            auto Copy=Legacy;
            if(!VMReward::Apply(C,Copy) || Copy.Rank!=3 || !Choice(Copy)) return false;
            Seen|=1<<Copy.Evolution;
        }
        if(Seen!=6 || Start.Evolution || Start.Rank!=1) return false;
        ++Hands;
    }
    UE_LOG(LogTemp,Display,TEXT("VM EVOLUTION choices=%d hands=%d upgrades=%d"),Names.Num(),Hands,Upgrades);
    return Names.Num()==2*VMFollow::Count && Hands==VMFollow::Count*3 && Upgrades==Hands*2;
}
#endif
