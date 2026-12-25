#include "VMDeepBuild.h"
#if !UE_BUILD_SHIPPING
#include "VMGame.h"
#include "VMAwaken.h"
#include "VMBuild.h"
#include "VMFabricator.h"
#include "VMLink.h"
#include "VMOrdnance.h"
#include "VMRedline.h"
#include "VMRedlineShop.h"

namespace VMDeepBuild
{
bool LinkPilot()
{
    static const bool Enabled=FParse::Param(FCommandLine::Get(),TEXT("VMLinkPilot")) &&
        FParse::Param(FCommandLine::Get(),TEXT("VMDeepRun")) && FParse::Param(FCommandLine::Get(),TEXT("VMInvest"));
    return Enabled;
}

bool RedlinePilot()
{
    static const bool Enabled=LinkPilot() && FParse::Param(FCommandLine::Get(),TEXT("VMRedlinePilot"));
    return Enabled;
}

namespace
{
bool FitRedline(AVMPilot& P,FVMKit& Expected,int& Spent)
{
    const auto& R=P.State->Run;
    const int A=VMRedlineShop::Offer(R,Expected,0),B=VMRedlineShop::Offer(R,Expected,1);
    const int Current=Expected.Redline;
    int Slot=INDEX_NONE;
    // The Vanguard pilot favors eye shots and sustained fire. Keep a better
    // module through later depots, even when there is salvage to spare.
    for(int Id:{VMRedline::Deadeye,VMRedline::LastEmber,VMRedline::SkyVolley,
                VMRedline::Rimeburst,VMRedline::Splitstream,VMRedline::Faultbreaker})
    {
        if(Id==Current) break;
        if(Id==A || Id==B){Slot=Id==A?0:1; break;}
    }
    const int Cost=Slot!=INDEX_NONE && Expected.Money>=VMRedline::Price?VMRedline::Price:0;
    if(Cost)
    {
        P.Panel=VMRedlineShop::Panel;
        P.Choose(Slot);
        P.Panel=0;
        Expected.RedlinePrior=Current;
        Expected.Redline=Slot==0?A:B;
        Expected.RedlineActive=true;
        Expected.RedlineStop=R.World+1;
        Expected.RedlineRevision=(Expected.RedlineRevision+1)%32768;
        Expected.Barrier=FMath::Min(Expected.Barrier,Expected.ShieldLimit());
        Spent+=Cost;
    }
    UE_LOG(LogTemp,Display,TEXT("VM DEEP DEAL world=%d leg=%d offers=%d,%d prior=%d equipped=%d salvage=%d spent=%d [%s | %s] -> %s"),
        R.World,R.Leg,A,B,Current,P.Kit.Redline,Expected.Money,Cost,VMRedline::Name(A),VMRedline::Name(B),
        P.Kit.Overclocked()?VMRedline::Name(P.Kit.Redline):TEXT("none"));
    return P.Screen==VM::Shop && P.Kit.Redline==Expected.Redline && P.Kit.Overclocked()==bool(Expected.Redline) &&
        P.Kit.Money==Expected.Money-Spent;
}

// Estimate sustained fire with reloads. The pilot aims at eyes, so value
// the center ray more highly than the less reliable outside pellets.
float Sustained(const FVMKit& K)
{
    const float Volley=K.Arm().Impact*K.Strength()*(1+.65f*(K.Arm().Lanes-1));
    return Volley*K.MaxAmmo()/(K.Period()*K.MaxAmmo()+K.ReloadTime());
}

int GearScore(const FVMKit& K,const VMReward::FCard& C)
{
    auto After=K;
    if(!VMReward::Apply(C,After)) return -1;
    constexpr int Ordnance=1<<1,Melee=1<<2,Tactical=1<<3;
    const int Old=VMLink::Mask(K),New=VMLink::Mask(After);
    const bool Gun=C.Kind==VMReward::EKind::Gun,Blade=C.Kind==VMReward::EKind::Melee;
    const int Level=Gun?K.GunRoll.Level:Blade?K.BladeRoll.Level:K.PowerRoll.Level;
    const float Ratio=Gun?Sustained(After)/Sustained(K):1.f;
    // Prefer a new ranged primer. A close-range partner still earns a
    // switch and melee contacts count even when another primer is on cooldown.
    if(New && !Old) return 160+((New&Ordnance)?20:(New&Tactical)?15:0)+int(Gun);
    if(Old && !New) return -1;
    if((New&Ordnance) && !(Old&Ordnance)) return 132;
    if(New&~Old) return 107;
    if(Gun)
    {
        if(Ratio>1.08f) return FMath::Min(123,66+FMath::RoundToInt(90*(Ratio-1)));
        if(!Old && !Level && Ratio>.80f) return 79;
        return -1;
    }
    if(C.Id==VMOrdnance::Mender && !Blade) return -1;
    if(New && !(New&(Blade?Melee:Ordnance))) return -1;
    if(C.Tier<=Level) return -1;
    return New?71+FMath::Min(20,4*(C.Tier-Level)):Level?30:60;
}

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
    if(LinkPilot() && C.Roll.Level) return GearScore(K,C);
    switch(C.Kind)
    {
    case EKind::Path:
        // Vanguard uses Retort and Shield relay for a defensive follow-up.
        if(LinkPilot()) return 200+int(C.Id==1)+int(C.Mod==2);
        // Adrenaline, then Vital drain. An eye shot after Barrier pulse
        // shields and attacks, even without a teammate to support.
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
        // Compare potential shield per second, including both affixes.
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

bool Shop(AVMPilot& P,FVMKit& Expected,int& Spent)
{
    if(RedlinePilot() && !FitRedline(P,Expected,Spent)) return false;
    // Reserve remaining salvage for a health top-up before checking stock.
    const int HealCost=Expected.Price(6);
    if(Expected.MaxHP()-Expected.HP>=30 && Expected.Money-Spent>=HealCost)
    {
        P.Choose(6);
        Expected.Heal(60);
        Spent+=HealCost;
    }
    const auto& R=P.State->Run;
    const int Stop=R.World*12+R.Leg;
    int Slot=INDEX_NONE,Best=0;
    for(int I=0;I<4;++I)
    {
        const auto Offer=VMFabricator::Offer(R,Expected,I);
        if(Offer.Sold || !Offer.Card.Roll.Level || Spent+Offer.Price>Expected.Money) continue;
        const int Value=GearScore(Expected,Offer.Card);
        if(Value>Best){Best=Value;Slot=I;}
    }
    if(Slot==INDEX_NONE) return true;
    const auto Offer=VMFabricator::Offer(R,Expected,Slot);
    if(!VMReward::Apply(Offer.Card,Expected)) return false;
    if(Expected.StockStop!=Stop) Expected.StockSold=Expected.StockFallback=0;
    Expected.StockStop=Stop;
    Expected.StockSold|=1<<Slot;
    Spent+=Offer.Price;
    P.Panel=1;
    P.Choose(Slot);
    P.Panel=0;
    UE_LOG(LogTemp,Display,TEXT("VM DEEP STOCK world=%d slot=%d item=%d price=%d"),R.World,Slot,Offer.Card.Id,Offer.Price);
    return P.Screen==VM::Shop && VMFabricator::Offer(R,P.Kit,Slot).Sold;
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
        // Low-health protection, damage and guard. The class fork also learns
        // the other Mender passive, Triage, for stronger shields when wounded.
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
