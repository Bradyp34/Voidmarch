#include "VMEcho.h"
#include "VMVisit.h"
#include "VMTactics.h"
#include "VMEchoLayout.h"

namespace VMEcho
{
namespace
{
constexpr int All=(1<<VMEchoPower::Count)-1;
bool IsId(int Id){return Id>=0 && Id<VMEchoPower::Count;}
bool Full(const FVMKit& K){return FMath::CountBits(uint64(K.Echoes))>=3;}

struct FTrial
{
    int First,Strike,Last,Hits,Seconds;
    bool Combo() const {return Last!=INDEX_NONE;}
    int Target() const {return int(First!=Strike)+Hits+int(Combo());}
    int Next(int Progress) const
    {
        if(!Progress) return First;
        if(Combo() && Progress==Target()-1) return Last;
        return Strike;
    }
};

// Keep the same contract when the route changes and the next objective loads.
FTrial Trial(const FVMRun& R,int Id)
{
    const int Group=Id/3;
    const int Sector=FMath::Clamp((R.Leg-1)/4,0,2);
    const int Rank=Sector+int(R.World>=2)+int(R.World>=4);
    const bool Chain=(Group&1)!=int(VMVisit::Draw(R,0x321c1u+Sector)&1);
    using namespace VMEchoPower;
    // A dash or a cooldown alone can never win a trial. Every trial needs
    // confirmed primary hits. Long cooldowns only appear as the opener.
    if(!Chain && Group==Weak) return {Weak,Weak,INDEX_NONE,8+Rank,11+Rank};
    if(!Chain && Group==Melee) return {Melee,Melee,INDEX_NONE,4+Rank,8+Rank};
    const bool Close=Group==Weak || (Group!=Melee && (VMVisit::Draw(R,0x554132u+Id+Sector*31)&1));
    const int Strike=Close?Melee:Weak;
    if(!Chain) return {Group,Strike,INDEX_NONE,(Close?3:5)+Rank,8+Rank};
    const int Last=Group==Dash?(Close?Weak:Melee):Dash;
    return {Group,Strike,Last,(Close?2:3)+Rank,7+Rank};
}

bool Advance(FVMKit& K,const FTrial& T,int Action,float Clock)
{
    if(K.EchoProgress>=T.Target()) return false;
    if(K.EchoProgress && Clock>=K.EchoUntil)
    {
        K.EchoProgress=K.EchoSeconds=0;
        K.EchoUntil=0;
    }
    if(Action!=T.Next(K.EchoProgress)) return false;
    // Extra actions never extend the deadline. A new attempt is allowed
    // in the same room once the original window expires.
    if(!K.EchoProgress)
    {
        K.EchoUntil=Clock+T.Seconds;
        K.EchoSeconds=T.Seconds;
    }
    if(++K.EchoProgress!=T.Target()) return false;
    K.EchoSeconds=0;
    K.EchoUntil=0;
    return true;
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
    // Two permutations of three. Pair one burst trial with one chain at each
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

FInstructions Instructions(const FVMRun& R,int Id)
{
    FInstructions Out;
    if(!IsId(Id)) return Out;
    const auto T=Trial(R,Id);
    Out.Seconds=T.Seconds;
    // Group consecutive hits from the same sequence the host checks. A trial
    // like eight eye shots starts counting with the first shot, not the second.
    for(int I=0;I<T.Target();++I)
    {
        const int Action=T.Next(I);
        if(!Out.Count || Out.Steps[Out.Count-1].Action!=Action)
        {
            check(Out.Count<3);
            Out.Steps[Out.Count++]={Action,0,I};
        }
        ++Out.Steps[Out.Count-1].Hits;
    }
    return Out;
}

int FInstructions::Current(int Progress) const
{
    for(int I=0;I<Count;++I) if(Progress<Steps[I].Start+Steps[I].Hits) return I;
    return Count;
}

FString FStep::Text(const FVMKit& K) const
{
    using namespace VMEchoPower;
    switch(Action)
    {
    case Dash: return TEXT("Dash while on the ground");
    case Weak: return Hits==1?FString(TEXT("Shoot an enemy in the eye")):
        FString::Printf(TEXT("Land %d shots on enemy eyes"),Hits);
    case Melee: return Hits==1?FString(TEXT("Land a melee hit")):FString::Printf(TEXT("Land %d melee hits"),Hits);
    case Empty: return TEXT("Fire until empty, then finish reloading");
    case Ordnance: return FString(VM::IsGrenade(K.Power)?TEXT("Throw your "):TEXT("Cast "))+VM::Powers[K.Power];
    case Tactical: return FString::Printf(TEXT("Use %s"),K.Alt?VMTactics::Name(K.Op):VM::Ops[K.Op].Skill);
    default: return {};
    }
}

FString FStep::NextMove(const FVMKit& K) const
{
    const int Done=K.EchoProgress-Start;
    if(Done<=0 || Done>=Hits) return Text(K);
    const int Left=Hits-Done;
    if(Action==VMEchoPower::Melee)
        return Left==1?FString(TEXT("Land 1 more melee hit")):FString::Printf(TEXT("Land %d more melee hits"),Left);
    return Left==1?FString(TEXT("Shoot an eye 1 more time")):FString::Printf(TEXT("Shoot eyes %d more times"),Left);
}

FString FStep::Key(const AVMPilot& P) const
{
    constexpr int Keys[]={VM::DashKey,VM::FireKey,VM::MeleeKey,VM::ReloadKey,VM::CastKey,VM::SkillKey};
    if(Action<0 || Action>=int(UE_ARRAY_COUNT(Keys))) return {};
    if(Action==VMEchoPower::Dash && P.PadActive && !P.PadBinds[VM::DashKey].IsValid() &&
       P.Modes.DoubleTapDash && P.PadBinds[VM::CrouchKey].IsValid())
        return P.Button(VM::CrouchKey)+TEXT(" twice");
    return P.Button(Keys[Action]);
}

FString FStep::Prompt(const AVMPilot& P,FString& Button) const
{
    using namespace VMEchoPower;
    Button.Reset();
    if(P.Kit.HP<=0) return P.Kit.EchoProgress?TEXT("Wait for a revive. The timer keeps running."):TEXT("Wait for a revive.");
    FString Move=NextMove(P.Kit);
    const float Hands=FMath::Max3(P.ThrowTime,P.TacticalTime,P.Swing);
    float Wait=0;
    switch(Action)
    {
    case Dash:
        Wait=P.DashCooldown;
        if(Wait<=0 && !P.CanDash()) return TEXT("Land first, then dash.");
        break;
    case Melee: Wait=Hands; break;
    case Ordnance: Wait=FMath::Max(Hands,P.Grenade); break;
    case Tactical: Wait=FMath::Max(Hands,P.Skill); break;
    case Empty:
        if(P.Reload>0 && !P.Kit.Ammo) return TEXT("Finish reloading to start the timer.");
        if(P.Kit.Ammo>0)
        {
            if(P.Reload>0) return TEXT("After reloading, fire until empty.");
            Wait=P.Swing;
            Move=TEXT("Fire until your magazine is empty");
        }
        else
        {
            Wait=Hands;
            Move=TEXT("Reload to start the timer");
        }
        break;
    case Weak:
        if(!P.Kit.Ammo && P.Reload<=0)
        {
            Wait=Hands;
            Move=TEXT("Reload before aiming for the eye");
        }
        else Wait=FMath::Max(P.Swing,P.Reload);
        break;
    }
    if(Wait>0 && Action==Melee)
    {
        const int Left=Hits-FMath::Clamp(P.Kit.EchoProgress-Start,0,Hits);
        return FString::Printf(TEXT("Melee ready in %.1f s    /    %d %s left"),FMath::Max(.1f,Wait),
            Left,Left==1?TEXT("hit"):TEXT("hits"));
    }
    if(Wait>0) return FString::Printf(TEXT("Ready in %.1f s    /    %s"),FMath::Max(.1f,Wait),*Move);
    if(Action==Empty && P.Kit.Ammo>0) Button=P.Button(VM::FireKey);
    else if(Action==Weak && !P.Kit.Ammo) Button=P.Button(VM::ReloadKey);
    else Button=Key(P);
    return Move;
}

FString Tracker(const FVMRun& R,const FVMKit& K)
{
    const auto List=Instructions(R,K.EchoTrial);
    if(!List.Count) return {};
    const int I=List.Current(K.EchoProgress);
    if(I==List.Count) return TEXT("Trial complete. Clear the room to claim your reward.");
    const auto& Step=List.Steps[I];
    return FString::Printf(TEXT("Step %d of %d    %s    %d s %s"),I+1,List.Count,*Step.NextMove(K),
        K.EchoProgress?K.EchoSeconds:List.Seconds,K.EchoProgress?TEXT("left"):TEXT("total"));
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
    P.Tell(FString::Printf(TEXT("When the next fight starts    /    %s"),*Instructions(S.Run,Id).Steps[0].Text(K)),13);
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
    P.Tell(TEXT("Trial complete. Clear the room to claim your reward."),13);
    Flash(P,K.EchoTrial,P.GetActorLocation());
}

bool Settle(AVMPilot& P)
{
    auto& K=P.Kit;
    const int Id=K.EchoTrial;
    if(!P.State || !P.HasAuthority() || !IsId(Id)) return false;
    const auto& R=P.State->Run;
    if(R.Stage!=VM::Reward || !R.Hold()) return false;
    const auto Result=Resolve(K,K.EchoProgress>=Trial(R,Id).Target());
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
    {
        TGuardValue<float> Throw(P.ThrowTime,.54f),Cast(P.TacticalTime,0),Swing(P.Swing,0),Reload(P.Reload,0);
        TGuardValue<int32> Ammo(P.Kit.Ammo,4);
        FString Button;
        const FStep MeleeStep{VMEchoPower::Melee,3,1},ReloadStep{VMEchoPower::Empty,1,0};
        if(MeleeStep.Prompt(P,Button).IsEmpty() || !Button.IsEmpty()) return false;
        P.ThrowTime=0;
        if(MeleeStep.Prompt(P,Button)!=MeleeStep.NextMove(P.Kit) || Button!=P.Button(VM::MeleeKey)) return false;
        ReloadStep.Prompt(P,Button);
        if(Button!=P.Button(VM::FireKey)) return false;
        P.Kit.Ammo=0;
        ReloadStep.Prompt(P,Button);
        if(Button!=P.Button(VM::ReloadKey)) return false;
        P.Reload=.5f;
        if(ReloadStep.Prompt(P,Button).IsEmpty() || !Button.IsEmpty()) return false;
        TGuardValue<float> Down(P.Kit.HP,0);
        TGuardValue<int32> Progress(P.Kit.EchoProgress,0);
        const FStep DashStep{VMEchoPower::Dash,1,3};
        if(!MeleeStep.Prompt(P,Button).Contains(TEXT("revive")) || !Button.IsEmpty()) return false;
        P.Kit.EchoProgress=3;
        if(!DashStep.Prompt(P,Button).Contains(TEXT("timer")) || !Button.IsEmpty()) return false;
    }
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
                const auto Goal=Instructions(R,Id);
                if(Offer(R,K,0)!=A || Offer(R,K,1)!=B || !Valid(K)) return false;
                R.Stage=VM::Fight; ++R.Leg; R.Route=2;
                if(Site(R) || Offer(R,K,0)!=INDEX_NONE) return false;
                const auto T=Trial(R,Id);
                const auto Shown=Instructions(R,Id);
                if(Goal.Count<1 || Goal.Count>3 || Shown.Count!=Goal.Count || Goal.Seconds!=T.Seconds ||
                   Shown.Seconds!=T.Seconds || Shown.Current(T.Target())!=Shown.Count) return false;
                for(int I=0;I<Shown.Count;++I)
                {
                    const auto& Step=Shown.Steps[I];
                    if(Step.Action!=Goal.Steps[I].Action || Step.Hits!=Goal.Steps[I].Hits ||
                       Step.Start!=Goal.Steps[I].Start || Step.Hits<1 || Step.Text(K).IsEmpty() || Step.Key(P).IsEmpty()) return false;
                }
                if(T.Hits<2 || T.Target()<4 || T.Seconds<7 || T.First!=Id/3 ||
                    (T.Strike!=VMEchoPower::Weak && T.Strike!=VMEchoPower::Melee)) return false;
                if(T.Combo() && (T.First==T.Last || T.Strike==T.Last || T.First==T.Strike)) return false;
                const int Wrong=(T.First+1)%6;
                if(Advance(K,T,Wrong,0) || K.EchoProgress || Advance(K,T,T.First,1) ||
                    K.EchoSeconds!=T.Seconds || Advance(K,T,T.First,2) || K.EchoUntil!=1.f+T.Seconds ||
                    Advance(K,T,Wrong,1.f+T.Seconds) || K.EchoProgress || K.EchoSeconds || K.EchoUntil) return false;
                for(int I=0;I<T.Target();++I)
                {
                    const int Action=I==0?T.First:(T.Combo() && I==T.Target()-1)?T.Last:T.Strike;
                    const float Clock=20.f+(T.Seconds-.01f)*I/(T.Target()-1);
                    const int Current=Shown.Current(K.EchoProgress);
                    if(Current>=Shown.Count || Shown.Steps[Current].Action!=Action) return false;
                    if(Advance(K,T,Action,Clock)!=(I==T.Target()-1) || K.EchoProgress!=I+1) return false;
                    if(Tracker(R,K).IsEmpty()) return false;
                }
                if(K.EchoSeconds || K.EchoUntil || Advance(K,T,T.First,50)) return false;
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
