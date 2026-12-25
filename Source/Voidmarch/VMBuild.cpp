#include "VMBuild.h"
#include "VMMastery.h"
#include "VMPair.h"
#include "VMGame.h"
#include "VMTalents.h"
#include "VMReward.h"
#include "VMArchive.h"

namespace VMBuild
{
namespace
{
struct FNode {const TCHAR *Name,*Help;};
constexpr FNode TreeNodes[]={
    {TEXT("Overcharge"),TEXT("Increase this surge's damage by 30%.")},
    {TEXT("Ignition"),TEXT("Add a 42 damage fire burst at the trigger.")},
    {TEXT("Pressure front"),TEXT("Extend range and blast radius by 35%.")},
    {TEXT("Ash cloud"),TEXT("Ignition spreads over 5 m and deals 95 fire.")},
    {TEXT("Flash arc"),TEXT("Ignition arcs for 110 shock to two nearby targets.")},
    {TEXT("Dead winter"),TEXT("Freeze enemies within 4 m. Bosses thaw faster.")},
    {TEXT("Event horizon"),TEXT("Pull enemies within 6 m toward the impact.")},
    {TEXT("Slipstream"),TEXT("Gain 3% movement speed while this tree is equipped.")},
    {TEXT("Short step"),TEXT("Recover 0.6 s of dash cooldown on activation.")},
    {TEXT("Breakaway"),TEXT("Gain a 1.5 s sprint burst on activation.")},
    {TEXT("Wind shear"),TEXT("Deal 85 cold damage to enemies within 4 m of you.")},
    {TEXT("Slip cover"),TEXT("Gain 0.55 s of protection on activation.")},
    {TEXT("Rally"),TEXT("Share your speed burst with living allies within 9 m.")},
    {TEXT("Unbroken stride"),TEXT("Refill stamina and load 20% of your magazine.")},
    {TEXT("Reactor"),TEXT("Recover 0.75 s of ordnance cooldown.")},
    {TEXT("Siphon"),TEXT("Gain 3 shield on activation.")},
    {TEXT("Backfeed"),TEXT("Recover 1.25 s of tactical cooldown.")},
    {TEXT("Field ward"),TEXT("Give each standing pilot within 8 m 6 shield.")},
    {TEXT("Second skin"),TEXT("Below half HP, gain 9 shield and 0.4 s guard.")},
    {TEXT("Double charge"),TEXT("Recover another 2 s of ordnance cooldown.")},
    {TEXT("Live wire"),TEXT("Hit three visible enemies for 68 shock each.")}
};
static_assert(UE_ARRAY_COUNT(TreeNodes)==Nodes);
// One signature at the end of the ignition fork reflects the source
// power. Other forks let the player trade identity for utility.
constexpr FNode Signatures[]={
    {TEXT("Lightning rod"),TEXT("Chain an additional 115 shock to four targets.")},
    {TEXT("Solar flare"),TEXT("Ignite a 6 m area for 155 extra fire damage.")},
    {TEXT("Graviton blade"),TEXT("Draw foes from 7 m and crush them for 110 void.")},
    {TEXT("Whiteout"),TEXT("Scatter 145 cold damage around you in a 6 m ring.")},
    {TEXT("Extinction"),TEXT("Your cast releases a second blast of 180 fire in 7 m.")},
    {TEXT("Encore"),TEXT("Recover 5 s of ordnance time and refill dash.")},
    {TEXT("Briar patch"),TEXT("Flood a 6 m area around you with 140 toxin.")},
    {TEXT("Transfusion"),TEXT("Break an enemy shield to grant nearby pilots 12 shield.")},
    {TEXT("Reseeding"),TEXT("Restore a quarter of your magazine and gain 7 shield.")},
    {TEXT("Silent peal"),TEXT("Reloading empty also freezes nearby enemies for 2 s.")},
    {TEXT("Implosion"),TEXT("Collapse the vortex for another 200 void in 3 m.")},
    {TEXT("Storm runner"),TEXT("Melee kills refill stamina and grant 3 s of speed.")}
};
static_assert(UE_ARRAY_COUNT(Signatures)==Class);
int32 Cost(int32 Node){return Node%7>=3?2:1;}
int32 Mask(const FVMKit& K,int32 Id){return K.Growth.IsValidIndex(Id)?K.Growth[Id]:0;}
int32 Sibling(int N){return N%7==0?INDEX_NONE:N+(N%7%2?1:-1);}
bool Open(int M,int N)
{
    if(N<0 || N>=Nodes || M&(1<<N)) return false;
    if(N%7==0) return true;
    return !(M&(1<<Sibling(N))) && (M&(1<<Parent(N)));
}
bool Equipped(const FVMKit& K,int32 Id)
{
    return Id==Class?K.Path>=0:VMSurge::Owned(K,Id);
}
// Bits 0..20 remain the original tree. Two bits choose a column and one
// stores its second rank. A reset or exchange refunds the whole investment.
constexpr int BranchMask=(1<<Nodes)-1,Upgrade=1<<23;
constexpr int MasterCost[]={7,10};
int Focus(int M){return (M>>21)&3;}
int Level(int M){return Focus(M)?1+int(bool(M&Upgrade)):0;}
bool Finished(int M){return Spent(M&BranchMask)==12;}
struct FTrade {int32 Out,In;};
TArray<FTrade> Choices(const FVMRun& R,const FVMKit& K)
{
    TArray<FTrade> Result;
    const bool FreeSlot=FMath::CountBits(uint64(K.Surges))<VMSurge::Slots(R);
    for(int NewId=0;NewId<Class;++NewId)
    {
        if(!(K.SurgeBank&(1<<NewId)) || VMSurge::Owned(K,NewId)) continue;
        if(FreeSlot) Result.Add({Class,NewId});
        else for(int Old=0;Old<Class;++Old)
            if(VMSurge::Owned(K,Old)) Result.Add({Old,NewId});
    }
    return Result;
}
int TradeCode(const FTrade& T){return 1000+T.Out*32+T.In;}
bool Apply(const FVMRun& R,FVMKit& K,int Code)
{
    if(R.Stage!=VM::Gate || R.World<0 || K.HP<=0 || Code<0) return false;
    if(Code>=1000)
    {
        if(K.Money<ExchangePrice) return false;
        for(const FTrade& T:Choices(R,K))
        {
            if(TradeCode(T)!=Code) continue;
            if(T.Out!=Class)
            {
                Release(K,T.Out);
                K.SurgeBank|=1<<T.Out;
                K.Surges&=~(1<<T.Out);
            }
            K.Surges|=1<<T.In;
            K.Money-=ExchangePrice;
            K.ShopSpent+=ExchangePrice;
            return true;
        }
        return false;
    }
    const int Id=Code/32,Node=Code%32;
    if(Id>Class || !Equipped(K,Id)) return false;
    if(Node==Refund)
    {
        if(!Mask(K,Id) || K.Money<ResetPrice) return false;
        Release(K,Id);
        K.Money-=ResetPrice;
        K.ShopSpent+=ResetPrice;
        return true;
    }
    if(Node>=FirstMastery && Node<FirstMastery+6)
    {
        const int M=Mask(K,Id),Path=(Node-FirstMastery)%3+1;
        const int Stage=Level(M);
        if(!Finished(M) || Stage!=(Node-FirstMastery)/3 || (Stage && Focus(M)!=Path) || K.Insights<MasterCost[Stage]) return false;
        K.Growth[Id]|=Stage?Upgrade:Path<<21;
        K.Insights-=MasterCost[Stage];
        return true;
    }
    if(!Open(Mask(K,Id),Node) || K.Insights<Cost(Node)) return false;
    if(K.Growth.IsEmpty()) K.Growth.SetNumZeroed(Class+1);
    if(!K.Growth.IsValidIndex(Id)) return false;
    K.Growth[Id]|=1<<Node;
    K.Insights-=Cost(Node);
    return true;
}
}
int32 Parent(int32 N){return N%7==0?INDEX_NONE:N-N%7+(N%7-1)/2;}
int32 Spent(int32 M)
{
    int Total=Focus(M)?MasterCost[0]+((M&Upgrade)?MasterCost[1]:0):0;
    for(int I=0;I<Nodes;++I) if(M&(1<<I)) Total+=Cost(I);
    return Total;
}
bool Has(const FVMKit& K,int32 Id,int32 Node)
{
    return Node>=0 && Node<Nodes && (Mask(K,Id)&(1<<Node));
}
int32 Mastery(const FVMKit& K,int32 Id){return Focus(Mask(K,Id));}
int32 Rank(const FVMKit& K,int32 Id){return Level(Mask(K,Id));}
const TCHAR* MasteryName(int32 Path)
{
    constexpr const TCHAR* Labels[]={TEXT(""),TEXT("Sundering bolt"),TEXT("Flash step"),TEXT("Soul tether")};
    return Labels[FMath::Clamp(Path,0,3)];
}
FString MasteryEffect(int32 Path,int32 Stage)
{
    if(Path==1) return FString::Printf(TEXT("Strike the strongest visible foe within 14 m for %d damage."),Stage==2?420:240);
    if(Path==2) return FString::Printf(TEXT("Refresh your dash and refill %d%% of your magazine."),Stage==2?50:25);
    return FString::Printf(TEXT("Drain up to 3 foes for %d each. Grant %d shield per hit."),Stage==2?100:60,Stage==2?9:5);
}
bool Valid(const FVMKit& K)
{
    if((!K.Growth.IsEmpty() && K.Growth.Num()!=Class+1) || K.Insights<0 || K.Insights>10000 ||
       K.SurgeBank<0 || K.SurgeBank>=(1<<Class)) return false;
    for(int N:{K.Pace,K.EdgePower,K.Precision,K.DashRate,K.OrdnanceRate,K.ShieldBreach,K.Armor})
        if(N<0 || N>10000) return false;
    for(int Id=0;Id<K.Growth.Num();++Id)
    {
        const int M=Mask(K,Id);
        if(M<0 || M>=(1<<24) || (M && !Equipped(K,Id)) ||
            ((M&Upgrade) && !Focus(M)) || (Focus(M) && !Finished(M))) return false;
        for(int I=0;I<Nodes;++I) if((M&(1<<I)) && !Open(M&~(1<<I),I)) return false;
    }
    return true;
}
void Release(FVMKit& K,int32 Id)
{
    K.Insights+=Spent(Mask(K,Id));
    if(K.Growth.IsValidIndex(Id)) K.Growth[Id]=0;
}
void Earn(const FVMRun& R,FVMKit& K,int32 Seen)
{
    K.Insights+=R.InsightPay();
    K.SurgeBank|=K.Surges;
    if(Seen>=0 && Seen<Class) K.SurgeBank|=1<<Seen;
    // Offer an extra alternative at depots, and sometimes after a dry
    // room, even while a player keeps an evolved pair.
    FRandomStream Roll(int32(uint32(R.Layout())^uint32(K.Op+1)*0x8bcad391u));
    TArray<int32> Pool;
    for(int Id=0;Id<Class;++Id)
        if(!(K.SurgeBank&(1<<Id)) && VMSurge::Requirement(R,Id).IsEmpty())
            for(int I=0;I<(Id<4 || Id==VMSurge::Bloom || Id==VMSurge::Bell?5:Id==VMSurge::Thorns || Id==VMSurge::Blood?1:2);++I) Pool.Add(Id);
    if(!Pool.IsEmpty() && (R.Cache() || (Seen<0 && !R.Boss() && Roll.FRand()<.25f)))
        K.SurgeBank|=1<<Pool[Roll.RandRange(0,Pool.Num()-1)];
}
int32 Tabs(const FVMKit& K){return 2+int(K.Path>=0)+FMath::CountBits(uint64(K.Surges));}
int32 Tree(const FVMKit& K,int32 Panel)
{
    if(Panel<1) return INDEX_NONE;
    for(int Id=0;Id<=Class;++Id) if(Equipped(K,Id) && !--Panel) return Id;
    return INDEX_NONE;
}
const TCHAR* Tab(const FVMKit& K,int32 Panel)
{
    if(!Panel) return TEXT("Kit");
    const int Id=Tree(K,Panel);
    return Id<0?TEXT("Exchange"):Id==Class?TEXT("Class"):VMSurge::Info(Id).Name;
}
int32 Rows(const FVMRun& R,const FVMKit& K,int32 Panel)
{
    return Tree(K,Panel)<0?FMath::Max(1,Choices(R,K).Num()):Nodes+1;
}
FOption Option(const FVMRun& R,const FVMKit& K,int32 Panel,int32 Row)
{
    FOption O;
    O.Code=INDEX_NONE;
    const int Id=Tree(K,Panel);
    if(Id<0)
    {
        const auto List=Choices(R,K);
        if(!List.IsValidIndex(Row))
        {
            O.Name=TEXT("No exchanges yet");
            O.Detail=TEXT("Clear more rooms to find alternative surges.");
            return O;
        }
        const auto T=List[Row];
        const auto& S=VMSurge::Info(T.In);
        O.Name=FString::Printf(TEXT("%s   >   %s"),T.Out==Class?TEXT("Empty slot"):VMSurge::Info(T.Out).Name,S.Name);
        O.Detail=S.Effect;
        if(T.Out!=VMSurge::Partner(T.In) && VMSurge::Owned(K,VMSurge::Partner(T.In)))
        {
            const auto& Combo=VMPair::Info(T.In/2);
            O.Detail=FString::Printf(TEXT("%s   /   %s"),Combo.Name,Combo.Effect);
        }
        O.Action=FString::Printf(TEXT("%d salvage"),ExchangePrice);
        O.Code=TradeCode(T);
        O.Ready=K.Money>=ExchangePrice;
    }
    else if(Row==Refund)
    {
        const int Points=Spent(Mask(K,Id));
        O.Name=TEXT("Reset this tree");
        O.Action=Points?FString::Printf(TEXT("%d salvage"),ResetPrice):FString(TEXT("Nothing spent"));
        O.Detail=FString::Printf(TEXT("Refund %d insight and reopen every fork in this tree."),Points);
        O.Code=32*Id+Row;
        O.Ready=Points && K.Money>=ResetPrice;
    }
    else if(Row>=0 && Row<Nodes)
    {
        O.Code=32*Id+Row;
        O.Name=TreeNodes[Row].Name;
        O.Detail=TreeNodes[Row].Help;
        if(Row==3 && Id!=Class)
        {
            O.Name=Signatures[Id].Name;
            O.Detail=Signatures[Id].Help;
        }
        if(Id==Class && (Row==3 || Row==4))
        {
            const int Path=Row==3?K.Path:1-K.Path;
            const int Rank=Row==3?K.Rank+1:1;
            O.Name=FString(Row==3?TEXT("Master    "):TEXT("Learn    "))+VMTalents::Name(K.Op,Path);
            O.Detail=FString::Printf(TEXT("Rank %d   /   %s"),Rank,*VMTalents::Benefit(K.Op,Path,Rank));
        }
        if(!Row && Id==Class) O.Detail=TEXT("Your active releases a 130 damage shock burst.");
        O.Active=Has(K,Id,Row);
        O.Ready=Open(Mask(K,Id),Row) && K.Insights>=Cost(Row);
        O.Action=O.Active?FString(TEXT("Active")):Open(Mask(K,Id),Row)?
            FString::Printf(TEXT("%d insight"),Cost(Row)):Sibling(Row)>=0 && Has(K,Id,Sibling(Row))?
            FString(TEXT("Other path")):FString(TEXT("Needs "))+TreeNodes[Parent(Row)].Name;
    }
    // A completed column keeps its final perk. Pick its lit end node
    // again once every column is complete to specialize this tree.
    if(Id>=0 && O.Active && Row%7>=3 && Finished(Mask(K,Id)))
    {
        const int Path=Row/7+1,Chosen=Mastery(K,Id),Stage=Rank(K,Id);
        if(!Chosen || Chosen==Path)
        {
            O.Perk=MoveTemp(O.Name); O.PerkHelp=MoveTemp(O.Detail);
            O.Specialize=Path;
            O.Name=MasteryName(Path);
            O.DisplayRank=FMath::Clamp(Stage+int(R.Stage==VM::Gate),1,2);
            O.Detail=MasteryEffect(Path,O.DisplayRank);
            O.Action=Stage==2?TEXT("Max rank"):FString::Printf(TEXT("%s    %d insight"),Stage?TEXT("Rank 2"):TEXT("Master"),MasterCost[Stage]);
            if(R.Stage!=VM::Gate) O.Action=Stage?FString::Printf(TEXT("Rank %d equipped"),Stage):TEXT("Master at a gate");
            O.Code=Stage==2?INDEX_NONE:Id*32+FirstMastery+Path-1+3*Stage;
            O.Ready=Stage<2 && K.Insights>=MasterCost[Stage];
        }
    }
    O.Ready&=R.Stage==VM::Gate && K.HP>0;
    return O;
}

void Choose(AVMPilot& P,int32 Code)
{
    if(!P.HasAuthority() || !P.State) return;
    const int Prior=P.Kit.Insights;
    if(!Apply(P.ViewRun(),P.Kit,Code))
    {
        P.Tell(P.State->Run.Stage!=VM::Gate?TEXT("Claim the cache and clear the room first"):TEXT("Check the path and cost first"),6);
        return;
    }
    if(Code>=1000) P.Show(VM::None);
    P.State->Save(true);
    P.ForceNetUpdate();
    const int Returned=P.Kit.Insights-Prior;
    FString Message=Code>=1000?TEXT("Surge equipped"):Code%32==Refund?TEXT("Tree reset"):TEXT("Branch learned");
    if(Code<1000 && Code%32>=FirstMastery)
    {
        const int TreeId=Code/32;
        Message=FString::Printf(TEXT("%s    Rank %d"),MasteryName(Mastery(P.Kit,TreeId)),Rank(P.Kit,TreeId));
    }
    if(Code>=1000)
    {
        P.Combo={};
        const int Id=(Code-1000)%32;
        if(VMSurge::Evolved(P.Kit,Id))
            Message=FString::Printf(TEXT("Combo ready   /   %s   /   Check bag"),VMPair::Info(Id/2).Name);
    }
    if(Returned>0) Message+=FString::Printf(TEXT("   /   +%d insight"),Returned);
    P.Tell(Message,7);
}
float MoveSpeed(const FVMKit& K)
{
    int Pct=K.Pace;
    for(int M:K.Growth) if(M&(1<<7)) Pct+=3;
    return 1.f+.01f*FMath::Min(60,Pct);
}

void Activate(AVMPilot& P,int32 Id,FVector At)
{
    auto& K=P.Kit;
    if(!P.State || !P.HasAuthority() || !Mask(K,Id) || !Equipped(K,Id)) return;
    auto& S=*P.State;
    if(S.Run.Stage!=VM::Fight || !S.Run.WaveBand || K.HP<=0) return;
    const double Now=S.FightAge;
    if(P.LastGrowth.Num()<=Class) P.LastGrowth.Init(-1.e9,Class+1);
    if(Now-P.LastGrowth[Id]<1.5 || !S.Foes.ContainsByPredicate([](const FVMFoe& F){return F.HP>0;})) return;
    P.LastGrowth[Id]=Now;
    TGuardValue<bool> Secondary(P.Proc,true);
    auto On=[&](int I){return Has(K,Id,I);};
    const float Radius=On(2)?1.35f:1.f;
    if(Id==Class && On(0)) S.Burst(At,420*Radius,130,VM::Shock,&P);
    if(On(1)) S.Burst(At,260,42,VM::Heat,&P);
    if(On(3)) switch(Id)
    {
    case VMSurge::Sun: S.Burst(At,600,155,VM::Heat,&P);break;
    case VMSurge::Edge: S.Burst(At,700,110,VM::Void,&P,true);break;
    case VMSurge::Wake: S.Burst(At,600,145,VM::Cold,&P);break;
    case VMSurge::Meteor: S.Burst(At,700,180,VM::Heat,&P);break;
    case VMSurge::Choir: P.Grenade=FMath::Max(0.f,P.Grenade-5);P.DashCooldown=0;break;
    case VMSurge::Thorns: S.Burst(At,600,140,VM::Toxic,&P);break;
    case VMSurge::Blood:
        for(auto* Ally:S.Team()) if(Ally->Kit.HP>0 && FVector::Distance(P.Origin(),Ally->Origin())<900) Ally->Kit.Shield(12);
        break;
    case VMSurge::Bloom: K.Ammo=FMath::Min(K.MaxAmmo(),K.Ammo+(K.MaxAmmo()+3)/4);K.Shield(7);break;
    case VMSurge::Vortex: S.Burst(At,300,200,VM::Void,&P);break;
    case VMSurge::Spike: P.Energy=1;P.Rush=FMath::Max(3.f,P.Rush);break;
    }
    if(On(6)) S.Burst(At,600,20,VM::Void,&P,true);
    const bool Echo=On(3) && Id==VMSurge::Bell;
    const bool Lightning=On(3) && Id==VMSurge::Spool;
    if(On(5) || (On(4) && Id!=Class) || On(20) || Echo || Lightning)
    {
        int Arcs=Lightning?4:(On(4) && Id!=Class)?2:0,Wires=On(20)?3:0;
        for(int I=0;I<S.Foes.Num();++I)
        {
            auto& F=S.Foes[I];
            const FVector End=F.Pos+FVector(0,0,55);
            const double D=FVector::Distance(End,At);
            if(F.HP<=0 || D>1400 || !S.Clear(At,End)) continue;
            if((On(5) || Echo) && D<(Echo?500:400)) F.Freeze=FMath::Max(F.Freeze,F.Boss?.22f:Echo?2.f:1.25f);
            const float Hit=(Arcs>0?(Lightning?115:110):0)+(Wires>0?68:0);
            if(Hit>0){--Arcs;--Wires;S.FX(At,End,0x72ECFF,45,-1);S.DamageFoe(I,Hit,VM::Shock,&P);}
        }
    }
    if(On(8)) P.DashCooldown=FMath::Max(0.f,P.DashCooldown-.6f);
    if(On(9)) P.Rush=FMath::Max(P.Rush,1.5f);
    if(On(10)) S.Burst(P.Origin(),400,85,VM::Cold,&P);
    if(On(11)) P.Guard=FMath::Max(P.Guard,.55f);
    if(On(12) || On(17))
    {
        for(auto* Friend:S.Team()) if(Friend!=&P && Friend->Kit.HP>0)
        {
            const double Range=FVector::Distance(P.Origin(),Friend->Origin());
            if(On(12) && Range<=900) Friend->Rush=FMath::Max(Friend->Rush,1.5f);
            if(On(17) && Range<=800) Friend->Kit.Shield(6);
        }
    }
    if(On(13)){P.Energy=1;K.Ammo=FMath::Min(K.MaxAmmo(),K.Ammo+FMath::CeilToInt(.2f*K.MaxAmmo()));}
    if(On(14)) P.Grenade=FMath::Max(0.f,P.Grenade-(On(19)?2.75f:.75f));
    if(On(16)) P.Skill=FMath::Max(0.f,P.Skill-1.25f);
    if(On(18) && K.HP<K.MaxHP()*.5f){K.Shield(9);P.Guard=FMath::Max(.4f,P.Guard);}
    if(On(15)) K.Shield(3);
    VMMastery::Trigger(P,Id,At);
}

#if !UE_BUILD_SHIPPING
bool Test()
{
    FVMRun R;
    R.World=1; R.Leg=4; R.Stage=VM::Gate;
    FVMKit K;
    K.Path=K.Rank=1;
    K.Surges=7;
    K.SurgeBank=15;
    K.Insights=4;
    K.Money=44;
    const int Exchange=TradeCode({0,3});
    if(Apply(R,K,Exchange) || Apply(R,K,2) || !Valid(K) || Tabs(K)!=6) return false;
    K.Money=90;
    if(!Apply(R,K,0) || !Apply(R,K,1) || Apply(R,K,2) || !Apply(R,K,3) ||
        Apply(R,K,3) || !Valid(K) || K.Insights || !Apply(R,K,Exchange) ||
        K.Money!=45 || K.Insights!=4 || K.Surges!=14 || Apply(R,K,Exchange) || !Valid(K)) return false;
    R.Stage=VM::Fight;
    if(Apply(R,K,32) || Apply(R,K,TradeCode({3,0}))) return false;
    R.Stage=VM::Gate;
    for(int Id=0;Id<=Class;++Id) for(int Root:{0,7,14}) for(int Leaf:{3,4,5,6})
    {
        K.Surges=Id<Class?1<<Id:0;
        K.Money=ResetPrice;
        for(int N:{Root,Parent(Root+Leaf),Root+Leaf})
        {
            if(!Apply(R,K,32*Id+N) || !Valid(K)) return false;
            if(N%7 && Apply(R,K,32*Id+Sibling(N))) return false;
        }
        if(K.Insights || !Apply(R,K,32*Id+Refund) || K.Money || K.Insights!=4 || !Valid(K)) return false;
    }
    // Try every mastery on every tree, including hostile or delayed requests
    // for the other branch and a stale duplicate rank-one purchase.
    for(int Id=0;Id<=Class;++Id) for(int Path=0;Path<3;++Path)
    {
        FVMKit Hero;
        Hero.Path=0; Hero.Rank=1;
        if(Id<Class) Hero.Surges=1<<Id;
        Hero.Insights=29; Hero.Money=ResetPrice;
        const int Start=Id*32+FirstMastery+Path;
        if(Apply(R,Hero,Start)) return false;
        for(int N:{0,1,3,7,8,11,14,15,18}) if(!Apply(R,Hero,Id*32+N)) return false;
        if(!Valid(Hero) || Apply(R,Hero,Start+3) || !Apply(R,Hero,Start) || !Valid(Hero) ||
           Apply(R,Hero,Start) || Apply(R,Hero,Id*32+FirstMastery+3+(Path+1)%3) ||
           Hero.Insights!=10 || Rank(Hero,Id)!=1 || Mastery(Hero,Id)!=Path+1) return false;
        R.Stage=VM::Fight;
        if(Apply(R,Hero,Start+3)) return false;
        R.Stage=VM::Gate;
        if(!Apply(R,Hero,Start+3) || Hero.Insights || !Valid(Hero) || Rank(Hero,Id)!=2 ||
            Spent(Hero.Growth[Id])!=29 || Apply(R,Hero,Start+3) || !Apply(R,Hero,Id*32+Refund) ||
            Hero.Insights!=29 || Hero.Money || Mastery(Hero,Id) || !Valid(Hero)) return false;
    }
    UE_LOG(LogTemp,Display,TEXT("VM MASTERY PURCHASE trees=13 choices=39 refunds=39"));
    K.Growth[Class]=1<<3;
    if(Valid(K)) return false;
    K=FVMKit();
    R.World=0;R.Leg=1;
    FVMKit Early;
    Early.Money=2*ExchangePrice;
    Earn(R,Early,VMSurge::Sun);
    if(Early.Insights!=1 || Early.Surges || !Apply(R,Early,TradeCode({Class,VMSurge::Sun}))) return false;
    R.Leg=3;
    Earn(R,Early,INDEX_NONE);
    if(Early.Insights!=3 || Early.SurgeBank!=(1<<VMSurge::Sun)) return false;
    R.Leg=4;
    Earn(R,Early,VMSurge::Spool);
    if(Early.Insights!=4 || FMath::CountBits(uint64(Early.SurgeBank))!=3 ||
        !Apply(R,Early,TradeCode({Class,VMSurge::Spool})) || !VMSurge::Evolved(Early,VMSurge::Sun) ||
        Early.Money || !Valid(Early)) return false;
    int Guns=0,Powers=0,Blades=0,Stats=0;
    for(int I=0;I<2048;++I)
    {
        R.Seed=I; R.Leg=1+I%12;
        for(const auto& Card:VMReward::Deal(R,K))
        {
            using VMReward::EKind;
            if(Card.Kind==EKind::Gun) Guns|=1<<Card.Id;
            if(Card.Kind==EKind::Spell || Card.Kind==EKind::Grenade) Powers|=1<<Card.Id;
            if(Card.Kind==EKind::Melee) Blades|=1<<Card.Id;
            if(Card.Kind==EKind::Upgrade) Stats|=1<<Card.Id;
        }
    }
    auto Count=[](int N){return int(FMath::CountBits(uint64(N)));};
    UE_LOG(LogTemp,Display,TEXT("VM BUILD fresh guns=%d powers=%d blades=%d upgrades=%d branches=156"),Count(Guns),Count(Powers),Count(Blades),Count(Stats));
    return Count(Guns)>=16 && Count(Powers)>=9 && Count(Blades)>=3 && Count(Stats)==VMArchive::UpgradeCount &&
        VMReward::Apply({VMReward::EKind::Upgrade,7},K) && MoveSpeed(K)>1.05f;
}
#endif
}
