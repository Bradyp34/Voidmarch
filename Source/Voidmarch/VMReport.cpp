#include "VMReport.h"
#include "VMGame.h"

void FVMOutput::Add(EVMSource Source,int32 Loss)
{
    switch(Source)
    {
    case EVMSource::BankShot:
    case EVMSource::Gun: Gun+=Loss; break;
    case EVMSource::BladeArt: BladeDamage+=Loss; Melee+=Loss; break;
    case EVMSource::Melee: Melee+=Loss; break;
    case EVMSource::OrdnanceCore: CoreDamage+=Loss; Ordnance+=Loss; break;
    case EVMSource::Ordnance: Ordnance+=Loss; break;
    case EVMSource::Active: Active+=Loss; break;
    case EVMSource::Trait: Trait+=Loss; break;
    case EVMSource::Effects: Effects+=Loss; break;
    }
}

bool FVMOutput::Valid(int32 Damage) const
{
    return Gun>=0 && Melee>=0 && Ordnance>=0 && Active>=0 && Trait>=0 && Effects>=0 &&
        Activations>=0 && Activations<=10000000 && Cores>=0 && Cores<=1000000 &&
        CoreDamage>=0 && CoreDamage<=Ordnance && BladeDamage>=0 && BladeDamage<=Melee &&
        Parries>=0 && Parries<=1000000 && Arts>=0 && Arts<=1000000 &&
        int64(Gun)+Melee+Ordnance+Active+Trait+Effects<=Damage;
}

FString FVMOutput::Highlight(int32 Total) const
{
    const int32 Amounts[]={Gun,Melee,Ordnance,Active,Trait,Effects};
    const TCHAR* Labels[]={TEXT("Gun"),TEXT("Melee"),TEXT("Ordnance"),TEXT("Active ability"),
        TEXT("Gun traits"),TEXT("Other effects")};
    int32 Best=0;
    for(int32 I=1;I<UE_ARRAY_COUNT(Amounts);++I)
        if(Amounts[I]>Amounts[Best]) Best=I;
    if(!Amounts[Best]) return {};
    return FString::Printf(TEXT("%s  %d of %d damage"),Labels[Best],Amounts[Best],Total);
}

void VMReport::Clear(AVMPilot& P)
{
    P.RecentHits.Reset();
    P.LastStand.Reset();
}

void VMReport::Record(AVMPilot& P,const FVMThreat& Threat,int32 Loss,bool Saved,bool Down)
{
    if(!P.HasAuthority() || !P.State) return;
    // Reviving and taking a new hit can happen between two character ticks.
    if(!P.LastStand.IsEmpty()) Clear(P);
    auto& Hits=P.RecentHits;
    if(Hits.Num()>=3) Hits.Pop(EAllowShrinking::No);
    Hits.InsertDefaulted(0);
    auto& H=Hits[0];
    H.Source=Threat.Source.IsEmpty()?TEXT("Unknown source"):Threat.Source;
    H.Move=Threat.Move.IsEmpty()?TEXT("Hit"):Threat.Move;
    H.Damage=Loss;
    H.AtMs=FMath::RoundToInt(P.State->RunClock*1000.f);
    H.Saved=Saved;
    H.Down=Down;
    if(Down)
    {
        H.Advice=Threat.Advice;
        P.LastStand=Hits;
        P.ForceNetUpdate();
    }
#if !UE_BUILD_SHIPPING
    static const bool Ledger=FParse::Param(FCommandLine::Get(),TEXT("VMEconomy"));
    if(P.State->Test && Ledger)
        UE_LOG(LogTemp,Display,TEXT("VM WOUND world=%d leg=%d ms=%d damage=%d hp=%.1f saved=%d down=%d from=%s move=%s"),
            P.State->Run.World,P.State->Run.Leg,H.AtMs,Loss,P.Kit.HP,int(Saved),int(Down),*H.Source,*H.Move);
#endif
}
