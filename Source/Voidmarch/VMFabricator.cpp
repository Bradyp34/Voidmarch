#include "VMFabricator.h"
#include "VMGame.h"
#include "VMArchive.h"
#include "VMPressure.h"

namespace VMFabricator
{
using VMReward::EKind;

static int32 Stop(const FVMRun& R){return R.World*12+R.Leg;}

void Tune(FVMKit& K,int32 Slot)
{
    if(Slot>=0 && Slot<6) K.FoundUpgrades|=1<<Slot;
    switch(Slot)
    {
    case 0: K.Mag+=.15f; K.Ammo=K.MaxAmmo(); break;
    case 1: K.Handling+=.15f; break;
    case 2: K.Loading+=.14f; break;
    case 3: K.Cycle+=.07f; break;
    case 4: K.Damage+=.08f; break;
    case 5: K.Payload+=.25f; break;
    case 6: K.Heal(60); break;
    }
}

FString Compare(const FVMKit& K,int32 Slot)
{
    auto Next=K;
    Tune(Next,Slot);
    switch(Slot)
    {
    case 0: return FString::Printf(TEXT("Magazine    %d   >   %d rounds"),K.MaxAmmo(),Next.MaxAmmo());
    case 1: return FString::Printf(TEXT("Stability    %.2fx   >   %.2fx"),K.Stability(),Next.Stability());
    case 2: return FString::Printf(TEXT("Reload    %.2fs   >   %.2fs"),K.ReloadTime(),Next.ReloadTime());
    case 3: return FString::Printf(TEXT("Shots per second    %.2f   >   %.2f"),1.f/K.Period(),1.f/Next.Period());
    case 4: return FString::Printf(TEXT("Damage per shot    %.1f   >   %.1f"),
        K.Arm().Impact*K.Arm().Lanes*K.Strength(),K.Arm().Impact*K.Arm().Lanes*Next.Strength());
    case 5: return FString::Printf(TEXT("Ordnance power    %.2fx   >   %.2fx"),K.Payload,Next.Payload);
    case 6: return FString::Printf(TEXT("Health    %.0f   >   %.0f HP"),K.HP,Next.HP);
    default: return TEXT("Immediately ready your next use.");
    }
}

FOffer Offer(const FVMRun& R,const FVMKit& K,int32 Slot)
{
    FOffer O;
    if(Slot<0 || Slot>=Slots) return O;
    O.Sold=K.StockStop==Stop(R) && (K.StockSold&(1<<Slot));
    // Use independent streams. Buying or dropping equipment cannot reroll
    // later offers. The host reconstructs each roll from the slot number.
    FRandomStream Random(int32(uint32(R.Layout())^uint32(Slot+1)*0x89a4b3c5u^uint32(K.Op+1)*0xe234a967u));
    const int32 Level=VMPressure::GunTier(R);
    if(Slot<4)
    {
        constexpr EKind Kinds[]={EKind::Gun,EKind::Grenade,EKind::Spell,EKind::Melee};
        const EKind Kind=Kinds[Slot];
        const bool Gun=Kind==EKind::Gun,Blade=Kind==EKind::Melee;
        const int32 Count=Gun?UE_ARRAY_COUNT(VM::Guns):Blade?UE_ARRAY_COUNT(VM::Blades):UE_ARRAY_COUNT(VM::Powers);
        TArray<int32,TInlineAllocator<24>> Pool;
        for(int32 I=0;I<Count;++I)
        {
            if(VMArchive::MayDrop(R,Gun?1:Blade?3:2,I) &&
                (Gun || Blade || VM::IsGrenade(I)==(Kind==EKind::Grenade))) Pool.Add(I);
        }
        if(!Pool.IsEmpty())
        {
            const int32 Id=Pool[Random.RandRange(0,Pool.Num()-1)];
            const auto Type=Gun?VMGear::Firearm:Blade?VMGear::Melee:VMGear::Ordnance;
            O.Card={Kind,Id,Gun?Random.RandRange(1,5):0,Level,FVMRoll::Make(Random,Type,Id,Level)};
            O.Price=Gun?60+8*Level:(Blade?38:44)+6*Level;
            return O;
        }
    }
    // When a relic was already owned or the tactical cap was reached
    // before purchase, keep the actual replacement on the receipt.
    const bool Replacement=O.Sold && (K.StockFallback&(1<<Slot));
    if(Slot==4 && !Replacement && (O.Sold || K.TacticalTrim<FVMKit::MaxTrim))
    {
        O.Trim=Random.RandRange(6,12);
        if(!O.Sold) O.Trim=FMath::Min(O.Trim,FVMKit::MaxTrim-K.TacticalTrim);
        O.Price=46+O.Trim*2;
        return O;
    }
    if(Slot==5)
    {
        const int32 Id=Random.RandRange(0,int32(UE_ARRAY_COUNT(VM::Artifacts))-1);
        if(!Replacement && (O.Sold || !K.Has(Id)))
        {
            O.Card={EKind::Artifact,Id};
            O.Price=84;
            return O;
        }
    }
    O.Card={EKind::Upgrade,Slot==4?Random.RandRange(0,2):6,0,Random.RandRange(1,2)};
    O.Price=36+12*O.Card.Tier;
    return O;
}

static bool TryBuy(const FVMRun& R,int32 Slot,FVMKit& K)
{
    if(R.Stage!=VM::Gate || !R.Cache() || Slot<0 || Slot>=Slots) return false;
    const FOffer O=Offer(R,K,Slot);
    if(O.Sold || O.Price<=0 || K.Money<O.Price) return false;
    if(O.Trim) K.TacticalTrim=FMath::Min(K.TacticalTrim+O.Trim,FVMKit::MaxTrim);
    else if(!VMReward::Apply(O.Card,K)) return false;
    if(K.StockStop!=Stop(R)) K.StockSold=K.StockFallback=0;
    K.StockStop=Stop(R);
    K.StockSold|=1<<Slot;
    if(!O.Trim && O.Card.Kind==EKind::Upgrade) K.StockFallback|=1<<Slot;
    K.Money-=O.Price;
    K.ShopSpent+=O.Price;
    return true;
}

void Purchase(AVMPilot& P,int32 Slot)
{
    if(!P.HasAuthority() || !P.State || !P.Near(0) || P.Kit.HP<=0 || Slot<0 || Slot>=Slots) return;
    if(P.Swing>0 || P.Casting()){P.Tell(TEXT("Finish your action first"),6);return;}
    const auto R=P.ViewRun();
    if(R.Stage!=VM::Gate || !R.Cache()) return;
    const FOffer O=Offer(R,P.Kit,Slot);
    if(O.Sold){P.Tell(TEXT("Already purchased here"),6);return;}
    auto Chosen=P.Kit;
    if(!TryBuy(R,Slot,Chosen)){P.Tell(TEXT("More salvage required"),6);return;}
    const auto Kind=O.Card.Kind;
    if(Kind==EKind::Gun)
    {
        P.State->DiscardGun(&P);
        P.Reload=0;
    }
    else if(Kind==EKind::Grenade || Kind==EKind::Spell || Kind==EKind::Melee)
    {
        FVMDrop Old;
        if(Kind==EKind::Melee){Old.Blade=P.Kit.Blade;Old.Roll=P.Kit.BladeRoll;VMBlade::Reset(P);}
        else {Old.Power=P.Kit.Power;Old.Roll=P.Kit.PowerRoll;}
        P.State->AddDrop(Old,P.GetActorLocation()+P.GetActorRightVector()*62);
    }
    P.Kit=Chosen;
    P.State->Save(true);
    P.State->ForceNetUpdate();
    P.Tell(O.Trim?FString(TEXT("Tactical cooldown reduced")):VMReward::Name(O.Card,P.Kit),7);
    P.ForceNetUpdate();
}

bool Test()
{
    FVMRun R;
    R.World=0;
    R.Stage=VM::Gate;
    for(int32 Seed=0;Seed<128;++Seed)
    {
        R.Seed=Seed;
        R.Leg=4;
        R.World=Seed%6;
        FVMKit K;
        if(Seed%2) K.Relics=(1<<UE_ARRAY_COUNT(VM::Artifacts))-1;
        if(TryBuy(R,-1,K) || TryBuy(R,Slots,K) || TryBuy(R,0,K)) return false;
        K.Money=900;
        const auto First=Offer(R,K,0);
        const auto Last=Offer(R,K,3);
        if(!VMArchive::MayDrop(R,1,First.Card.Id) || !VMArchive::MayDrop(R,3,Last.Card.Id)) return false;
        for(int32 I=0;I<Slots;++I)
        {
            const auto O=Offer(R,K,I);
            const int32 Balance=K.Money;
            if(O.Sold || !TryBuy(R,I,K) || TryBuy(R,I,K) || K.Money!=Balance-O.Price ||
                !Offer(R,K,I).Sold || !(Offer(R,K,I).Card==O.Card) || K.ShopSpent!=900-K.Money) return false;
            if((I==1 || I==2) && (!VMArchive::MayDrop(R,2,K.Power) || VM::IsGrenade(K.Power)!=(I==1))) return false;
        }
        if(K.StockSold!=63 || K.TacticalCooldown()>=19 || K.Purchases ||
            !(First.Card.Roll==K.GunRoll) || !(Last.Card.Roll==K.BladeRoll)) return false;
        R.Leg=8;
        K.TacticalTrim=59;
        if(!TryBuy(R,4,K) || K.StockSold!=16 || K.TacticalTrim!=60 || Offer(R,K,0).Sold) return false;
        R.Leg=12;
        const auto Extra=Offer(R,K,4);
        if(Extra.Trim || !TryBuy(R,4,K) || !(Extra.Card==Offer(R,K,4).Card)) return false;
    }
    return true;
}
}
