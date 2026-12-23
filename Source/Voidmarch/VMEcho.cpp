#include "VMEcho.h"
#include "VMVisit.h"
#include "VMEchoLayout.h"

namespace VMEcho
{
namespace
{
constexpr int All=(1<<VMEchoPower::Count)-1;
constexpr float Window=6.f;
bool IsId(int Id){return Id>=0 && Id<VMEchoPower::Count;}
bool Full(const FVMKit& K){return FMath::CountBits(uint64(K.Echoes))>=3;}

struct FTrial
{
    int First,Second,Target;
    bool Combo() const {return Second!=INDEX_NONE;}
};

// Keep the same contract when the route changes and the next objective loads.
FTrial Trial(const FVMRun& R,int Id)
{
    const int Group=Id/3;
    const int Sector=FMath::Clamp((R.Leg-1)/4,0,2);
    const uint32 Roll=VMVisit::Draw(R,0x321c1u+Sector);
    if((Group&1)==int(Roll&1))
    {
        constexpr int Actions[]={3,4,3,1,1,1};
        return {Group,INDEX_NONE,Actions[Group]};
    }
    // End on an action that doesn't depend on a lengthy cooldown.
    int End=VMVisit::Draw(R,0x554132u+Id+Sector*31)%3;
    if(End==Group) End=(End+1+(Roll>>1)%2)%3;
    return {Group,End,2};
}

bool Advance(FVMKit& K,const FTrial& T,int Action,float Clock)
{
    if(K.EchoProgress>=T.Target) return false;
    if(T.Combo())
    {
        if(Clock>=K.EchoUntil) K.EchoProgress=K.EchoSeconds=0;
        if(Action==T.First)
        {
            K.EchoProgress=1;
            K.EchoUntil=Clock+Window;
            K.EchoSeconds=int(Window);
        }
        else if(K.EchoProgress && Action==T.Second)
        {
            K.EchoProgress=2;
            K.EchoUntil=0;
            K.EchoSeconds=0;
        }
    }
    else if(Action==T.First) ++K.EchoProgress;
    return K.EchoProgress==T.Target;
}

enum class EResult { Missed, Repeat, Equipped, Stored };
EResult Resolve(FVMKit& K,bool Success)
{
    const int Bit=1<<K.EchoTrial;
    K.EchoTrial=INDEX_NONE;
    K.EchoProgress=0;
    K.EchoUntil=0;
    K.EchoSeconds=0;
    if(!Success) return EResult::Missed;
    if(K.EchoBank&Bit)
    {
        K.Insights+=2;
        return EResult::Repeat;
    }
    K.EchoBank|=Bit;
    if(Full(K)) return EResult::Stored;
    K.Echoes|=Bit;
    return EResult::Equipped;
}
}

bool Site(const FVMRun& R)
{
    return R.Stage==VM::Gate && R.World>=0 && R.World<6 && R.Leg>=1 && R.Leg<=9 && R.Leg%4==1;
}

int Offer(const FVMRun& R,const FVMKit& K,int Slot)
{
    if(!Site(R) || Slot<0 || Slot>1) return INDEX_NONE;
    // Two permutations of three. Pair one action trial with one combo at each
    // gate and deal every trigger once on each planet, independent of loot RNG.
    const uint32 Salt=0x9c4895u+uint32(K.Op)*0x94d049bbu;
    const int Sector=(R.Leg-1)/4;
    const int Side=Slot^int(VMVisit::Draw(R,Salt+Sector)&1);
    const uint32 Roll=VMVisit::Draw(R,Salt+11+Side);
    const int Group=2*((Roll%3+Sector*(1+((Roll>>4)&1)))%3)+Side;
    // The expedition seed stays fixed across pushes. Each three-world cycle
    // deals the entire library. On the second pass prefer missed rewards.
    const uint32 Deck=VMVisit::Draw(R,Salt+37+Group) ^ VMVisit::Draw(R,Salt+77+Group);
    const uint32 Order=uint32(R.Seed)*0x45d9f3bu ^ (Salt+uint32(Group)*0x7feb352du);
    const int Start=R.World<3?(Order%3+R.World*(1+((Order>>5)&1)))%3:Deck%3;
    for(int I=0;I<3;++I)
    {
        const int Id=Group*3+(Start+I)%3;
        if(!(K.EchoBank&(1<<Id))) return Id;
    }
    return Group*3+Start;
}

FString Task(const FVMRun& R,int Id)
{
    if(!IsId(Id)) return {};
    constexpr const TCHAR* Single[]={TEXT("Dash 3 times"),TEXT("Land 4 weak hits"),TEXT("Land 3 melee hits"),
        TEXT("Reload from empty"),TEXT("Use ordnance"),TEXT("Use your active ability")};
    constexpr const TCHAR* First[]={TEXT("Dash"),TEXT("Land a weak hit"),TEXT("Hit with melee"),
        TEXT("Reload from empty"),TEXT("Use ordnance"),TEXT("Use your active")};
    constexpr const TCHAR* End[]={TEXT("dash"),TEXT("land a weak hit"),TEXT("hit with melee")};
    const auto T=Trial(R,Id);
    if(!T.Combo()) return Single[T.First];
    return FString::Printf(TEXT("%s, then %s within 6s"),First[T.First],End[T.Second]);
}

FString Tracker(const FVMRun& R,const FVMKit& K)
{
    if(!IsId(K.EchoTrial)) return {};
    const auto T=Trial(R,K.EchoTrial);
    if(K.EchoProgress>=T.Target) return TEXT("Trial met   /   Clear the room to claim");
    if(T.Combo() && K.EchoProgress && K.EchoSeconds>0)
    {
        constexpr const TCHAR* End[]={TEXT("Dash"),TEXT("Land a weak hit"),TEXT("Hit with melee")};
        return FString::Printf(TEXT("%s   /   %ds left"),End[T.Second],K.EchoSeconds);
    }
    const FString Goal=Task(R,K.EchoTrial);
    if(T.Combo() || T.Target==1) return Goal;
    return FString::Printf(TEXT("%s   /   %d of %d"),*Goal,K.EchoProgress,T.Target);
}

void Accept(AVMPilot& P,int Id)
{
    if(!P.State || !P.HasAuthority() || !IsId(Id) || P.Kit.HP<=0) return;
    auto& S=*P.State;
    auto& K=P.Kit;
    if(!Site(S.Run) || !P.Near(1) || K.EchoTrial!=INDEX_NONE ||
       (Id!=Offer(S.Run,K,0) && Id!=Offer(S.Run,K,1))) return;
    K.EchoTrial=Id;
    K.EchoProgress=0;
    K.EchoUntil=0;
    K.EchoSeconds=0;
    P.ForceNetUpdate();
    P.Show(VM::None);
    P.Tell(FString(TEXT("Next room   /   "))+Task(S.Run,Id),13);
    Flash(P,Id,S.Level.Stations[1]+FVector(0,0,152));
    S.Save(true);
}

void Event(AVMPilot& P,int Group)
{
    auto& K=P.Kit;
    if(!IsId(K.EchoTrial) || !P.HasAuthority() || !P.State || K.HP<=0) return;
    const auto& R=P.State->Run;
    if(R.Stage!=VM::Fight || !R.Hold() || R.WaveBand==0 || R.Countdown>0) return;
    if(!Advance(K,Trial(R,K.EchoTrial),Group,P.State->RunClock)) return;
    P.ForceNetUpdate();
    P.Tell(TEXT("Trial met   /   Finish the room to claim"),13);
    Flash(P,K.EchoTrial,P.GetActorLocation());
}

bool Settle(AVMPilot& P)
{
    auto& K=P.Kit;
    const int Id=K.EchoTrial;
    if(!P.State || !P.HasAuthority() || !IsId(Id)) return false;
    const auto& R=P.State->Run;
    if(R.Stage!=VM::Reward || !R.Hold()) return false;
    const auto Result=Resolve(K,K.EchoProgress>=Trial(R,Id).Target);
    const TCHAR* Status=Result==EResult::Missed?TEXT("Trial missed"):
        Result==EResult::Repeat?TEXT("+2 Insight"):Result==EResult::Equipped?TEXT("Echo equipped"):TEXT("Echo stored in Inventory");
    P.Tell(FString::Printf(TEXT("%s   /   %s"),Status,VMEchoPower::Info(Id).Name),Result==EResult::Missed?6:13);
    if(Result!=EResult::Missed) Flash(P,Id,P.GetActorLocation());
    P.ForceNetUpdate();
    return true;
}

void Toggle(AVMPilot& P,int Code)
{
    if(!P.State || !P.HasAuthority() || P.Kit.HP<=0 || Code<0 || Code>=64) return;
    auto& K=P.Kit;
    const int Id=Code&31;
    if(!IsId(Id)) return;
    const int Bit=1<<Id;
    if(!(K.EchoBank&Bit) || bool(K.Echoes&Bit)!=bool(Code&32)) return;
    if(P.State->Run.Stage!=VM::Gate){P.Tell(TEXT("Swap Echoes at a cleared gate"),6);return;}
    if(!(Code&32) && Full(K)){P.Tell(TEXT("Unequip one Echo first"),6);return;}
    K.Echoes^=Bit;
    P.ForceNetUpdate();
    P.Tell(FString(K.Echoes&Bit?TEXT("Equipped   /   "):TEXT("Stored   /   "))+VMEchoPower::Info(Id).Name,13);
    P.State->Save(true);
}

int Item(const FVMKit& K,int Index)
{
    for(int I=0;I<VMEchoPower::Count;++I) if((K.EchoBank&(1<<I)) && Index--==0) return I;
    return INDEX_NONE;
}

bool Valid(const FVMKit& K)
{
    // The only restorable states are at a cleared gate or the very start of
    // combat. A saved trial never carries earned progress into a fresh room.
    return !(K.EchoBank&~All) && !(K.Echoes&~K.EchoBank) && FMath::CountBits(uint64(K.Echoes))<=3 &&
        (K.EchoTrial==INDEX_NONE || IsId(K.EchoTrial)) && K.EchoProgress==0 && K.EchoUntil==0 && !K.EchoSeconds;
}

#if !UE_BUILD_SHIPPING
bool Test(AVMPilot& P)
{
    if(!P.State || !P.State->Test || P.GetNetMode()!=NM_Standalone) return false;
    for(int Seed=100000;Seed<101000;++Seed)
    {
        FVMRun R;
        R.Seed=Seed;
        FVMKit K;
        K.Op=Seed%UE_ARRAY_COUNT(VM::Ops);
        int Seen=0;
        for(R.World=0;R.World<6;++R.World)
        {
            int Groups=0;
            for(R.Leg=1;R.Leg<=9;R.Leg+=4)
            {
                R.Stage=VM::Gate;
                const int A=Offer(R,K,0),B=Offer(R,K,1);
                if(!IsId(A) || !IsId(B) || Trial(R,A).Combo()==Trial(R,B).Combo()) return false;
                Seen|=(1<<A)|(1<<B);
                Groups|=(1<<(A/3))|(1<<(B/3));
                const int Id=(Seed+R.Leg+R.World)%3?A:B;
                K.EchoTrial=Id;
                const auto Goal=Task(R,Id);
                if(Offer(R,K,0)!=A || Offer(R,K,1)!=B || !Valid(K)) return false;
                R.Stage=VM::Fight; ++R.Leg; R.Route=2;
                if(Site(R) || Offer(R,K,0)!=INDEX_NONE || Task(R,Id)!=Goal) return false;
                const auto T=Trial(R,Id);
                if(T.Combo())
                {
                    if(T.First==T.Second || Advance(K,T,T.Second,0) || Advance(K,T,T.First,1) ||
                        Advance(K,T,T.Second,7.01f) || K.EchoProgress || Advance(K,T,T.First,8) ||
                        K.EchoSeconds!=6 || !Advance(K,T,T.Second,13.99f) || K.EchoSeconds || Advance(K,T,T.Second,15)) return false;
                }
                else for(int I=1;I<=T.Target;++I) if(Advance(K,T,T.First,I)!=(I==T.Target)) return false;
                const int Before=K.Insights;
                const bool Repeat=(K.EchoBank&(1<<Id))!=0;
                const auto Expected=Repeat?EResult::Repeat:Full(K)?EResult::Stored:EResult::Equipped;
                if(Resolve(K,true)!=Expected || !Valid(K) || K.Insights!=Before+2*int(Repeat)) return false;
                --R.Leg;
            }
            if(Groups!=63 || (R.World==2 && Seen!=All)) return false;
        }
    }
    FVMKit K;
    K.EchoTrial=9;
    if(Resolve(K,false)!=EResult::Missed || K.EchoBank || K.EchoTrial!=-1) return false;
    K.EchoBank=K.Echoes=15;
    if(Valid(K) || Item(K,3)!=3 || Item(K,4)!=INDEX_NONE) return false;
    K.Echoes=16;
    if(Valid(K)) return false;
    K.Echoes=0; K.EchoBank=1<<18;
    if(Valid(K)) return false;
    using namespace VMEchoLayout;
    return Hit({60,201})==0 && Hit({920,600})==1 && Hit({59,710})==2 &&
        Hit({1300,713})==3 && Hit({720,520})==-1 && Action({1200,646},1440);
}
#endif
}
