#include "VMGame.h"
#include "VMArchive.h"
#if !UE_BUILD_SHIPPING
#include "VMReward.h"
#include "VMJunction.h"
#include "VMPressure.h"
#include "VMSurge.h"

namespace
{
bool TestOverloadCache()
{
    using namespace VMReward;
    constexpr int Samples=2048;
    int Kinds=0,Slots=0,Replaced=0;
    for(int I=0;I<Samples;++I)
    {
        FVMRun R;
        R.Stage=VM::Reward; R.VisitVersion=FVMRun::CurrentVisit;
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
    if(!TestOverloadCache()) return false;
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
        if(!Keep || (Leg==1 && !Gun) || Paths!=(R.Boss() && K.Rank<3?(K.Rank==0?2:1):0)) return false;
        ++Hands;
        NoGuns+=!Gun;
    }
    for(int Mask:SlotMasks) if(Mask!=7) return false;
    UE_LOG(LogTemp,Display,TEXT("VM CACHE hands=%d withoutGun=%d categories=8 slots=3"),Hands,NoGuns);
    return NoGuns>0;
}
#endif // !UE_BUILD_SHIPPING
