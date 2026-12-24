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
    {0,4,FirstBlade,TEXT("Secret   /   6 melee kills on one planet.")},
    {0,6,Duel,TEXT("Secret   /   10 melee kills on one planet, ending on a boss.")},
    {0,9,Eye,TEXT("Secret   /   12 weak kills on a planet. Finish a Hard boss with one.")},
    {0,10,Airborne,TEXT("Secret   /   4 airborne weak kills on one planet.")},
    {0,11,Bastion,TEXT("Secret   /   40 kills, no downs. Beat the final Hard boss on Mars or later.")},
    {1,20,Duel,TEXT("Secret   /   10 melee kills on one planet, ending on a boss.")},
    {1,21,Sharpshooter,TEXT("Secret   /   120 weak hits and 20 weak kills on one planet.")},
    {2,2,Duel,TEXT("Secret   /   10 melee kills on one planet, ending on a boss.")},
    {2,10,NoDowns,TEXT("Secret   /   30 kills and no downs through the final boss.")},
    {2,12,Heat,TEXT("Secret   /   15 heat kills on one planet, ending on a boss.")},
    {3,3,Heat,TEXT("Secret   /   15 heat kills on one planet, ending on a boss.")}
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
enum class EGoal { Any, Blade, Weak, Flame, Ice, Shock, Toxic, Rift, Air, Hurt, Full };
struct FChallenge { EGoal Active; int Need; EGoal Passive; int Target; };
constexpr FChallenge Feats[]={
    {EGoal::Any,10,EGoal::Blade,12},   // Vanguard
    {EGoal::Full,7,EGoal::Toxic,20},   // Mender
    {EGoal::Weak,6,EGoal::Air,12},     // Strider
    {EGoal::Flame,9,EGoal::Hurt,12},   // Pyre
    {EGoal::Rift,8,EGoal::Weak,24},    // Catalyst
    {EGoal::Blade,5,EGoal::Full,24},   // Aegis
    {EGoal::Shock,8,EGoal::Blade,14},  // Sentinel
    {EGoal::Ice,8,EGoal::Weak,28},     // Rime
    {EGoal::Blade,6,EGoal::Rift,22},   // Vesper
    {EGoal::Air,5,EGoal::Shock,22},    // Vector
    {EGoal::Toxic,8,EGoal::Full,26},   // Warden
    {EGoal::Weak,8,EGoal::Air,14},     // Harrier
    {EGoal::Ice,9,EGoal::Blade,10},    // Relay
    {EGoal::Any,12,EGoal::Hurt,14}     // Bastion
};
static_assert(UE_ARRAY_COUNT(Feats)==UE_ARRAY_COUNT(VM::Ops));
const TCHAR* Objective(EGoal Goal)
{
    constexpr const TCHAR* Labels[]={TEXT("kills"),TEXT("melee kills"),TEXT("weak kills"),TEXT("heat kills"),
        TEXT("cryo kills"),TEXT("shock kills"),TEXT("toxic kills"),TEXT("void kills"),TEXT("airborne kills"),
        TEXT("kills below half HP"),TEXT("kills at full HP")};
    return Labels[int(Goal)];
}
bool Matches(EGoal Goal,const AVMPilot& P,int Element,bool Weak,bool Blade,bool Air)
{
    switch(Goal)
    {
    case EGoal::Blade:return Blade;
    case EGoal::Weak:return Weak;
    case EGoal::Flame:return Element==VM::Heat;
    case EGoal::Ice:return Element==VM::Cold;
    case EGoal::Shock:return Element==VM::Shock;
    case EGoal::Toxic:return Element==VM::Toxic;
    case EGoal::Rift:return Element==VM::Void;
    case EGoal::Air:return Air;
    case EGoal::Hurt:return P.Kit.HP<P.Kit.MaxHP()*.5f;
    case EGoal::Full:return P.Kit.HP>=P.Kit.MaxHP()-.01f;
    default:return true;
    }
}
void Grant(AVMPilot& P,bool SaveNow=true)
{
    auto& A=P.Progress();
    const int32 Before=A.Unlocked;
    Recruit(A);
    const int Added=A.Unlocked&~Before;
    if(Added)
    {
        const FString Message=FMath::CountBits(uint64(Added))>1?TEXT("New operators   /   Visit the roster"):
            FString::Printf(TEXT("New operator   /   %s"),VM::Ops[FMath::CountTrailingZeros(uint32(Added))].Name);
        P.Tell(Message,7);
    }
    else P.Tell(TEXT("Secret challenge complete   /   Visit your Archive"),7);
    P.State->ForceNetUpdate();
    if(SaveNow) P.State->Save(false);
}
}

