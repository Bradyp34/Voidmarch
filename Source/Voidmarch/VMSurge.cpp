#include "VMSurge.h"
#include "VMGame.h"
#include "VMBuild.h"
#include "VMPressure.h"
#include "VMPair.h"
#include "Misc/ScopeExit.h"

namespace VMSurge
{
namespace
{
constexpr FInfo Library[]={
    {TEXT("Arc spool"),TEXT("Every third weak hit"),TEXT("Chain 100 shock to a nearby foe."),TEXT("Fork to 3 foes."),TEXT("Uncommon"),0x67EDFF},
    {TEXT("Sunstamp"),TEXT("First round of a full magazine"),TEXT("Blast the impact for 95 fire in 3 m."),TEXT("Shock the blast zone for 80 more."),TEXT("Uncommon"),0xFF9A49},
    {TEXT("Rift edge"),TEXT("Swing your melee weapon"),TEXT("Pull enemies within 4 m into the blade."),TEXT("Deal 160 extra to frozen targets."),TEXT("Uncommon"),0xCB91FF},
    {TEXT("Ice wake"),TEXT("Dash"),TEXT("Freeze foes within 3 m for 1.5 s."),TEXT("Expand the freeze to 5 m."),TEXT("Uncommon"),0x82D6FF},
    {TEXT("Meteor swarm"),TEXT("Throw a grenade or cast a spell"),TEXT("Rain 135 fire on up to 3 visible foes."),TEXT("Cut active cooldown by 4 s."),TEXT("Rare"),0xFF7160},
    {TEXT("Star choir"),TEXT("Use your active ability"),TEXT("Stun 5 visible foes for 1 s and hit for 90."),TEXT("Cut ordnance cooldown by 4 s."),TEXT("Rare"),0xFADE68},
    {TEXT("Glass thorns"),TEXT("Survive a damaging hit"),TEXT("Return 80 toxin to 2 visible foes."),TEXT("Gain 3 shield per thorn hit."),TEXT("Exotic"),0xAEFF64},
    {TEXT("Heartbreak"),TEXT("Break a shield"),TEXT("Blast for 150 void in 4 m. Gain 5 shield."),TEXT("Gain 2 s of invulnerability."),TEXT("Exotic"),0xFF699C},
    {TEXT("Spore bloom"),TEXT("Every third kill"),TEXT("The body bursts for 125 toxin in 4 m."),TEXT("Blast twice as far."),TEXT("Uncommon"),0xB9FA60},
    {TEXT("Frost bell"),TEXT("Reload an empty magazine"),TEXT("Release a 5 m shockwave for 84 cold."),TEXT("Gain 4 shield per chilled enemy, up to 12."),TEXT("Uncommon"),0x72E8F9},
    {TEXT("Sinkhole"),TEXT("Last round of a magazine"),TEXT("Pull the pack to the hit for 92 void."),TEXT("Stun caught enemies for 1 s."),TEXT("Rare"),0xCE95FF},
    {TEXT("Storm pike"),TEXT("Get a melee kill"),TEXT("Electrocute three nearby foes for 120."),TEXT("Reload and recover your dash."),TEXT("Rare"),0xFFE667}
};
static_assert(UE_ARRAY_COUNT(Library)==Count);

}

int32 Slots(const FVMRun& R){return R.World>0?Limit:R.Leg>=4?2:1;}
const FInfo& Info(int32 Id){return Library[Id];}
bool Owned(const FVMKit& K,int32 Id){return Id>=0 && Id<Count && (K.Surges&(1<<Id));}
bool Evolved(const FVMKit& K,int32 Id){return Owned(K,Id) && Owned(K,Partner(Id));}
bool Valid(int32 Mask){return Mask>=0 && Mask<(1<<Count) && FMath::CountBits(uint64(Mask))<=Limit;}

FString Requirement(const FVMRun& R,int32 Id)
{
    if(Id==Thorns || Id==Blood) return R.ClearMask?TEXT(""):TEXT("Clear one planet");
    if((Id==Meteor || Id==Choir || Id==Vortex || Id==Spike) && R.Level()<3) return TEXT("Reach account level 3");
    return {};
}

// Never break a completed pair or discard the proposed partner.
// A full kit may lack a safe swap. The offer pool excludes that case.
int32 Replacement(const FVMKit& K,int32 Id)
{
    if(FMath::CountBits(uint64(K.Surges))<Limit) return INDEX_NONE;
    for(int32 I=0;I<Count;++I)
        if(Owned(K,I) && !Evolved(K,I) && Partner(Id)!=I) return I;
    return INDEX_NONE;
}

int32 Offer(const FVMRun& R,const FVMKit& K)
{
    if(R.World<0 || R.Leg<1 || !Valid(K.Surges)) return INDEX_NONE;
    const int Filled=FMath::CountBits(uint64(K.Surges));
    const bool Swap=R.World>=2 && Filled==Limit && R.Cache() && !R.Departure();
    if(Filled>=Slots(R) && !Swap) return INDEX_NONE;
    // The cache seen by the pilot and the card granted by the host agree
    // even if another pilot buys something or combat runs a little longer.
    FRandomStream Stream(int32(uint32(R.Layout())^uint32(K.Op+1)*0xdf72a19bu));
    const bool Hard=VMPressure::Hard(R);
    const bool Risk=R.ShortVisit() && R.Leg>1;
    const int OfferChance=Risk?20+22*R.Danger()+4*R.World:26+R.World*5+(Hard?24:0);
    if(R.Leg!=1 && !R.Cache() && (R.Boss() || Stream.RandRange(0,99)>=OfferChance)) return INDEX_NONE;
    TArray<int32,TInlineAllocator<Count>> Pool,Links;
    for(int32 Id=0;Id<Count;++Id)
    {
        if(Owned(K,Id) || !Requirement(R,Id).IsEmpty()) continue;
        if(Swap && Replacement(K,Id)==INDEX_NONE) continue;
        Pool.Add(Id);
        if(Owned(K,Partner(Id))) Links.Add(Id);
    }
    if(Pool.IsEmpty()) return INDEX_NONE;
    // The single depot on a short visit is a chance to finish a pair.
    // The old final depot keeps its guaranteed link.
    const int PairChance=Risk?24+26*R.Danger():(Hard?48:25);
    if(!Links.IsEmpty() && ((!R.ShortVisit() && R.Departure()) || Stream.RandRange(0,99)<PairChance))
        return Links[Stream.RandRange(0,Links.Num()-1)];
    int Sum=0;
    const int Exotic=2+R.World+(Risk?3*R.Danger():Hard?3:0);
    const int Rare=6+R.World*2+(Risk?6*R.Danger():Hard?4:0);
    auto Weight=[&](int Id){return Id<4 || Id==Bloom || Id==Bell?22:
        Id==Thorns || Id==Blood?Exotic:Rare;};
    for(int Id:Pool) Sum+=Weight(Id);
    int Roll=Stream.RandRange(0,Sum-1);
    for(int Id:Pool) if((Roll-=Weight(Id))<0) return Id;
    return INDEX_NONE;
}

FString Forecast(const FVMRun& R,const FVMKit& K)
{
    // Route selection must not reveal whether a specific surge rolled.
    if(R.ShortVisit()) return {};
    const int Id=Offer(R,K);
    if(Id==INDEX_NONE) return {};
    const int Remove=Replacement(K,Id);
    const TCHAR* Prefix=Owned(K,Partner(Id))?TEXT("Evolve"):Remove!=INDEX_NONE?TEXT("Swap"):Info(Id).Grade;
    return FString::Printf(TEXT("%s / %s"),Prefix,Info(Id).Name);
}

void Trigger(AVMPilot& P,int32 Id,FVector At,int32 Exclude)
{
    if(!Owned(P.Kit,Id) || P.Proc || !P.HasAuthority() || !P.State || P.Kit.HP<=0) return;
    AVMState& S=*P.State;
    if(S.Run.Stage!=VM::Fight || S.Run.Countdown>0) return;
    TGuardValue<bool> Secondary(P.Proc,true);
    const bool Linked=Evolved(P.Kit,Id);
    // One action per Surge, irrespective of how many enemies its effects hit.
    ON_SCOPE_EXIT { if(Linked) VMPair::Trigger(P,Id,At); };
    const float Damage=VMBuild::Has(P.Kit,Id,0)?1.3f:1.f;
    const float Range=VMBuild::Has(P.Kit,Id,2)?1.35f:1.f;
    VMBuild::Activate(P,Id,At);
    auto Flash=[&](FVector End){S.SurgeFX(&P,Id,At,End,S.Run.Serial,Linked);};
    auto Center=[](const FVMFoe& F){return F.Pos+FVector(0,0,(F.Type==0?42:100)*F.Size());};
    if(Id==Bloom || Id==Bell || Id==Vortex)
    {
        Flash(At);
        const float Reach=(Id==Bloom?(Linked?800.f:400.f):Id==Bell?500.f:440.f)*Range;
        if(Linked && Id!=Bloom)
        {
            int Hits=0;
            for(auto& F:S.Foes)
            {
                if(F.HP<=0 || FVector::Distance(Center(F),At)>Reach || !S.Clear(At,Center(F))) continue;
                if(Id==Vortex) F.Freeze=FMath::Max(F.Freeze,F.Boss?.2f:1.f);
                ++Hits;
            }
            if(Id==Bell) P.Kit.Shield(4*FMath::Min(3,Hits));
        }
        S.Burst(At,Reach,(Id==Bloom?125:Id==Bell?84:92)*Damage,Id==Bloom?VM::Toxic:Id==Bell?VM::Cold:VM::Void,&P,Id==Vortex,true);
        return;
    }
    if(Id==Spike && Linked){P.Kit.Ammo=P.Kit.MaxAmmo();P.DashCooldown=0;}
    if(Id==Sun || Id==Blood)
    {
        Flash(At);
        if(Id==Blood)
        {
            P.Kit.Shield(5);
            if(Linked) P.Guard=FMath::Max(P.Guard,2.f);
            S.Burst(At,400*Range,150*Damage,VM::Void,&P,false,true);
        }
        else
        {
            S.Burst(At,300*Range,95*Damage,VM::Heat,&P,false,true);
            if(Linked) S.Burst(At,300*Range,80*Damage,VM::Shock,&P,false,true);
        }
        return;
    }
    if(Id==Edge || Id==Wake)
    {
        Flash(At);
        const float Reach=(Id==Edge?400.f:Linked?500.f:300.f)*Range;
        if(Id==Wake || Linked)
        {
            for(int I=0;I<S.Foes.Num();++I)
            {
                auto& F=S.Foes[I];
                if(F.HP<=0 || FVector::DistSquared(Center(F),At)>Reach*Reach || !S.Clear(At,Center(F))) continue;
                if(Id==Wake)
                {
                    F.Freeze=FMath::Max(F.Freeze,F.Boss?.28f:1.5f);
                    S.DamageFoe(I,32*Damage,VM::Cold,&P);
                }
                else if(F.Freeze>0) S.DamageFoe(I,160*Damage,VM::Cold,&P);
            }
        }
        if(Id==Edge) S.Burst(At,Reach,32*Damage,VM::Void,&P,true,true);
        return;
    }
    if(Id==Meteor && Linked) P.Skill=FMath::Max(0.f,P.Skill-4);
    if(Id==Choir && Linked) P.Grenade=FMath::Max(0.f,P.Grenade-4);
    const int Bolts=Id==Spool?(Linked?3:1):Id==Meteor || Id==Spike?3:Id==Choir?5:2;
    TArray<int32,TInlineAllocator<5>> Struck;
    for(int Bolt=0;Bolt<Bolts;++Bolt)
    {
        int Best=INDEX_NONE;
        float Dist=(Id==Spool?1150.f:Id==Spike?1350.f:2400.f)*Range;
        for(int I=0;I<S.Foes.Num();++I)
        {
            const auto& F=S.Foes[I];
            if(I==Exclude || F.HP<=0 || Struck.Contains(I)) continue;
            const FVector End=Center(F);
            const float D=FVector::Dist(At,End);
            if(D<Dist && S.Clear(At,End)){Best=I;Dist=D;}
        }
        if(Best==INDEX_NONE) break;
        auto& F=S.Foes[Best];
        Struck.Add(Best);
        Flash(Center(F));
        if(Id==Thorns && Linked) P.Kit.Shield(3);
        if(Id==Choir) F.Freeze=FMath::Max(F.Freeze,F.Boss?.22f:1.f);
        const int Element=Id==Meteor?VM::Heat:Id==Thorns?VM::Toxic:VM::Shock;
        S.DamageFoe(Best,(Id==Meteor?135:Id==Spool?100:Id==Choir?90:Id==Spike?120:80)*Damage,Element,&P);
    }
}
}
