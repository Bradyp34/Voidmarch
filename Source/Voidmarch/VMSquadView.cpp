#include "VMSquadView.h"
#include "VMConversion.h"
#include "VMGame.h"
#include "VMEvolutionPanel.h"
#include "VMTactics.h"
#include "VMTalents.h"
#include "VMTraits.h"
#include "GameFramework/PlayerState.h"

namespace VMSquadView
{
namespace
{
// PlayerState replicates the session ID. Never display a saved profile
// identifier or the machine name Unreal may use as a LAN player name.
bool Before(const AVMPilot& A,const AVMPilot& B)
{
    const auto* Left=A.GetPlayerState();
    const auto* Right=B.GetPlayerState();
    const int L=Left?Left->GetPlayerId():MAX_int32;
    const int R=Right?Right->GetPlayerId():MAX_int32;
    return L==R?A.GetUniqueID()<B.GetUniqueID():L<R;
}
}

TArray<AVMPilot*> Roster(const AVMPilot& Viewer)
{
    if(!Viewer.State) return {};
    auto Crew=Viewer.State->Team();
    Crew.Sort([&Viewer](const AVMPilot& A,const AVMPilot& B)
    {
        if(&A==&Viewer || &B==&Viewer) return &A==&Viewer && &B!=&Viewer;
        return Before(A,B);
    });
    if(Crew.Num()>4) Crew.SetNum(4);
    return Crew;
}

int Number(const TArray<AVMPilot*>& Crew,const AVMPilot& Member)
{
    int Seat=1;
    for(const auto* Other:Crew) if(Before(*Other,Member)) ++Seat;
    return Seat;
}

FLoadout Inspect(const FVMKit& K,const TCHAR* StockAction)
{
    // Read the selected pawn's replicated kit, including in-progress
    // upgrades that have not yet made it to a checkpoint.
    FLoadout Out;
    const auto& Op=VM::Ops[K.Op];
    const FString GunStats=!K.GunRoll.Level && K.Tier>0?
        FString::Printf(TEXT("Lv %d"),K.Tier):K.GunRoll.Summary();
    Out.Slots[VMArmory::Gun]={FString(VM::Prefix[K.Mod])+K.Arm().Name,
        K.Conversion?FString(VMConversion::Name(K.Conversion))+TEXT("   /   ")+GunStats:GunStats};
    Out.Slots[VMArmory::Blade]={VM::Blades[K.Blade],K.BladeRoll.Summary()};
    Out.Slots[VMArmory::Ordnance]={VM::Powers[K.Power],K.PowerRoll.Summary()};
    Out.Slots[VMArmory::Active]={K.Alt?VMTactics::Name(K.Op):Op.Skill,
        K.Alt?VMTactics::Description(K.Op):StockAction};
    auto& Passive=Out.Slots[VMArmory::Passive];
    const FString Full=K.Trait?VMTraits::Description(K.Op):VM::Traits[K.Op];
    Full.Split(TEXT("/"),&Passive.Name,&Passive.Detail);
    Passive.Name.TrimEndInline();
    Passive.Detail.TrimStartInline();
    Out.Augment=K.Perk<0?TEXT("None equipped"):VM::Augments[K.Perk];
    Out.Path=K.Path<0?FString(TEXT("No specialization")):
        FString::Printf(TEXT("%s    Rank %d"),VMTalents::Name(K.Op,K.Path),K.Rank);
    Out.PathEffect=VMEvolutionPanel::Passive(K,K.Path,K.Rank);
    if(const int Choice=VMEvolution::Choice(K)) Out.Evolution=&VMEvolution::Info(VMFollow::IdFor(K),Choice,K.Rank);
    const float Multipliers[]={K.Damage,K.Cycle,K.Mag,K.Handling,K.Loading,K.Payload};
    static_assert(UE_ARRAY_COUNT(Out.Bonus)==UE_ARRAY_COUNT(Multipliers));
    for(int I=0;I<int(UE_ARRAY_COUNT(Multipliers));++I)
        Out.Bonus[I]=FMath::RoundToInt(100.f*(Multipliers[I]-1.f));
    return Out;
}

#if !UE_BUILD_SHIPPING
bool Test(const AVMPilot& Viewer)
{
    const auto Crew=Roster(Viewer);
    if(Crew.IsEmpty() || Crew[0]!=&Viewer) return false;
    int Seats=0;
    for(const auto* Pilot:Crew)
    {
        Seats|=1<<(Number(Crew,*Pilot)-1);
        const auto& K=Pilot->Kit;
        const auto View=Inspect(K,TEXT("Stock"));
        if(!View.Slots[VMArmory::Gun].Name.EndsWith(K.Arm().Name) ||
           View.Slots[VMArmory::Blade].Name!=VM::Blades[K.Blade] ||
           View.Slots[VMArmory::Ordnance].Name!=VM::Powers[K.Power]) return false;
    }
    if(Seats!=(1<<Crew.Num())-1) return false;
    FVMKit Kit;
    Kit.Op=3; Kit.Alt=Kit.Trait=1; Kit.Path=1; Kit.Rank=2; Kit.Perk=2;
    Kit.Mod=3; Kit.Tier=4; Kit.Damage=1.24f; Kit.Payload=1.5f;
    FRandomStream Rolls(47);
    Kit.GunRoll=FVMRoll::Make(Rolls,VMGear::Firearm,Kit.Gun,Kit.Tier);
    Kit.BladeRoll=FVMRoll::Make(Rolls,VMGear::Melee,Kit.Blade,2);
    Kit.PowerRoll=FVMRoll::Make(Rolls,VMGear::Ordnance,Kit.Power,3);
    const auto View=Inspect(Kit,TEXT("Stock"));
    if(View.Evolution) return false;
    for(int Id=0;Id<VMFollow::Count;++Id)
    for(int Branch:{1,2})
    for(int Rank:{2,3})
    {
        FVMKit Evolved;
        Evolved.Op=Id/2;
        Evolved.Path=Id%2;
        Evolved.Rank=Rank;
        Evolved.Evolution=Branch;
        const auto Summary=Inspect(Evolved,TEXT("Stock"));
        const auto& Expected=VMEvolution::Info(Id,Branch,Rank);
        if(!Summary.Evolution || FCString::Strcmp(Summary.Evolution->Name,Expected.Name) ||
            FCString::Strcmp(Summary.Evolution->Effect,Expected.Effect) ||
            Summary.PathEffect!=VMTalents::Benefit(Evolved.Op,Evolved.Path,Rank)) return false;
    }
    return View.Slots[VMArmory::Gun].Name.StartsWith(VM::Prefix[3]) &&
        View.Slots[VMArmory::Gun].Detail==Kit.GunRoll.Summary() &&
        View.Slots[VMArmory::Blade].Detail==Kit.BladeRoll.Summary() &&
        View.Slots[VMArmory::Ordnance].Detail==Kit.PowerRoll.Summary() &&
        View.Slots[VMArmory::Active].Name==VMTactics::Name(3) &&
        View.Slots[VMArmory::Passive].Name==TEXT("Kiln") &&
        View.Path.StartsWith(VMTalents::Name(3,1)) && View.PathEffect==VMTalents::Benefit(3,1,2) &&
        View.Augment==VM::Augments[2] && View.Bonus[0]==24 && View.Bonus[5]==50;
}
#endif
}