FString Feat(int Op,bool Passive)
{
    const auto& F=Feats[Op];
    return Passive?FString::Printf(TEXT("%d %s  /  Clear final boss with no downs"),F.Target,Objective(F.Passive)):
        FString::Printf(TEXT("%d %s within 6s of %s  /  Beat a Hard boss"),F.Need,Objective(F.Active),VM::Ops[Op].Skill);
}
FString Counter(const FVMKit& K,bool Passive)
{
    const auto& F=Feats[K.Op];
    return FString::Printf(TEXT("%d/%d %s"),Passive?K.TraitFeats:K.SkillFeats,Passive?F.Target:F.Need,
        Objective(Passive?F.Passive:F.Active));
}
void OnCast(AVMPilot& P)
{
    if(P.HasAuthority() && P.State && P.State->Run.Stage==VM::Fight && !P.Kit.Alt)
        P.FeatTime=6.f;
}

FString Proof(const FVMRun& R,int Book,int Slot)
{
    const auto* G=Gate(Book,Slot);
    if(!G || !R.HasUnlock(Book,Slot)) return {};
    if(R.LegacySecrets&G->Bit)
    {
        const TCHAR* Old=G->Bit==FirstBlade?TEXT("Melee finisher"):G->Bit==Airborne?TEXT("Airborne kill"):
            G->Bit==Eye?TEXT("Boss weak-point finisher"):G->Bit==Duel?TEXT("Melee boss finisher"):
            G->Bit==Heat?TEXT("Heat boss finisher"):G->Bit==Sharpshooter?TEXT("50 weak hits on one planet"):
            G->Bit==NoDowns?TEXT("Final boss with no downs"):TEXT("Final boss with no downs under earlier rules");
        return FString(TEXT("Legacy challenge   /   "))+Old;
    }
    FString Hint=G->Hint;
    Hint.RemoveFromStart(TEXT("Secret   /   "));
    return FString(TEXT("Completed   /   "))+Hint;
}

int32 FindCount(){return int32(VMSurge::Count)+UE_ARRAY_COUNT(VM::Artifacts)+UpgradeCount;}

