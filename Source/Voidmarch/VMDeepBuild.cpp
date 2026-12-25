#include "VMDeepBuild.h"
#if !UE_BUILD_SHIPPING
#include "VMGame.h"
#include "VMAwaken.h"
#include "VMBuild.h"
#include "VMOrdnance.h"

namespace VMDeepBuild
{
namespace
{
// A solo Mender hitting eyes with the Pulse rifle can reliably trigger
// Arc spool, Sunstamp and the reload pair. Don't plan around melee kills.
int SurgeScore(int Id)
{
    switch(Id)
    {
    case VMSurge::Spool: return 96;
    case VMSurge::Sun: return 80;
    case VMSurge::Thorns: return 89;
    case VMSurge::Blood: return 85;
    case VMSurge::Bell: case VMSurge::Bloom: return 72;
    case VMSurge::Meteor: case VMSurge::Choir: return 65;
    case VMSurge::Vortex: return 55;
    default: return 0;
    }
}

int Score(const FVMRun& R,const FVMKit& K,const VMReward::FCard& C)
{
    using VMReward::EKind;
    switch(C.Kind)
    {
    case EKind::Path:
        // Adrenaline, then Vital drain. An eye shot after Restore pulse
        // heals and attacks, even without a teammate to support.
        return 200+int(C.Id==1)+int(C.Mod==1);
    case EKind::Surge:
    {
        const int Value=SurgeScore(C.Id);
        if(!Value) return 0;
        if(VMSurge::Owned(K,VMSurge::Partner(C.Id))) return Value+70;
        if(C.Mod && Value<=SurgeScore(C.Mod-1)) return 0;
        return Value;
    }
    case EKind::Artifact:
    {
        // Siphon, Second heart, Carapace and Split core give immediate
        // value. Bounty has more time to pay for purchases on early stops.
        constexpr int Priority[]={95,75,68,60,32,91,62,50,93,98,18,77};
        static_assert(UE_ARRAY_COUNT(Priority)==UE_ARRAY_COUNT(VM::Artifacts));
        return Priority[C.Id]+(C.Id==7 && R.World<2?24:0);
    }
    case EKind::Upgrade:
    {
        // Prefer health, armor, rifle damage and weak points. Keep the
        // ordinary no-swap option ahead of gear the pilot doesn't use.
        constexpr int Priority[]={36,25,46,58,63,10,76,35,10,78,12,53,48,71};
        return Priority[C.Id]+5*(C.Tier-1);
    }
    case EKind::Spell:
    {
        if(C.Id!=K.Power || C.Id!=VMOrdnance::Mender) return -1;
        // Compare potential healing per second, including both affixes.
        const float Ratio=C.Roll.Strength()*K.PowerRoll.Recharge()/
            (K.PowerRoll.Strength()*C.Roll.Recharge());
        return Ratio>1.05f?FMath::Min(90,50+FMath::RoundToInt(80*(Ratio-1))):-1;
    }
    default: return -1;
    }
}
}

int Pick(const FVMRun& R,const FVMKit& K,const VMReward::FHand& Cards)
{
    int Best=0;
    int Value=Score(R,K,Cards[0]);
    for(int I=1;I<3;++I)
    {
        const int Candidate=Score(R,K,Cards[I]);
        if(Candidate>Value){Best=I; Value=Candidate;}
    }
    return Best;
}

bool Prefer(const FVMRun& R,const FVMKit& K,const VMReward::FCard& Next,const VMReward::FCard& Current)
{
    return Score(R,K,Next)>Score(R,K,Current);
}

void Spend(AVMPilot& P)
{
    if(!P.State || !P.State->Test || !P.HasAuthority() || P.GetNetMode()!=NM_Standalone) return;
    const auto& R=P.State->Run;
    const auto& K=P.Kit;
    if(R.Stage!=VM::Gate || !K.Claimed || K.HP<=0) return;

    // Eye hits are more frequent than casts. If no eye relic is available,
    // prefer sustain, then a first-hit bonus, then reactive damage.
    for(int Id:{9,1,0,7,8,6,3,5,2,11})
    {
        if(!K.Has(Id)) continue;
        if(VMAwaken::Active(K)!=Id) P.Act(96,Id,FVector::ForwardVector);
        break;
    }

    // Follow three complete routes in each equipped tree. Re-read the
    // real bag option after every purchase. No resets or paid exchanges.
    const int Before=K.Insights;
    for(int Panel=1;Panel<VMBuild::Tabs(K) && K.Insights>0;++Panel)
    {
        const int Tree=VMBuild::Tree(K,Panel);
        if(Tree<0) continue;
        // Low-health healing, damage and guard. The class fork also learns
        // the other Mender passive, Triage, for critical health recovery.
        for(int Row:{14,15,18,0,1,Tree==VMBuild::Class?4:3,7,8,11})
        {
            if(!K.Insights) break;
            if(VMBuild::Has(K,Tree,Row)) continue;
            const auto Offer=VMBuild::Option(R,K,Panel,Row);
            if(Offer.Ready) P.Act(91,Offer.Code,FVector::ForwardVector);
        }
    }
    // A trigger that occurs often is worth mastering first. Prefer a
    // focused boss hit, then let the other trees sustain the pilot.
    for(int Panel=1;Panel<VMBuild::Tabs(K) && K.Insights>=7;++Panel)
    {
        const int Tree=VMBuild::Tree(K,Panel);
        if(Tree<0) continue;
        const int Lane=Tree==VMBuild::Class || Tree==VMSurge::Thorns?3:1;
        for(int Row=7*(Lane-1)+3;Row<7*Lane;++Row)
        {
            const auto Offer=VMBuild::Option(R,K,Panel,Row);
            if(!Offer.Ready || Offer.Specialize!=Lane) continue;
            P.Act(91,Offer.Code,FVector::ForwardVector);
            UE_LOG(LogTemp,Display,TEXT("VM DEEP MASTERY tree=%d path=%d rank=%d"),Tree,Lane,VMBuild::Rank(K,Tree));
            break;
        }
    }
    UE_LOG(LogTemp,Display,TEXT("VM DEEP BUILD world=%d leg=%d path=%d rank=%d evolution=%d surges=%x relics=%x awakening=%d spent=%d insight=%d"),
        R.World,R.Leg,K.Path,K.Rank,K.Evolution,uint32(K.Surges),uint32(K.Relics),VMAwaken::Active(K),Before-K.Insights,K.Insights);
}
}
#endif
