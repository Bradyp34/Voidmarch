#include "VMGame.h"
#include "VMArchive.h"
#if !UE_BUILD_SHIPPING
#include "VMReward.h"
#include "VMSurge.h"

bool VMReward::Test()
{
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