bool Valid(const FVMRun& R)
{
    return !(R.TraitMastery&~16383) && !(R.LegacySecrets&~SecretMask) && !(R.SeenConversions&~14) && !(R.Secrets&~SecretMask) && !(R.SeenSurges>>VMSurge::Count) &&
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
    if(!R.PersonalChallenges)
    {
        R.LegacySecrets=R.Secrets;
        R.Mastery=R.Tactics;
        R.TraitMastery=R.Passives;
        R.PersonalChallenges=true;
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
    if(!P.HasAuthority() || !P.State || P.State->Run.Stage!=VM::Fight) return;
    auto& A=P.Progress();
    if(!(A.Secrets&Sharpshooter) && P.Kit.WeakHits>=120 && P.Kit.PrecisionKills>=20)
    {
        A.Secrets|=Sharpshooter;
        Grant(P);
    }
}
void OnKill(AVMPilot& P,bool Boss,int Element,bool Critical)
{
    if(!P.HasAuthority() || !P.State || P.State->Run.Stage!=VM::Fight || P.Kit.HP<=0) return;
    auto& K=P.Kit;
    auto& A=P.Progress();
    const auto& Run=P.State->Run;
    const int32 Before=A.Secrets;
    const bool Blade=P.IsMelee && !P.Proc;
    const bool Air=P.GetCharacterMovement()->IsFalling();
    if(Blade && ++K.BladeKills>=6) A.Secrets|=FirstBlade;
    if(Blade && Boss && K.BladeKills>=10) A.Secrets|=Duel;
    if(Critical)
    {
        ++K.PrecisionKills;
        if(Air && ++K.AirCritKills>=4) A.Secrets|=Airborne;
        if(Boss && VMPressure::Hard(Run) && K.PrecisionKills>=12) A.Secrets|=Eye;
        if(K.WeakHits>=120 && K.PrecisionKills>=20) A.Secrets|=Sharpshooter;
    }
    if(Element==VM::Heat && ++K.HeatKills>=15 && Boss) A.Secrets|=Heat;
    const auto& F=Feats[K.Op];
    if(P.FeatTime>0 && K.SkillFeats<F.Need && Matches(F.Active,P,Element,Critical,Blade,Air)) ++K.SkillFeats;
    if(K.TraitFeats<F.Target && Matches(F.Passive,P,Element,Critical,Blade,Air)) ++K.TraitFeats;
    if(Before!=A.Secrets) Grant(P);
}
void OnClear(AVMState& S)
{
    if(!S.HasAuthority() || !S.Run.Boss()) return;
    const auto& R=S.Run;
    bool Changed=false;
    for(auto* P:S.Team())
    {
        const auto& K=P->Kit;
        if(K.HP<=0) continue;
        auto& A=P->Progress();
        const int Before=A.Secrets,Bit=1<<K.Op;
        const int Active=A.Mastery,Passive=A.TraitMastery;
        const auto& F=Feats[K.Op];
        if(R.FinalBoss() && !K.Downs)
        {
            if(K.Frags>=30) A.Secrets|=NoDowns;
            if(R.World>=2 && VMPressure::Hard(R) && K.Frags>=40) A.Secrets|=Bastion;
            if(K.TraitFeats>=F.Target) A.TraitMastery|=Bit;
        }
        if(VMPressure::Hard(R) && K.SkillFeats>=F.Need) A.Mastery|=Bit;
        if(Before!=A.Secrets) Grant(*P,false);
        Changed|=Before!=A.Secrets || Active!=A.Mastery || Passive!=A.TraitMastery;
    }
    // Bank personal proofs before anyone can leave at the reward screen.
    // Sync all pilots once and keep the previous playable checkpoint.
    if(Changed) S.Save(false);
}
void Equip(AVMPilot& P,int Choice)
{
    if(!P.HasAuthority() || !P.State || P.State->Run.Stage!=VM::Base || Choice<0 || Choice>3) return;
    auto& R=P.Progress();
    const int Bit=1<<P.Kit.Op;
    const bool Passive=Choice>=2;
    const int Variant=Choice%2,Cost=Passive?PassiveCost:TacticalCost;
    int32& Owned=Passive?R.Passives:R.Tactics;
    if(Variant && !(Owned&Bit))
    {
        if(!((Passive?R.TraitMastery:R.Mastery)&Bit)){P.Tell(Feat(P.Kit.Op,Passive),6);return;}
        if(R.Points<Cost){P.Tell(FString::Printf(TEXT("Requires %d Archive points"),Cost),6);return;}
        R.Points-=Cost;
        Owned|=Bit;
    }
    if(Passive) P.Kit.Trait=Variant;
    else P.Kit.Alt=Variant;
    P.State->Save(false);
    P.State->ForceNetUpdate();
    P.ForceNetUpdate();
    if(Passive) P.Tell(Variant?VMTraits::Description(P.Kit.Op):VM::Traits[P.Kit.Op],7);
    else P.Tell(Variant?VMTactics::Name(P.Kit.Op):VM::Ops[P.Kit.Op].Skill,7);
}
}
