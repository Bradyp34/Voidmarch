#include "VMReward.h"
#include "VMEvolution.h"
#include "VMSurge.h"
#include "VMPressure.h"
#include "VMGame.h"
#include "VMArchive.h"
#include "VMJunction.h"
#include "VMBuild.h"
#include "VMTalents.h"

namespace VMReward
{
namespace
{
constexpr const TCHAR* Names[]={
    TEXT("Deep magazine"),TEXT("Barrel brace"),TEXT("Speed loader"),TEXT("Pulse drive"),
    TEXT("Heavy rounds"),TEXT("Blast coil"),TEXT("Vital mesh"),TEXT("Vector boots"),TEXT("Honed edge"),
    TEXT("Deadeye lens"),TEXT("Blink cell"),TEXT("Spare capacitor"),TEXT("Disruptor"),TEXT("Ablative weave")
};
constexpr const TCHAR* Bonuses[]={
    TEXT("magazine size"),TEXT("weapon stability"),TEXT("reload speed"),TEXT("fire rate"),
    TEXT("weapon damage"),TEXT("ordnance power"),TEXT("maximum HP"),TEXT("movement speed"),TEXT("melee damage"),
    TEXT("weak point damage"),TEXT("dash recharge speed"),TEXT("ordnance recharge speed"),TEXT("damage to shielded foes"),TEXT("armor")
};
constexpr int Amount[]={12,15,12,4,5,18,10,6,18,10,12,10,20,5};
constexpr const TCHAR* PowerText[]={
    TEXT("Bank off walls. Explode on contact or fuse."),
    TEXT("Throw a shock charge that bursts on impact."),
    TEXT("Ignite enemies around the targeted point."),
    TEXT("Deal cold damage and slow a cluster of enemies."),
    TEXT("Poison a group and eat through armor."),
    TEXT("Pull nearby enemies into a void blast."),
    TEXT("Drag enemies together across a wider area."),
    TEXT("Give standing pilots 36 base shield for 8s. Stacks to 75."),
    TEXT("Freeze enemies in a cryo burst on contact."),
    TEXT("Bounce a timed charge that pulls enemies inward."),
    TEXT("A concentrated shock strike breaks shields."),
    TEXT("Erupt in a wide blaze. Burning targets amplify it.")
};
int Value(const FCard& C) { return Amount[C.Id]*(C.Tier==2?3:2)/2; }

int RouteBonus(const FVMRun& R)
{
    // No choice has been made on the introductory landing.
    return R.ShortVisit() && R.Leg>1?R.Danger():0;
}

int FirstGear(const FHand& Cards)
{
    for(int I=0;I<3;++I) if(Cards[I].Roll.Level>0) return I;
    return INDEX_NONE;
}
}

const TCHAR* PowerDescription(int32 Id)
{
    static_assert(UE_ARRAY_COUNT(PowerText)==UE_ARRAY_COUNT(VM::Powers));
    return PowerText[Id];
}

FHand Deal(const FVMRun& R,const FVMKit& K)
{
    // Use a local stream. Opening the chest, viewing a different card and
    // other players taking their turns cannot consume one another's rolls.
    FRandomStream Roll(int32(uint32(R.Layout())^0x9d721587u^uint32(K.Op+1)*0x78a4c329u));
    FHand Cards;
    int N=0;
    const int Tier=R.Boss() || VMPressure::Hard(R)?2:1;
    TArray<int32,TInlineAllocator<12>> Relics;
    for(int I=0;I<int(UE_ARRAY_COUNT(VM::Artifacts));++I)
        if(!K.Has(I)) Relics.Add(I);

    auto Draw=[&](EKind Kind)->FCard
    {
        if(Kind==EKind::Gun)
        {
            TArray<int32,TInlineAllocator<24>> List;
            for(int I=0;I<int(UE_ARRAY_COUNT(VM::Guns));++I)
                if(I!=K.Gun && VMArchive::MayDrop(R,1,I)) List.Add(I);
            if(List.IsEmpty()) return {EKind::Upgrade,0,0,Tier};
            const int Gun=List[Roll.RandRange(0,List.Num()-1)];
            const int Level=VMPressure::GunTier(R);
            return {Kind,Gun,Roll.RandRange(1,5),Level,FVMRoll::Make(Roll,VMGear::Firearm,Gun,Level)};
        }
        if(Kind==EKind::Spell || Kind==EKind::Grenade || Kind==EKind::Melee)
        {
            const bool Blade=Kind==EKind::Melee;
            const int Limit=Blade?UE_ARRAY_COUNT(VM::Blades):UE_ARRAY_COUNT(VM::Powers);
            TArray<int32,TInlineAllocator<12>> List;
            for(int I=0;I<Limit;++I)
                if(VMArchive::MayDrop(R,Blade?3:2,I) && (Blade || VM::IsGrenade(I)==(Kind==EKind::Grenade))) List.Add(I);
            // A higher level or a different pair of attributes can make a
            // second copy of an equipped item worth choosing.
            if(List.IsEmpty()) return {EKind::Upgrade,0,0,Tier};
            const int Id=List[Roll.RandRange(0,List.Num()-1)];
            const int Level=VMPressure::GunTier(R);
            return {Kind,Id,0,Level,FVMRoll::Make(Roll,Blade?VMGear::Melee:VMGear::Ordnance,Id,Level)};
        }
        if(Kind==EKind::Artifact) return {Kind,Relics[Roll.RandRange(0,Relics.Num()-1)]};
        // Advance through a shuffled deck by stop so one roll cannot
        // flood a planet with reload cards. Shield glyphs skip payload.
        int Deck[]={0,1,2,3,4,6,7,8,9,10,11,12,13,5};
        const int Count=UE_ARRAY_COUNT(Deck)-int(K.Power==7);
        FRandomStream Order(int32(uint32(R.Seed)^uint32(R.World+1)*0x54c7b1adu^uint32(K.Op+1)*0x37fa2d9bu));
        for(int I=Count-1;I>0;--I) Swap(Deck[I],Deck[Order.RandRange(0,I)]);
        const int Id=Deck[FMath::Max(0,R.Leg-1)%Count];
        return {EKind::Upgrade,Id,0,Tier};
    };

    if(R.Boss() && K.Rank<3)
    {
        // Two paths first, then two mutually exclusive evolutions of the
        // chosen move. Older saves can still branch at their final rank.
        if(K.Path<0)
            for(int Path=0;Path<2;++Path) Cards[N++]={EKind::Path,Path,0,1};
        else if(!K.Evolution)
            for(int Mod=1;Mod<=2;++Mod) Cards[N++]={EKind::Path,K.Path,Mod,K.Rank+1};
        else Cards[N++]={EKind::Path,K.Path,K.Evolution,K.Rank+1};
    }
    // At least one pick never requires surrendering equipment. The first
    // room introduces both equipment slots. Later rooms can omit guns.
    if(!N) Cards[N++]=Draw(!Relics.IsEmpty() && R.Leg!=1 && Roll.FRand()<.2f?EKind::Artifact:EKind::Upgrade);
    if(R.Leg==1) Cards[N++]=Draw(EKind::Gun);
    TArray<EKind,TInlineAllocator<6>> Pool;
    for(EKind Kind:{EKind::Gun,EKind::Grenade,EKind::Spell,EKind::Melee,EKind::Upgrade,EKind::Artifact})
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
    // The first cache keeps the gun and stat card. Later surges replace
    // the flexible pick. Never displace either class path at a boss.
    const int Surge=VMSurge::Offer(R,K);
    if(Surge!=INDEX_NONE)
    {
        // A replacement must leave the ordinary no-swap card intact.
        const int Old=VMSurge::Replacement(K,Surge);
        Cards[R.Leg==1 || Old!=INDEX_NONE?2:0]={EKind::Surge,Surge,Old+1};
    }
    for(int I=2;I>0;--I) Swap(Cards[I],Cards[Roll.RandRange(0,I)]);
    const int Bonus=RouteBonus(R);
    const int Overload=VMJunction::Enhanced(R)?2:0;
    if(Bonus || Overload)
    {
        // Wait for the ordinary shuffle so changes to power never reroll
        // the other choices or move them between the UI and the host.
        int Slot=FirstGear(Cards);
        if(Slot==INDEX_NONE)
        {
            // The third pick after two class paths may be a stat or relic.
            // Without any paths, a gearless hand has both a stat and a relic,
            // preserving a no-swap choice even during a surge exchange.
            for(int I=0;I<3;++I)
            {
                if(Cards[I].Kind==EKind::Upgrade){Slot=I;break;}
                if(Cards[I].Kind==EKind::Artifact) Slot=I;
            }
            if(Slot==INDEX_NONE) return Cards;
            constexpr EKind Gear[]={EKind::Gun,EKind::Grenade,EKind::Spell,EKind::Melee};
            Cards[Slot]=Draw(Gear[Roll.RandRange(0,int(UE_ARRAY_COUNT(Gear))-1)]);
        }
        auto& Item=Cards[Slot];
        Item.Tier=Item.Roll.Level=FMath::Min(16,Item.Roll.Level+Bonus+Overload);
        if(Bonus==2) Item.Roll.PromoteAffixes();
    }
    return Cards;
}

FHand BonusHand(const FVMRun& R,const FVMKit& K)
{
    const FHand Primary=Deal(R,K);
    if(!R.BonusCache()) return Primary;

    // A second deterministic stream keeps the original picks intact. Exclude
    // the item itself, even if a different prefix or affix pair would fit.
    FRandomStream Roll(int32(uint32(R.Layout())^0x69151347u^uint32(K.Op+1)*0x39e7df23u));
    auto Offered=[&](EKind Kind,int Id)
    {
        for(const auto& Card:Primary) if(Card.Kind==Kind && Card.Id==Id) return true;
        return false;
    };
    TArray<int,TInlineAllocator<24>> Pool;
    auto Draw=[&](){return Pool[Roll.RandRange(0,Pool.Num()-1)];};
    FHand Cards;
    // A permanent stat increase leaves the current equipment and Surges alone.
    for(int Id=0;Id<int(UE_ARRAY_COUNT(Amount));++Id)
        if(!(Id==5 && K.Power==7) && !Offered(EKind::Upgrade,Id)) Pool.Add(Id);
    Cards[0]={EKind::Upgrade,Draw(),0,VMPressure::Hard(R)?2:1};

    // Draw categories first so the larger gun catalog has no extra weight.
    // Prefer slots the normal page missed. The starter pools alone leave
    // more than two legal categories after excluding currently equipped gear.
    TArray<FCard,TInlineAllocator<4>> Gear;
    int Fresh=0;
    for(EKind Kind:{EKind::Gun,EKind::Grenade,EKind::Spell,EKind::Melee})
    {
        Pool.Reset();
        const bool Gun=Kind==EKind::Gun,Blade=Kind==EKind::Melee;
        const int Book=Gun?1:Blade?3:2;
        const int Current=Gun?K.Gun:Blade?K.Blade:K.Power;
        const int Count=Gun?UE_ARRAY_COUNT(VM::Guns):Blade?UE_ARRAY_COUNT(VM::Blades):UE_ARRAY_COUNT(VM::Powers);
        for(int Id=0;Id<Count;++Id)
        {
            if(Book==2 && VM::IsGrenade(Id)!=(Kind==EKind::Grenade)) continue;
            if(Id!=Current && VMArchive::MayDrop(R,Book,Id) && !Offered(Kind,Id)) Pool.Add(Id);
        }
        if(Pool.IsEmpty()) continue;
        Gear.Add(FCard{Kind,Draw()});
        bool Seen=false;
        for(const auto& Card:Primary) Seen|=Card.Kind==Kind;
        if(!Seen){Swap(Gear[Fresh],Gear.Last());++Fresh;}
    }
    auto DrawGear=[&]()
    {
        const int Index=Roll.RandRange(0,(Fresh?Fresh:Gear.Num())-1);
        FCard Card=Gear[Index];
        Gear.RemoveAt(Index);
        if(Fresh) --Fresh;
        const bool Gun=Card.Kind==EKind::Gun;
        const auto Slot=Gun?VMGear::Firearm:Card.Kind==EKind::Melee?VMGear::Melee:VMGear::Ordnance;
        Card.Mod=Gun?Roll.RandRange(1,5):0;
        Card.Tier=VMPressure::GunTier(R);
        Card.Roll=FVMRoll::Make(Roll,Slot,Card.Id,Card.Tier);
        return Card;
    };
    Cards[1]=DrawGear();
    Pool.Reset();
    for(int Id=0;Id<int(UE_ARRAY_COUNT(VM::Artifacts));++Id)
        if(!K.Has(Id) && !Offered(EKind::Artifact,Id)) Pool.Add(Id);
    Cards[2]=!Pool.IsEmpty() && Roll.FRand()<.34f?FCard{EKind::Artifact,Draw()}:DrawGear();
    for(int I=2;I>0;--I) Swap(Cards[I],Cards[Roll.RandRange(0,I)]);
    const int Bonus=RouteBonus(R);
    if(Bonus>0)
    {
        auto& GearCard=Cards[FirstGear(Cards)];
        GearCard.Tier=GearCard.Roll.Level=FMath::Min(16,GearCard.Tier+Bonus);
        if(Bonus==2) GearCard.Roll.PromoteAffixes();
    }
    return Cards;
}

int BonusSlot(const FVMRun& R,const FHand& Cards)
{
    return RouteBonus(R)?FirstGear(Cards):INDEX_NONE;
}

int ChargedSlot(const FVMRun& R,const FHand& Cards)
{
    return VMJunction::Enhanced(R)?FirstGear(Cards):INDEX_NONE;
}

int ChargedSlot(const FVMRun& R,const FVMKit& K)
{
    return VMJunction::Enhanced(R)?FirstGear(Deal(R,K)):INDEX_NONE;
}

FString Name(const FCard& C,const FVMKit& K)
{
    switch(C.Kind)
    {
    case EKind::Gun: return FString(VM::Prefix[C.Mod])+VM::Guns[C.Id].Name;
    case EKind::Melee: return VM::Blades[C.Id];
    case EKind::Grenade:
    case EKind::Spell: return VM::Powers[C.Id];
    case EKind::Artifact: return VM::Artifacts[C.Id].Name;
    case EKind::Surge:
        return VMSurge::Owned(K,VMSurge::Partner(C.Id))?
            FString::Printf(TEXT("%s  +  %s"),VMSurge::Info(C.Id).Name,VMSurge::Info(VMSurge::Partner(C.Id)).Name):
            FString(VMSurge::Info(C.Id).Name);
    case EKind::Path:
        if(C.Mod) return VMEvolution::Info(2*K.Op+C.Id,C.Mod,C.Tier).Name;
        return VMTalents::Name(K.Op,C.Id);
    default: return Names[C.Id];
    }
}

FString Detail(const FCard& C,const FVMKit& K)
{
    switch(C.Kind)
    {
    case EKind::Gun:
    case EKind::Melee:
    case EKind::Grenade:
    case EKind::Spell: return C.Roll.Summary();
    case EKind::Artifact: return VM::Artifacts[C.Id].Benefit;
    case EKind::Surge:
    {
        const auto& S=VMSurge::Info(C.Id);
        return FString::Printf(TEXT("%s  /  %s"),S.Trigger,S.Effect);
    }
    case EKind::Path:
        if(C.Mod) return VMEvolution::Info(2*K.Op+C.Id,C.Mod,C.Tier).Effect;
        return VMTalents::Benefit(K.Op,C.Id,C.Tier);
    default: return FString::Printf(TEXT("+%d%s %s"),Value(C),C.Id==6?TEXT(""):TEXT("%"),Bonuses[C.Id]);
    }
}

bool Apply(const FCard& C,FVMKit& K)
{
    switch(C.Kind)
    {
    case EKind::Gun:
        if(C.Id<0 || C.Id>=int(UE_ARRAY_COUNT(VM::Guns)) || C.Mod<1 || C.Mod>5 || C.Tier<1) return false;
        if(C.Tier!=C.Roll.Level || !C.Roll.Valid(VMGear::Firearm,C.Id)) return false;
        K.Gun=C.Id; K.Mod=C.Mod; K.Tier=C.Tier; K.GunRoll=C.Roll; K.Ammo=K.MaxAmmo();
        break;
    case EKind::Melee:
        if(C.Id<0 || C.Id>=int(UE_ARRAY_COUNT(VM::Blades)) || C.Roll.Level<=0 || C.Tier!=C.Roll.Level || !C.Roll.Valid(VMGear::Melee,C.Id)) return false;
        K.Blade=C.Id; K.BladeRoll=C.Roll;
        break;
    case EKind::Spell:
    case EKind::Grenade:
        if(C.Id<0 || C.Id>=int(UE_ARRAY_COUNT(VM::Powers)) || VM::IsGrenade(C.Id)!=(C.Kind==EKind::Grenade) ||
            C.Roll.Level<=0 || C.Tier!=C.Roll.Level || !C.Roll.Valid(VMGear::Ordnance,C.Id)) return false;
        K.Power=C.Id; K.PowerRoll=C.Roll;
        break;
    case EKind::Artifact:
        if(C.Id<0 || C.Id>=int(UE_ARRAY_COUNT(VM::Artifacts)) || K.Has(C.Id)) return false;
        K.Relics|=1<<C.Id;
        break;
    case EKind::Surge:
    {
        if(C.Id<0 || C.Id>=VMSurge::Count || !VMSurge::Valid(K.Surges) || VMSurge::Owned(K,C.Id)) return false;
        const int Old=VMSurge::Replacement(K,C.Id);
        if(C.Mod!=Old+1) return false;
        const int After=(K.Surges|(1<<C.Id))&~(Old<0?0:1<<Old);
        if(!VMSurge::Valid(After)) return false;
        if(Old>=0) VMBuild::Release(K,Old);
        K.SurgeBank|=K.Surges|(1<<C.Id);
        K.Surges=After;
        break;
    }
    case EKind::Path:
        if(C.Id<0 || C.Id>1 || (K.Path>=0 && K.Path!=C.Id) || C.Tier!=K.Rank+1 || C.Tier>3) return false;
        if(!VMEvolution::Valid(K) || (K.Path<0)!=(K.Rank==0) ||
            (C.Tier==1?C.Mod!=0:C.Mod<1 || C.Mod>2) || (K.Evolution && C.Mod!=K.Evolution)) return false;
        K.Path=C.Id;
        K.Rank=C.Tier;
        K.Evolution=C.Mod;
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
        case 7: K.Pace+=Value(C); break;
        case 8: K.EdgePower+=Value(C); break;
        case 9: K.Precision+=Value(C); break;
        case 10: K.DashRate+=Value(C); break;
        case 11: K.OrdnanceRate+=Value(C); break;
        case 12: K.ShieldBreach+=Value(C); break;
        case 13: K.Armor+=Value(C); break;
        }
        K.FoundUpgrades|=1<<C.Id;
        break;
    }
    default: return false;
    }
    return true;
}
}
