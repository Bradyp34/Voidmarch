#include "VMArchive.h"
#include "VMEchoPower.h"
#include "VMGame.h"
#include "VMPressure.h"
#include "VMTactics.h"
#include "VMTraits.h"
#include "VMSurge.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace VMArchive
{
namespace
{
enum ESecret { Duel=1, Eye=2, NoDowns=4, Heat=8, Sharpshooter=16, FirstBlade=32, Airborne=64, Bastion=128 };
struct FGate {int Book,Slot,Bit; const TCHAR* Hint;};
constexpr FGate Secrets[]={
    {0,4,FirstBlade,TEXT("Secret   /   Finish any enemy with a melee strike.")},
    {0,6,Duel,TEXT("Secret   /   Defeat a boss with a melee strike.")},
    {0,9,Eye,TEXT("Secret   /   Defeat a boss with a weak spot hit.")},
    {0,10,Airborne,TEXT("Secret   /   Defeat an enemy while airborne.")},
    {0,11,Bastion,TEXT("Secret   /   Clear the last boss on Hard, Mars or beyond.")},
    {1,20,Duel,TEXT("Secret   /   A blade must end a boss.")},
    {1,21,Sharpshooter,TEXT("Secret   /   Land 50 weak hits on one planet.")},
    {2,2,Duel,TEXT("Secret   /   A blade must end a boss.")},
    {2,10,NoDowns,TEXT("Secret   /   Face a final boss without falling.")},
    {2,12,Heat,TEXT("Secret   /   Let fire finish a boss.")},
    {3,3,Heat,TEXT("Secret   /   Let fire finish a boss.")}
};
const FGate* Gate(int Book,int Slot)
{
    for(const auto& G:Secrets) if(G.Book==Book && G.Slot==Slot) return &G;
    return nullptr;
}

void Recruit(FVMRun& R)
{
    for(const auto& G:Secrets)
        if(!G.Book && (R.Secrets&G.Bit)) R.Unlocked|=1<<(2+G.Slot);
}
void Grant(AVMState& S)
{
    auto& R=S.Run;
    const int32 Before=R.Unlocked;
    Recruit(R);
    if(Before==R.Unlocked) return;
    const int32 Added=R.Unlocked&~Before;
    const FString Text=FMath::CountBits(uint64(Added))>1?TEXT("New operators recruited   /   Visit the roster"):
        FString::Printf(TEXT("New operator   /   %s"),VM::Ops[FMath::CountTrailingZeros(uint32(Added))].Name);
    for(auto* Member:S.Team()) Member->Tell(Text,7);
    S.ForceNetUpdate();
    // Retain the previous safe room boundary even if the player falls
    // immediately after the challenge or returns to base mid-fight.
    S.Save(false);
}
}

int32 FindCount(){return int32(VMSurge::Count)+UE_ARRAY_COUNT(VM::Artifacts)+UpgradeCount;}

bool Valid(const FVMRun& R)
{
    return !(R.SeenConversions&~14) && !(R.Secrets&~SecretMask) && !(R.SeenSurges>>VMSurge::Count) &&
        !(R.SeenEchoes>>VMEchoPower::Count) && !(R.SeenRelics>>UE_ARRAY_COUNT(VM::Artifacts)) && !(R.SeenUpgrades>>UpgradeCount) &&
        !(R.SeenPowers>>UE_ARRAY_COUNT(VM::Powers)) && !(R.SeenAugments>>UE_ARRAY_COUNT(VM::Augments));
}

bool ChallengeOnly(int32 Slot){return Gate(0,Slot)!=nullptr;}

void Restore(FVMRun& R)
{
    // Previously pilots still had to pay for a completed challenge. Honor
    // old proofs, including a no-downs finish before the Hard rule existed.
    if(!R.ChallengeRoster)
    {
        if(R.Secrets&NoDowns) R.Secrets|=Bastion;
        R.ChallengeRoster=true;
    }
    Recruit(R);
}

bool Observe(FVMRun& R,const FVMKit& K)
{
    // Only call on committed host equipment. Previews are copies that can
    // contain hypothetical swaps or a full set of hypothetical upgrades.
    bool Changed=false;
    auto Add=[&](int32& Known,int32 Fresh)
    {
        Changed|=(Fresh&~Known)!=0;
        Known|=Fresh;
    };
    Add(R.SeenSurges,K.Surges);
    Add(R.SeenRelics,K.Relics);
    Add(R.SeenEchoes,K.EchoBank);
    Add(R.SeenUpgrades,K.FoundUpgrades);
    if(K.PowerRoll.Level>0) Add(R.SeenPowers,1<<K.Power);
    // Each permanent starting bonus is revealed by its expedition counterpart.
    if(K.Earned>=45) Add(R.SeenAugments,1);
    if(K.FoundUpgrades&(1<<4)) Add(R.SeenAugments,2);
    if(K.FoundUpgrades&1) Add(R.SeenAugments,4);
    if(K.FoundUpgrades&(1<<5)) Add(R.SeenAugments,8);
    return Changed;
}

bool MayDrop(const FVMRun& R,int32 Book,int32 Id)
{
    // Item indices here refer to the actual equipment arrays. Only secret
    // items stay out of the run pool. Permanent access belongs to the Armory.
    if(Id<0) return false;
    if(Book==1)
    {
        if(Id>=int32(UE_ARRAY_COUNT(VM::Guns))) return false;
        if(Id<4) return true;
        return !Gate(1,Id-2) || R.GunAllowed(Id);
    }
    if(Book==2)
    {
        if(Id>=int32(UE_ARRAY_COUNT(VM::Powers))) return false;
        if(Id==0 || Id==7) return true;
        const FGate* G=Gate(2,Id<7?Id+2:Id+1);
        return !G || (R.PowerMask&(1<<Id)) || (R.Secrets&G->Bit);
    }
    if(Book==3 && Id<int32(UE_ARRAY_COUNT(VM::Blades)))
        return Id<2 || !Gate(2,Id-2) || (R.BladeMask&(1<<Id));
    return false;
}
bool Hidden(const FVMRun& R,int Book,int Slot)
{
    if(Book==5)
    {
        if(Slot<0 || Slot>=FindCount()) return true;
        if(Slot<VMSurge::Count) return !(R.SeenSurges&(1<<Slot));
        Slot-=VMSurge::Count;
        if(Slot<int32(UE_ARRAY_COUNT(VM::Artifacts))) return !(R.SeenRelics&(1<<Slot));
        return !(R.SeenUpgrades&(1<<(Slot-UE_ARRAY_COUNT(VM::Artifacts))));
    }
    if(Book<0 || Book>=5 || Slot<0 || Slot>=VM::ArchiveRows[Book]) return true;
    if(R.HasUnlock(Book,Slot)) return false;
    if(Book==2 && Slot>=3) return !(R.SeenPowers&(1<<VM::PowerIndex(Slot)));
    if(Book==3 && !(R.SeenAugments&(1<<Slot))) return true;
    return Gate(Book,Slot)!=nullptr;
}
FString Requirement(const FVMRun& R,int Book,int I)
{
    if(R.HasUnlock(Book,I)) return {};
    for(const auto& G:Secrets)
        if(Book==G.Book && I==G.Slot && !(R.Secrets&G.Bit)) return G.Hint;
    if(Book==0 && ChallengeOnly(I)) return {};
    if(Book==2 && I>=3 && Hidden(R,Book,I)) return TEXT("Collect in an expedition");
    if(Book==3 && !(R.SeenAugments&(1<<I)))
    {
        constexpr const TCHAR* Clue[]={TEXT("Earn 45 salvage on a planet"),TEXT("Find a damage upgrade"),
            TEXT("Find a magazine upgrade"),TEXT("Find an ordnance upgrade")};
        return Clue[I];
    }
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
    if(!P.HasAuthority() || !P.State || P.State->Run.Stage!=VM::Fight) return;
    auto& R=P.State->Run;
    const int32 Before=R.Secrets;
    if(P.IsMelee && !P.Proc)
    {
        R.Secrets|=FirstBlade;
        if(Boss) R.Secrets|=Duel;
    }
    if(P.GetCharacterMovement()->IsFalling() && P.Kit.HP>0) R.Secrets|=Airborne;
    if(Boss && Critical) R.Secrets|=Eye;
    if(Boss && Element==VM::Heat) R.Secrets|=Heat;
    if(Before!=R.Secrets) Grant(*P.State);
}
void OnClear(AVMState& S)
{
    if(!S.HasAuthority() || !S.Run.Boss()) return;
    auto& R=S.Run;
    for(auto* P:S.Team())
    {
        if(P->Kit.HP<=0) continue;
        if(R.Leg==11 && !P->Kit.Downs)
        {
            R.Secrets|=NoDowns;
            if(R.World>=2 && VMPressure::Hard(R)) R.Secrets|=Bastion;
        }
        if(VMPressure::Hard(R)) R.Mastery|=1<<P->Kit.Op;
    }
    Grant(S);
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
