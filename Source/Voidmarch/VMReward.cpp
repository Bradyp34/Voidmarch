#include "VMReward.h"
#include "VMPressure.h"
#include "VMGame.h"
#include "VMTalents.h"

namespace VMReward
{
namespace
{
constexpr const TCHAR* Names[]={
    TEXT("Deep magazine"),TEXT("Barrel brace"),TEXT("Speed loader"),TEXT("Pulse drive"),
    TEXT("Heavy rounds"),TEXT("Blast coil"),TEXT("Vital mesh")
};
constexpr const TCHAR* Bonuses[]={
    TEXT("magazine size"),TEXT("weapon stability"),TEXT("reload speed"),TEXT("fire rate"),
    TEXT("weapon damage"),TEXT("ordnance power"),TEXT("maximum HP")
};
constexpr int Amount[]={12,15,12,4,5,18,10};
constexpr const TCHAR* PowerText[]={
    TEXT("Bank off walls. Explode on contact or fuse."),
    TEXT("Throw a shock charge that bursts on impact."),
    TEXT("Ignite enemies around the targeted point."),
    TEXT("Deal cold damage and slow a cluster of enemies."),
    TEXT("Poison a group and eat through armor."),
    TEXT("Pull nearby enemies into a void blast."),
    TEXT("Drag enemies together across a wider area."),
    TEXT("Restore 56 HP to you and your squad.")
};
int Value(const FCard& C) { return Amount[C.Id]*(C.Tier==2?3:2)/2; }
}

FHand Deal(const FVMRun& R,const FVMKit& K)
{
    // Use a local stream. Opening the chest, viewing a different card and
    // other players taking their turns cannot consume one another's rolls.
    FRandomStream Roll(int32(uint32(R.Layout())^0x9d721587u^uint32(K.Op+1)*0x78a4c329u));
    FHand Cards;
    int N=0;
    const int Tier=R.Boss() || R.Route==2?2:1;
    TArray<int32,TInlineAllocator<12>> Relics;
    for(int I=0;I<int(UE_ARRAY_COUNT(VM::Artifacts));++I)
        if(!K.Has(I)) Relics.Add(I);

    auto Draw=[&](EKind Kind)->FCard
    {
        if(Kind==EKind::Gun)
        {
            TArray<int32,TInlineAllocator<24>> List;
            for(int I=0;I<int(UE_ARRAY_COUNT(VM::Guns));++I)
                if(I!=K.Gun && R.GunAllowed(I)) List.Add(I);
            // The six starting weapons are unlocked even on a fresh account.
            const int Gun=List.IsEmpty()?(K.Gun+1)%6:List[Roll.RandRange(0,List.Num()-1)];
            return {Kind,Gun,Roll.RandRange(1,5),VMPressure::GunTier(R)};
        }
        if(Kind==EKind::Spell || Kind==EKind::Grenade)
        {
            const int First=Kind==EKind::Spell?2:0,Last=First==2?7:1;
            const bool Skip=K.Power>=First && K.Power<=Last;
            int Id=Roll.RandRange(First,Last-int(Skip));
            if(Skip && Id>=K.Power) ++Id;
            return {Kind,Id};
        }
        if(Kind==EKind::Artifact) return {Kind,Relics[Roll.RandRange(0,Relics.Num()-1)]};
        // Advance through a shuffled deck by stop so one roll cannot
        // flood a planet with reload cards. Healing glyphs skip payload.
        int Deck[]={0,1,2,3,4,6,5};
        const int Count=K.Power==7?6:7;
        FRandomStream Order(int32(uint32(R.Seed)^uint32(R.World+1)*0x54c7b1adu^uint32(K.Op+1)*0x37fa2d9bu));
        for(int I=Count-1;I>0;--I) Swap(Deck[I],Deck[Order.RandRange(0,I)]);
        const int Id=Deck[FMath::Max(0,R.Leg-1)%Count];
        return {EKind::Upgrade,Id,0,Tier};
    };

    if(R.Boss() && K.Rank<3)
    {
        for(int Branch=0;Branch<2;++Branch)
            if(K.Path<0 || K.Path==Branch) Cards[N++]={EKind::Path,Branch,0,K.Rank+1};
    }
    // At least one pick never requires surrendering equipment. The first
    // room introduces both equipment slots. Later rooms can omit guns.
    if(!N) Cards[N++]=Draw(!Relics.IsEmpty() && R.Leg!=1 && Roll.FRand()<.2f?EKind::Artifact:EKind::Upgrade);
    if(R.Leg==1) Cards[N++]=Draw(EKind::Gun);
    TArray<EKind,TInlineAllocator<5>> Pool;
    for(EKind Kind:{EKind::Gun,EKind::Grenade,EKind::Spell,EKind::Upgrade,EKind::Artifact})
    {
        if(Kind==EKind::Artifact && (Relics.IsEmpty() || R.Leg==1 || Roll.FRand()>.34f)) continue;
        if(Kind==EKind::Gun && R.Cache() && Roll.FRand()<.65f) continue;
        bool Already=false;
        for(int I=0;I<N;++I) Already|=Cards[I].Kind==Kind;
        if(!Already) Pool.Add(Kind);
    }
    while(N<3)
    {
        const int Index=Roll.RandRange(0,Pool.Num()-1);
        Cards[N++]=Draw(Pool[Index]);
        Pool.RemoveAtSwap(Index);
    }
    for(int I=2;I>0;--I) Swap(Cards[I],Cards[Roll.RandRange(0,I)]);
    return Cards;
}

FString Name(const FCard& C,const FVMKit& K)
{
    switch(C.Kind)
    {
    case EKind::Gun: return FString(VM::Prefix[C.Mod])+VM::Guns[C.Id].Name;
    case EKind::Grenade:
    case EKind::Spell: return VM::Powers[C.Id];
    case EKind::Artifact: return VM::Artifacts[C.Id].Name;
    case EKind::Path: return VMTalents::Name(K.Op,C.Id);
    default: return Names[C.Id];
    }
}

FString Detail(const FCard& C,const FVMKit& K)
{
    switch(C.Kind)
    {
    case EKind::Gun:
        return FString::Printf(TEXT("Tier %d   /   %s   /   %s"),C.Tier,VM::Elements[VM::Guns[C.Id].Element],VM::Families[VM::Guns[C.Id].Family]);
    case EKind::Grenade:
    case EKind::Spell: return PowerText[C.Id];
    case EKind::Artifact: return VM::Artifacts[C.Id].Benefit;
    case EKind::Path: return VMTalents::Benefit(K.Op,C.Id,C.Tier);
    default: return FString::Printf(TEXT("+%d%s %s"),Value(C),C.Id==6?TEXT(""):TEXT("%"),Bonuses[C.Id]);
    }
}

bool Apply(const FCard& C,FVMKit& K)
{
    switch(C.Kind)
    {
    case EKind::Gun:
        if(C.Id<0 || C.Id>=int(UE_ARRAY_COUNT(VM::Guns)) || C.Id==K.Gun || C.Mod<1 || C.Mod>5 || C.Tier<1) return false;
        K.Gun=C.Id; K.Mod=C.Mod; K.Tier=C.Tier; K.Ammo=K.MaxAmmo();
        break;
    case EKind::Spell:
    case EKind::Grenade:
        if(C.Id==K.Power || C.Id<0 || C.Id>=8 || (C.Id<2)!=(C.Kind==EKind::Grenade)) return false;
        K.Power=C.Id;
        break;
    case EKind::Artifact:
        if(C.Id<0 || C.Id>=int(UE_ARRAY_COUNT(VM::Artifacts)) || K.Has(C.Id)) return false;
        K.Relics|=1<<C.Id;
        break;
    case EKind::Path:
        if(C.Id<0 || C.Id>1 || (K.Path>=0 && K.Path!=C.Id) || C.Tier!=K.Rank+1 || C.Tier>3) return false;
        K.Path=C.Id;
        K.Rank=C.Tier;
        break;
    case EKind::Upgrade:
    {
        if(C.Id<0 || C.Id>=int(UE_ARRAY_COUNT(Amount)) || C.Tier<1 || C.Tier>2) return false;
        const float Delta=Value(C)*.01f;
        switch(C.Id)
        {
        case 0: K.Mag+=Delta; K.Ammo=K.MaxAmmo(); break;
        case 1: K.Handling+=Delta; break;
        case 2: K.Loading+=Delta; break;
        case 3: K.Cycle+=Delta; break;
        case 4: K.Damage+=Delta; break;
        case 5: K.Payload+=Delta; break;
        case 6: K.Vitality+=Value(C); K.Heal(Value(C)); break;
        }
        break;
    }
    default: return false;
    }
    return true;
}
}
