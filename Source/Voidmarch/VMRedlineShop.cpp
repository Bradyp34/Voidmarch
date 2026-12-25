#include "VMRedlineShop.h"
#include "VMRedline.h"

namespace VMRedlineShop
{
int Offer(const FVMRun& R,const FVMKit& K,int Slot)
{
    if(!R.ShortVisit() || R.World<0 || Slot<0 || Slot>=Toggle) return 0;
    // One shuffle for the expedition. Pick one even and one odd card per
    // world, rotating partners after three worlds. Routes, saves and the
    // order in which a player shops never change the deck.
    static_assert(VMRedline::Count==6);
    int Deck[]={1,2,3,4,5,6};
    FRandomStream Stream(int32(uint32(R.Seed)^uint32(K.Op+1)*0x529bd361u^0xa173d6e9u));
    for(int I=VMRedline::Count-1;I>0;--I) Swap(Deck[I],Deck[Stream.RandRange(0,I)]);
    const int Index=2*((R.World%3+Slot*(R.World/3))%3)+Slot;
    // If the previous module would be offered again, substitute from its
    // own half of the deck. Remember the entry loadout across replacements.
    const int Entry=K.RedlineStop==R.World+1?K.RedlinePrior:K.Redline;
    return Deck[Index]==Entry?Deck[(Index+4)%VMRedline::Count]:Deck[Index];
}

int Code(const FVMRun& R,const FVMKit& K,int Slot)
{
    if(Slot<0 || Slot>Toggle || !R.ShortVisit() || R.World<0) return INDEX_NONE;
    // Only two low bits are a command. The host reconstructs the rest from
    // the exact preview. Even returning to the same module and state changes
    // the revision. The page marker is outside all normal stock row ranges.
    const uint32 Id=Slot==Toggle?K.Redline:Offer(R,K,Slot);
    const uint32 Receipt=uint32(R.Serial)*0x9e3779b9u ^ uint32(K.RedlineRevision) ^
        (uint32(K.Redline)<<15) ^ (uint32(K.RedlineActive)<<18) ^ (Id<<19);
    return int32(0x40000000u | ((Receipt&0x0fffffffu)<<2) | uint32(Slot));
}

bool TryBuy(const FVMRun& R,FVMKit& K,int Value)
{
    const int Slot=Value&3;
    if(Value<0 || R.Stage!=VM::Gate || !R.Cache() || !R.ShortVisit() || K.HP<=0 ||
       Value!=Code(R,K,Slot)) return false;
    if(Slot==Toggle)
    {
        if(K.Redline<1 || K.Redline>VMRedline::Count) return false;
        K.RedlineActive=!K.RedlineActive;
    }
    else
    {
        const int Id=Offer(R,K,Slot);
        if(!Id || Id==K.Redline || K.Money<VMRedline::Price) return false;
        if(K.RedlineStop!=R.World+1)
        {
            K.RedlineStop=R.World+1;
            K.RedlinePrior=K.Redline;
        }
        K.Money-=VMRedline::Price;
        K.ShopSpent+=VMRedline::Price;
        K.Redline=Id;
        K.RedlineActive=true;
    }
    if(K.RedlineActive) K.Barrier=FMath::Min(K.Barrier,K.ShieldLimit());
    K.RedlineRevision=(K.RedlineRevision+1)&0x7fff;
    return true;
}

void Purchase(AVMPilot& P,int Value)
{
    if(!P.HasAuthority() || !P.State || !P.Near(0)) return;
    const auto& R=P.State->Run;
    // The menu itself is local on network clients.
    if(P.IsLocallyControlled() && (P.Screen!=VM::Shop || P.Panel!=Panel || P.MapSerial!=R.Serial)) return;
    if(P.Swing>0 || P.Casting()){P.Tell(TEXT("Finish your action first"),6);return;}
    if(!TryBuy(R,P.Kit,Value)) return;
    VMRedline::Reset(P);
    P.ForceNetUpdate();
    P.State->Save(true);
    P.Tell(FString::Printf(TEXT("%s %s"),VMRedline::Name(P.Kit.Redline),
        P.Kit.RedlineActive?TEXT("activated"):TEXT("disabled")),7);
}

#if !UE_BUILD_SHIPPING
bool Test()
{
    FVMRun R;
    R.World=0; R.Leg=4; R.Serial=57; R.Stage=VM::Gate;
    R.VisitVersion=FVMRun::CurrentVisit;
    if(VMRedline::Price!=90 || Offer(R,FVMKit{},2)!=0) return false;
    for(int I=0;I<3;++I)
    {
        const float Top=FirstY+I*Pitch;
        if(Hit(FVector2D(57,Top+23))!=I || Hit(FVector2D(57,Top+Height+2))!=INDEX_NONE) return false;
    }
    for(float Width:{1440.f,1920.f})
        if(!Confirm(FVector2D(ButtonX(Width)+80,ButtonY+10),Width) ||
            Confirm(FVector2D(500,ButtonY+10),Width)) return false;
    for(int Seed=0;Seed<128;++Seed)
    {
        R.Seed=Seed;
        FVMKit K;
        K.Op=Seed%int(UE_ARRAY_COUNT(VM::Ops));
        K.Credit(180);
        int Seen=0;
        for(R.World=0;R.World<6;++R.World)
        {
            const int A=Offer(R,K,0),B=Offer(R,K,1);
            if(A==B || A<1 || B<1 || A>6 || B>6 || (Seen&((1<<A)|(1<<B)))) return false;
            Seen|=(1<<A)|(1<<B);
            if(R.World%3==2){if(Seen!=126) return false; Seen=0;}
            // A pilot carrying either of these modules should see two
            // other choices. That substitution must survive buying twice.
            for(int Old:{0,A,B})
            {
                FVMKit Buyer=K;
                Buyer.Redline=Old;
                const int First=Offer(R,Buyer,0),Second=Offer(R,Buyer,1);
                if(!First || !Second || First==Second || First==Old || Second==Old) return false;
                const int Initial=Code(R,Buyer,0),Stale=Code(R,Buyer,1);
                if(!TryBuy(R,Buyer,Initial) || Buyer.Redline!=First || !Buyer.Overclocked() ||
                    Buyer.ShopSpent!=90 || Buyer.Money!=90 || Buyer.RedlinePrior!=Old ||
                    Buyer.RedlineStop!=R.World+1 || TryBuy(R,Buyer,Initial) || TryBuy(R,Buyer,Stale) ||
                    TryBuy(R,Buyer,Code(R,Buyer,0))) return false;
                auto Resume=R;
                ++Resume.Serial;
                if(Offer(Resume,Buyer,0)!=First || Offer(Resume,Buyer,1)!=Second ||
                    TryBuy(Resume,Buyer,Code(R,Buyer,1)) || !TryBuy(Resume,Buyer,Code(Resume,Buyer,1)) ||
                    Buyer.Redline!=Second || Buyer.Money!=0 || Buyer.ShopSpent!=180 ||
                    Buyer.Purchases || Buyer.StockSold || Offer(Resume,Buyer,0)!=First ||
                    Offer(Resume,Buyer,1)!=Second || Buyer.RedlinePrior!=Old) return false;
            }
        }
    }
    R.World=0;
    FVMKit Pilot;
    Pilot.Credit(89);
    if(TryBuy(R,Pilot,Code(R,Pilot,0)) || TryBuy(R,Pilot,Code(R,Pilot,Toggle))) return false;
    Pilot.Credit(1);
    const int Buy=Code(R,Pilot,0);
    if(TryBuy(R,Pilot,-1) || TryBuy(R,Pilot,0) || TryBuy(R,Pilot,100) ||
        TryBuy(R,Pilot,Buy|3) || TryBuy(R,Pilot,Buy^4)) return false;
    R.Stage=VM::Fight;
    if(TryBuy(R,Pilot,Buy)) return false;
    R.Stage=VM::Gate; R.Leg=3;
    if(TryBuy(R,Pilot,Buy)) return false;
    R.Leg=4; R.VisitVersion=5;
    if(Offer(R,Pilot,0) || TryBuy(R,Pilot,Buy)) return false;
    R.VisitVersion=FVMRun::CurrentVisit;
    Pilot.HP=0;
    if(TryBuy(R,Pilot,Buy)) return false;
    Pilot.HP=100;
    Pilot.Shield(75);
    if(Pilot.Money!=90 || Pilot.ShopSpent || !TryBuy(R,Pilot,Buy) || Pilot.Barrier!=25) return false;
    const int Off=Code(R,Pilot,Toggle),Kept=Pilot.Redline;
    if(!TryBuy(R,Pilot,Off) || Pilot.RedlineActive || Pilot.ShieldLimit()!=75 || Pilot.Barrier!=25 ||
        TryBuy(R,Pilot,Off)) return false;
    Pilot.Shield(50);
    const int On=Code(R,Pilot,Toggle);
    if(!TryBuy(R,Pilot,On) || !Pilot.Overclocked() || Pilot.Barrier!=25 || TryBuy(R,Pilot,On) ||
        TryBuy(R,Pilot,Off) || Pilot.Money || Pilot.ShopSpent!=90 || Pilot.Redline!=Kept) return false;
    Pilot.RedlineRevision=32767;
    return TryBuy(R,Pilot,Code(R,Pilot,Toggle)) && !Pilot.RedlineRevision &&
        !Pilot.RedlineActive && Pilot.Redline==Kept && Pilot.HP==100;
}
#endif
}
