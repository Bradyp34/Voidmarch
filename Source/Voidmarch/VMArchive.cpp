#include "VMArchive.h"
#include "VMGame.h"
#include "VMPressure.h"
#include "VMTactics.h"
#include "VMTraits.h"

namespace VMArchive
{
namespace
{
enum ESecret { Duel=1, Eye=2, NoDowns=4, Heat=8, Sharpshooter=16 };
struct FGate {int Book,Slot,Bit; const TCHAR* Hint;};
constexpr FGate Secrets[]={
    {0,6,Duel,TEXT("Secret   /   A blade must end a boss.")},
    {0,9,Eye,TEXT("Secret   /   Find a boss's weak spot at the end.")},
    {0,11,NoDowns,TEXT("Secret   /   Face a final boss without falling.")},
    {1,20,Duel,TEXT("Secret   /   A blade must end a boss.")},
    {1,21,Sharpshooter,TEXT("Secret   /   Land 50 weak hits on one planet.")},
    {2,2,Duel,TEXT("Secret   /   A blade must end a boss.")},
    {2,10,NoDowns,TEXT("Secret   /   Face a final boss without falling.")},
    {2,12,Heat,TEXT("Secret   /   Let fire finish a boss.")},
    {3,3,Heat,TEXT("Secret   /   Let fire finish a boss.")}
};
}
bool Hidden(const FVMRun& R,int Book,int Slot)
{
    for(const auto& G:Secrets)
        if(G.Book==Book && G.Slot==Slot) return !R.HasUnlock(Book,Slot);
    return false;
}
FString Requirement(const FVMRun& R,int Book,int I)
{
    if(R.HasUnlock(Book,I)) return {};
    for(const auto& G:Secrets)
        if(Book==G.Book && I==G.Slot && !(R.Secrets&G.Bit)) return G.Hint;
    int Need=1,World=-1;
    switch(Book)
    {
    case 0:
        if(I>=2){Need=2+I*2; World=FMath::Min(4,(I-2)/2);}
        break;
    case 1:
        if(I>=2) {Need=2+I; if(I>=7) World=(I-7)/4;}
        break;
    case 2:
        if(I==2 || I>=5){Need=I+2; if(I>=7) World=(I-7)/2;}
        break;
    case 3:
        Need=3+4*I;
        if(I>0) World=I-1;
        break;
    }
    if(R.Level()<Need) return FString::Printf(TEXT("Requires account level %d"),Need);
    if(World>=0 && !(R.ClearMask&(1<<World)))
        return FString::Printf(TEXT("Clear %s first"),VM::Worlds[World]);
    return {};
}
void OnWeakHit(AVMPilot& P)
{
    if(P.HasAuthority() && P.State && P.Kit.WeakHits>=50) P.State->Run.Secrets|=Sharpshooter;
}
void OnKill(AVMPilot& P,bool Boss,int Element,bool Critical)
{
    if(!P.HasAuthority() || !P.State) return;
    auto& R=P.State->Run;
    if(!Boss) return;
    if(P.IsMelee && !P.Proc) R.Secrets|=Duel;
    if(Critical) R.Secrets|=Eye;
    if(Element==VM::Heat) R.Secrets|=Heat;
}
void OnClear(AVMState& S)
{
    if(!S.HasAuthority() || !S.Run.Boss()) return;
    auto& R=S.Run;
    for(auto* P:S.Team())
    {
        if(P->Kit.HP<=0) continue;
        if(R.Leg==11 && !P->Kit.Downs) R.Secrets|=NoDowns;
        if(VMPressure::Hard(R)) R.Mastery|=1<<P->Kit.Op;
    }
}
void Equip(AVMPilot& P,int Choice)
{
    if(!P.HasAuthority() || !P.State || P.State->Run.Stage!=VM::Base || Choice<0 || Choice>3) return;
    auto& R=P.State->Run;
    const int Bit=1<<P.Kit.Op;
    const bool Passive=Choice>=2;
    const int Variant=Choice%2,Cost=Passive?PassiveCost:TacticalCost;
    int32& Owned=Passive?R.Passives:R.Tactics;
    if(Variant && !(Owned&Bit))
    {
        if(Passive && R.Level()<PassiveLevel){P.Tell(TEXT("Requires account level 4"),6);return;}
        if(!Passive && !(R.Mastery&Bit)){P.Tell(TEXT("Survive a Hard boss with this operator"),6);return;}
        if(!P.IsLocallyControlled()){P.Tell(TEXT("Host purchases squad abilities"),6);return;}
        if(R.Points<Cost){P.Tell(FString::Printf(TEXT("Requires %d Archive points"),Cost),6);return;}
        R.Points-=Cost;
        Owned|=Bit;
    }
    if(Passive) P.Kit.Trait=Variant;
    else P.Kit.Alt=Variant;
    if(P.IsLocallyControlled()) P.State->Save(false);
    P.State->ForceNetUpdate();
    P.ForceNetUpdate();
    if(Passive) P.Tell(Variant?VMTraits::Description(P.Kit.Op):VM::Traits[P.Kit.Op],7);
    else P.Tell(Variant?VMTactics::Name(P.Kit.Op):VM::Ops[P.Kit.Op].Skill,7);
}
}
