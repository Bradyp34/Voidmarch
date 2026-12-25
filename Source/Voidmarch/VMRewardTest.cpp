#include "VMGame.h"
#include "VMArchive.h"
#if !UE_BUILD_SHIPPING
#include "VMReward.h"
#include "VMJunction.h"
#include "VMEconomy.h"
#include "VMPressure.h"
#include "VMSurge.h"

namespace
{
bool HighRoll(int32 Code)
{
    // Minimum top-quarter values for power, radius, root, stun, cooldown,
    // speed, stability, loading and capacity, in their serialized units.
    constexpr int Floor[]={0,15,27,16,8,20,10,22,22,27};
    const int Stat=Code/100;
    return Stat>0 && Stat<int(UE_ARRAY_COUNT(Floor)) && Code%100>=Floor[Stat];
}

bool TestRouteRewards()
{
    using namespace VMReward;
    int Hands=0,Elite=0,Stacked=0,Slots=0,Kinds=0,Surges[3]={},Pairs[3]={};
    for(int Sample=0;Sample<192;++Sample)
    {
        FVMRun R;
        R.VisitVersion=FVMRun::CurrentVisit;
        R.Stage=VM::Reward;
        R.World=Sample%6;
        R.Seed=173391+Sample*137;
        R.XP=450;
        R.ClearMask=1;
        FVMKit K;
        K.Op=Sample%int(UE_ARRAY_COUNT(VM::Ops));
        K.Gun=VM::Ops[K.Op].Gun;
        K.Power=VM::Ops[K.Op].Power;
        K.Rank=(Sample/3)%4;
        K.Path=K.Rank?Sample%2:INDEX_NONE;
        K.Relics=Sample%2?4095:0;
        K.Surges=Sample%5==0?7:Sample%5==1?0:1;
        for(R.Leg=1;R.Leg<=R.RoomCount();++R.Leg)
        {
            int PreviousPay=0;
            for(int Rank=0;Rank<3;++Rank)
            {
                if(R.Leg==1 && Rank!=1) continue;
                R.Route=R.Boss()?3:R.Cache()?4:Rank;
                // Force opposite choices so a stale lock on the last boss fails.
                R.ChoiceBits=((1+(R.Leg>=5?2-Rank:Rank))<<2) | (R.Leg>=5?((Rank+1)<<8):0);
                const int Pay=VMEconomy::ClearPay(R);
                if(R.Danger()!=Rank || Pay<=PreviousPay) return false;
                PreviousPay=Pay;
                const auto A=Deal(R,K),B=Deal(R,K);
                const int Bonus=R.Leg==1?0:Rank,Slot=BonusSlot(R,A);
                if((Slot>=0)!=(Bonus>0) || Slot>2 || ChargedSlot(R,A)>=0) return false;
                if(Slot>=0 && !A[Slot].Roll.Level) return false;
                const int Tier=VMPressure::GunTier(R);
                int Paths=0;
                bool Gun=false,Keep=false;
                for(int I=0;I<3;++I)
                {
                    const auto& Card=A[I];
                    auto Copy=K;
                    if(Card!=B[I] || Card==A[(I+1)%3] || !Apply(Card,Copy)) return false;
                    if(Card.Kind==EKind::Path) ++Paths;
                    if(Card.Kind==EKind::Gun) Gun=true;
                    if(Card.Kind==EKind::Upgrade || Card.Kind==EKind::Artifact ||
                       (Card.Kind==EKind::Surge && Card.Mod==0)) Keep=true;
                    if(!Card.Roll.Level) continue;
                    if(Card.Roll.Level!=Tier+(I==Slot?Bonus:0)) return false;
                    const int Book=Card.Kind==EKind::Gun?1:Card.Kind==EKind::Melee?3:2;
                    if(!VMArchive::MayDrop(R,Book,Card.Id)) return false;
                    if(I==Slot && Rank==2)
                    {
                        if(!HighRoll(Card.Roll.First) || !HighRoll(Card.Roll.Second)) return false;
                        ++Elite;
                        Slots|=1<<I;
                        Kinds|=1<<int(Card.Kind);
                    }
                }
                if((R.Leg==1 && !Gun) || (!Paths && !Keep) ||
                   Paths!=(R.Boss() && K.Rank<3?(K.Evolution?1:2):0)) return false;
                if(R.World==0 && R.Leg==3)
                {
                    auto Over=R;
                    Over.Junction=VMJunction::Overload;
                    const auto Boosted=Deal(Over,K);
                    const int Charged=ChargedSlot(Over,Boosted);
                    if(Charged<0 || Boosted[Charged].Roll.Level!=Tier+Bonus+2) return false;
                    if(Bonus)
                    {
                        auto Promoted=A[Slot];
                        Promoted.Tier+=2;
                        Promoted.Roll.Level+=2;
                        if(Charged!=Slot || Boosted[Slot]!=Promoted) return false;
                        ++Stacked;
                    }
                }
                if(R.Leg==5 && K.Surges!=7) Surges[Rank]+=int(VMSurge::Offer(R,K)>=0);
                if(R.Cache() && K.Surges==1) Pairs[Rank]+=int(VMSurge::Offer(R,K)==VMSurge::Sun);
                ++Hands;
            }
        }
    }
    UE_LOG(LogTemp,Display,TEXT("VM ROUTE REWARDS hands=%d elite=%d stacked=%d surges=%d,%d,%d pairs=%d,%d,%d"),
        Hands,Elite,Stacked,Surges[0],Surges[1],Surges[2],Pairs[0],Pairs[1],Pairs[2]);
    constexpr int All=(1<<int(EKind::Gun))|(1<<int(EKind::Melee))|(1<<int(EKind::Grenade))|(1<<int(EKind::Spell));
    return Hands==192*16 && Elite==192*5 && Stacked==64 && Slots==7 && Kinds==All &&
        Surges[0]<Surges[1] && Surges[1]<Surges[2] && Pairs[0]<Pairs[1] && Pairs[1]<Pairs[2];
}

bool TestBonusHand()
{
    using namespace VMReward;
    int Hands=0,Worlds=0,Elite=0,Slots=0,Types=0,Artifacts=0;
    for(int Op=0;Op<int(UE_ARRAY_COUNT(VM::Ops));++Op)
    for(int Depth=0;Depth<VMTravel::Stops;++Depth)
    for(int Rank=0;Rank<3;++Rank)
    for(int State=0;State<4;++State)
    {
        FVMRun R;
        R.Stage=VM::Reward; R.World=Depth; R.Leg=2; R.Route=Rank;
        R.Seed=481537+137*Hands;
        R.VisitVersion=FVMRun::CurrentVisit;
        R.Itinerary=VMTravel::Roll(R.Seed);
        R.ChoiceBits=(Rank+1)<<2;
        R.Charge=1;
        FVMKit K;
        K.Op=Op; K.Gun=VM::Ops[Op].Gun; K.Blade=VM::Ops[Op].Blade; K.Power=VM::Ops[Op].Power;
        if(State&1)
        {
            R.XP=900; R.ClearMask=7;
            R.GunMask=(1<<UE_ARRAY_COUNT(VM::Guns))-1;
            R.PowerMask=(1<<UE_ARRAY_COUNT(VM::Powers))-1;
            R.BladeMask=(1<<UE_ARRAY_COUNT(VM::Blades))-1;
            K.Power=7;
        }
        if(State&2){K.Relics=(1<<UE_ARRAY_COUNT(VM::Artifacts))-1; K.Surges=7;}
        auto OrdinaryOnly=[&]()
        {
            if(R.BonusCache()) return false;
            const auto A=Deal(R,K),B=BonusHand(R,K);
            for(int I=0;I<3;++I) if(A[I]!=B[I]) return false;
            return true;
        };
        R.ObjectiveBonus=FVMRun::MissedBonus;
        if(!OrdinaryOnly()) return false;
        const auto Original=Deal(R,K);
        R.ObjectiveBonus=FVMRun::EarnedBonus;
        R.Leg=3;
        if(!OrdinaryOnly()) return false;
        R.Leg=2;
        R.Stage=VM::Fight;
        if(!OrdinaryOnly()) return false;
        R.Stage=VM::Reward;
        if(!R.BonusCache()) return false;
        const auto A=BonusHand(R,K),Standard=Deal(R,K),B=BonusHand(R,K);
        const int Featured=BonusSlot(R,A);
        if((Featured>=0)!=(Rank>0) || Featured>2 || ChargedSlot(R,A)!=INDEX_NONE) return false;
        int Gear=0,Keep=0;
        for(int I=0;I<3;++I)
        {
            const auto& C=A[I];
            auto Copy=K;
            if(Original[I]!=Standard[I] || C!=B[I] || C.Kind==A[(I+1)%3].Kind ||
                !Apply(C,Copy) || Copy.Money!=K.Money || Copy.Surges!=K.Surges) return false;
            for(const auto& D:Standard) if(C.Kind==D.Kind && C.Id==D.Id) return false;
            if(C.Kind==EKind::Upgrade)
            {
                if(C.Tier!=(Rank==2?2:1) || (C.Id==5 && K.Power==7)) return false;
                ++Keep;
            }
            else if(C.Kind==EKind::Artifact)
            {
                if(K.Has(C.Id) || !Copy.Has(C.Id)) return false;
                ++Artifacts;
            }
            else
            {
                const bool Gun=C.Kind==EKind::Gun,Blade=C.Kind==EKind::Melee;
                if(!VMArchive::MayDrop(R,Gun?1:Blade?3:2,C.Id) || C.Id==(Gun?K.Gun:Blade?K.Blade:K.Power) ||
                    C.Roll.Level!=VMPressure::GunTier(R)+(I==Featured?Rank:0)) return false;
                ++Gear;
                if(I==Featured && Rank==2)
                {
                    if(!HighRoll(C.Roll.First) || !HighRoll(C.Roll.Second)) return false;
                    Slots|=1<<I;
                    Types|=1<<int(C.Kind);
                    ++Elite;
                }
            }
        }
        if(!Gear || Keep!=1) return false;
        Worlds|=1<<R.Destination();
        ++Hands;
    }
    UE_LOG(LogTemp,Display,TEXT("VM BONUS CACHE hands=%d elite=%d artifacts=%d destinations=%x slots=%d kinds=%x"),
        Hands,Elite,Artifacts,Worlds,Slots,Types);
    constexpr int All=(1<<int(EKind::Gun))|(1<<int(EKind::Melee))|(1<<int(EKind::Grenade))|(1<<int(EKind::Spell));
    return Elite*3==Hands && Slots==7 && Types==All && Artifacts>0 && Worlds==VMTravel::Mask;
}

bool TestOverloadCache()
{
    using namespace VMReward;
    constexpr int Samples=2048;
    int Kinds=0,Slots=0,Replaced=0;
    for(int I=0;I<Samples;++I)
    {
        FVMRun R;
        // Pre-expedition saves keep the exact old hand and +2 Overload.
        R.Stage=VM::Reward; R.VisitVersion=5;
        R.World=0; R.Leg=3; R.Route=3; R.ChoiceBits=(1+I%3)<<2;
        R.Seed=100103+I*337;
        if(I%4<2)
        {
            R.GunMask=(1<<UE_ARRAY_COUNT(VM::Guns))-1;
            R.BladeMask=(1<<UE_ARRAY_COUNT(VM::Blades))-1;
            R.PowerMask=(1<<UE_ARRAY_COUNT(VM::Powers))-1;
        }
        FVMKit K;
        K.Op=I%int(UE_ARRAY_COUNT(VM::Ops));
        K.Gun=VM::Ops[K.Op].Gun; K.Power=VM::Ops[K.Op].Power;
        K.Rank=(I/4)%4; K.Path=K.Rank?I%2:-1;
        const auto Ordinary=Deal(R,K);
        if(ChargedSlot(R,Ordinary)!=INDEX_NONE) return false;
        R.Junction=VMJunction::Shelter;
        const auto Shelter=Deal(R,K);
        if(ChargedSlot(R,K)!=INDEX_NONE) return false;
        R.Junction=VMJunction::Overload;
        R.Stage=VM::Fight;
        const auto Preview=Deal(R,K);
        const int Slot=ChargedSlot(R,K);
        R.Stage=VM::Reward;
        const auto Boosted=Deal(R,K);
        if(Slot<0 || Slot>2 || Slot!=ChargedSlot(R,Boosted)) return false;
        Slots|=1<<Slot;
        const auto C=Boosted[Slot];
        if(C.Roll.Level!=VMPressure::GunTier(R)+2 || C.Tier!=C.Roll.Level) return false;
        Kinds|=1<<int(C.Kind);
        const int Book=C.Kind==EKind::Gun?1:C.Kind==EKind::Melee?3:2;
        if(!VMArchive::MayDrop(R,Book,C.Id) || (Book==1 && C.Id==K.Gun)) return false;
        auto Before=Ordinary[Slot];
        if(Before.Roll.Level)
        {
            Before.Roll.Level+=2;
            Before.Tier+=2;
            if(Before!=C) return false;
        }
        else
        {
            if(Before.Kind!=EKind::Upgrade && Before.Kind!=EKind::Artifact) return false;
            for(const auto& Card:Ordinary) if(Card.Roll.Level) return false;
            ++Replaced;
        }
        R.VisitVersion=3;
        const auto Legacy=Deal(R,K);
        if(ChargedSlot(R,Legacy)!=INDEX_NONE) return false;
        for(int J=0;J<3;++J)
        {
            auto Copy=K;
            if(Ordinary[J]!=Shelter[J] || Ordinary[J]!=Legacy[J] || Preview[J]!=Boosted[J] ||
                (J!=Slot && Ordinary[J]!=Boosted[J]) || Boosted[J]==Boosted[(J+1)%3] ||
                !Apply(Boosted[J],Copy)) return false;
            if(J==Slot && (Book==1?Copy.GunRoll:Book==2?Copy.PowerRoll:Copy.BladeRoll)!=C.Roll) return false;
        }
        // A decision made while securing the relay cannot change its own cache,
        // including any Surge that appeared before the boss.
        R.VisitVersion=FVMRun::CurrentVisit; R.Leg=2; R.Route=I%3;
        const auto Relay=Deal(R,K);
        if(ChargedSlot(R,Relay)!=INDEX_NONE) return false;
        R.Junction=VMJunction::Bypass;
        const auto Untouched=Deal(R,K);
        for(int J=0;J<3;++J) if(Untouched[J]!=Relay[J]) return false;
    }
    constexpr int All=(1<<int(EKind::Gun))|(1<<int(EKind::Melee))|(1<<int(EKind::Grenade))|(1<<int(EKind::Spell));
    UE_LOG(LogTemp,Display,TEXT("VM OVERLOAD CACHE hands=%d fallback=%d kinds=%d slots=%d"),Samples,Replaced,Kinds,Slots);
    return Kinds==All && Slots==7 && Replaced>0 && Replaced<Samples;
}
}

