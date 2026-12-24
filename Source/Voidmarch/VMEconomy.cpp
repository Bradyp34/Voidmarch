#include "VMEconomy.h"
#include "VMGame.h"
#include "VMVisit.h"

namespace
{
bool Original()
{
#if UE_BUILD_SHIPPING
    return false;
#else
    static const bool Enabled=FParse::Param(FCommandLine::Get(),TEXT("VMVerify")) &&
        FParse::Param(FCommandLine::Get(),TEXT("VMEconomy")) &&
        FParse::Param(FCommandLine::Get(),TEXT("VMOriginalPrices"));
    return Enabled;
#endif
}
}

int32 FVMKit::Price(int32 I) const
{
    if(I>=6) return VM::Prices[I];
    if(Original()) return (I==3 || I==4 ? 58 : VM::Prices[I])+12*Purchases;
    const int32 Repeats=I==3?CycleBuys:I==4?DamageBuys:0;
    return VM::Prices[I]+13*Purchases+32*Repeats;
}

int32 VMEconomy::Crate(const FVMRun& R)
{
    return Original()?27+5*R.World+2*R.Depth():34+6*R.World+3*R.Depth();
}

int32 VMEconomy::ClearPay(const FVMRun& R)
{
    if(R.ShortVisit())
    {
        // Difficulty carries through the mandatory boss and depot. A patrol
        // can bring Medium close to Hard without overtaking the Hard payout.
        constexpr int Pay[]={14,26,52};
        const int Extra=R.Boss()?24:R.Cache()?4:VMVisit::Patrol(R)!=VMVisit::EPatrol::None?VMVisit::Bounty:0;
        return Pay[R.Danger()]+Extra;
    }
    if(R.Cache()) return 12;
    if(R.Boss()) return 37;
    const int32 Bonus=VMVisit::Patrol(R)==VMVisit::EPatrol::None?0:VMVisit::Bounty;
    return 13+7*R.Route+(!Original() && R.Route==2?4:0)+Bonus;
}

void VMEconomy::Payout(AVMState* S,AVMPilot* Killer,bool Boss)
{
    auto& K=Killer->Kit;
    if(Original())
    {
        K.Credit((Boss?15:3)+(K.Has(7)?3:0));
        return;
    }
    // A normal elimination is worth 3 to its owner and 1 to every other
    // squad member. A boss contributes 15 and 7 respectively.
    K.Credit((Boss?15:3)+int(K.Has(7)));
    for(auto* Other:S->Team()) if(Other!=Killer) Other->Kit.Credit(Boss?7:1);
}

void VMEconomy::Record(AVMState* S,bool Win)
{
#if !UE_BUILD_SHIPPING
    if(!FParse::Param(FCommandLine::Get(),TEXT("VMRecordEconomy")) &&
        !(S->Test && FParse::Param(FCommandLine::Get(),TEXT("VMEconomy")))) return;
    // Local opt-in only. Seat numbers identify rows within this session.
    // Measure before settlement. Points are already secure, and payout is
    // the total available to extract, including the stake from earlier pushes.
    const auto Crew=S->Team();
    const auto& R=S->Run;
    for(int I=0;I<Crew.Num();I++)
    {
        const auto& K=Crew[I]->Kit;
        UE_LOG(LogTemp,Display,TEXT("VM LEDGER seed=%d original=%d crew=%d seat=%d world=%d win=%d stop=%d seconds=%d earned=%d field=%d shop=%d cash=%d downs=%d kills=%d taken=%d shots=%d op=%d gun=%d power=%d path=%d rank=%d relics=%d damage=%.3f cycle=%.3f purchases=%d xp=%d points=%d operators=%d guns=%d finishes=%d pushes=%d stake=%d payout=%d"),
            R.Seed,int(Original()),Crew.Num(),I,R.World,int(Win),R.Leg,R.Elapsed,K.Earned,K.FieldSpent,K.ShopSpent,K.Money,K.Downs,K.Frags,K.DamageTaken,K.Shots,
            K.Op,K.Gun,K.Power,K.Path,K.Rank,K.Relics,K.Damage,K.Cycle,K.Purchases,R.XP,R.Points,R.Unlocked,R.GunMask,R.CoatMask,
            R.Pushes,R.Stake,Win?R.Payout():0);
    }
#endif
}