bool VMReward::Test()
{
    if(!TestOverloadCache() || !TestRouteRewards() || !TestBonusHand()) return false;
    int SlotMasks[int(EKind::Surge)+1]={};
    int Hands=0,NoGuns=0;
    for(int Op=0;Op<int(UE_ARRAY_COUNT(VM::Ops));++Op)
    for(int Sample=0;Sample<24;++Sample)
    for(int Leg=1;Leg<=12;++Leg)
    {
        FVMRun R;
        R.Leg=Leg; R.World=Sample%6;
        R.Seed=150308+Sample*7919;
        R.Route=R.Boss()?3:R.Cache()?4:Leg==1?1:Sample%3;
        FVMKit K;
        K.Op=Op; K.Rank=Sample/6; K.Path=K.Rank?Sample%2:-1;
        K.Power=Sample%8; K.Gun=Sample%6;
        K.Relics=Sample%4==0?4095:1<<(Sample%12);
        const auto A=Deal(R,K),B=Deal(R,K);
        int Paths=0;
        bool Keep=false,Gun=false;
        for(int I=0;I<3;++I)
        {
            auto Copy=K;
            const FCard C=A[I];
            if(C==A[(I+1)%3] || C!=B[I] || !Apply(C,Copy) || Copy.Money!=K.Money ||
                Name(C,K).IsEmpty() || Detail(C,K).IsEmpty()) return false;
            SlotMasks[int(C.Kind)]|=1<<I;
            if(C.Kind==EKind::Path)
            {
                if(!R.Boss() || Copy.Rank!=K.Rank+1 || Copy.Path!=C.Id ||
                   Apply({EKind::Path,1-C.Id,0,Copy.Rank+1},Copy) || Apply(C,Copy)) return false;
                ++Paths;
            }
            if(C.Kind==EKind::Upgrade && C.Tier!=(R.Boss() || R.Route==2?2:1)) return false;
            if(C.Kind==EKind::Gun && ((R.Leg==1 && Copy.Gun==K.Gun) || Copy.GunRoll!=C.Roll || !VMArchive::MayDrop(R,1,Copy.Gun))) return false;
            if(C.Kind==EKind::Artifact && (!Copy.Has(C.Id) || K.Has(C.Id))) return false;
            if((C.Kind==EKind::Spell || C.Kind==EKind::Grenade) && (Copy.PowerRoll!=C.Roll || Copy.Power!=C.Id ||
                !C.Roll.Level || !VMArchive::MayDrop(R,2,C.Id))) return false;
            if(C.Kind==EKind::Melee && (Copy.Blade!=C.Id || Copy.BladeRoll!=C.Roll || !C.Roll.Level ||
                !VMArchive::MayDrop(R,3,C.Id))) return false;
            if(C.Kind==EKind::Surge && (!VMSurge::Owned(Copy,C.Id) || C.Id!=VMSurge::Offer(R,K) ||
                !VMSurge::Requirement(R,C.Id).IsEmpty() || Apply(C,Copy))) return false;
            Keep|=C.Kind==EKind::Artifact || C.Kind==EKind::Upgrade || C.Kind==EKind::Path || C.Kind==EKind::Surge;
            Gun|=C.Kind==EKind::Gun;
        }
        if(!Keep || (Leg==1 && !Gun) || Paths!=(R.Boss() && K.Rank<3?(K.Evolution?1:2):0)) return false;
        ++Hands;
        NoGuns+=!Gun;
    }
    for(int Mask:SlotMasks) if(Mask!=7) return false;
    UE_LOG(LogTemp,Display,TEXT("VM CACHE hands=%d withoutGun=%d categories=8 slots=3"),Hands,NoGuns);
    return NoGuns>0;
}
#endif // !UE_BUILD_SHIPPING
