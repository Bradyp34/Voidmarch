#include "VMGear.h"
#include "VMGame.h"

namespace VMGear
{
namespace
{
struct FRange {int32 Low,High; const TCHAR* Text;};
constexpr FRange Stats[]={
    {0,0,TEXT("")},{6,18,TEXT("power")},{12,32,TEXT("radius")},
    {8,18,TEXT("root")},{4,9,TEXT("stun")},{8,23,TEXT("recharge")},
    {4,11,TEXT("fire rate")},{10,26,TEXT("stability")},{10,25,TEXT("reload speed")},{12,32,TEXT("magazine")}
};

bool Allowed(ESlot Slot,int32 Id,int32 Stat)
{
    if(Id<0) return false;
    if(Stat==Power) return true;
    if(Slot==Ordnance)
        return Stat==Cooldown || (Id!=7 && (Stat==Radius || (Id!=8 && (Stat==Stun || Stat==Root))));
    if(Stat==Stun || Stat==Root) return true;
    if(Slot==Melee) return Stat==Radius;
    if(Stat==Radius && Id<int(UE_ARRAY_COUNT(VM::Guns)))
        return VM::Guns[Id].Family==3 || VM::Guns[Id].Family==5;
    return Stat>=Speed && Stat<=Capacity;
}
bool CanPair(int A,int B)
{
    return A!=B && !(A==Root && B==Stun) && !(A==Stun && B==Root);
}
FString Explain(int32 Entry)
{
    const int Stat=Entry/100,Value=Entry%100;
    if(Stat<1 || Stat>=int(UE_ARRAY_COUNT(Stats))) return {};
    if(Stat==Root || Stat==Stun)
        return FString::Printf(TEXT("%.1fs %s"),.1*Value,Stats[Stat].Text);
    if(Stat==Cooldown) return FString::Printf(TEXT("-%d%% cooldown"),Value);
    return FString::Printf(TEXT("+%d%% %s"),Value,Stats[Stat].Text);
}
}
}

FVMRoll FVMRoll::Make(FRandomStream& Stream,VMGear::ESlot Slot,int32 Id,int32 NewLevel)
{
    using namespace VMGear;
    FVMRoll R;
    R.Level=FMath::Clamp(NewLevel,1,16);
    auto Draw=[&](int Prev)
    {
        TArray<int32,TInlineAllocator<10>> Pool;
        for(int I=1;I<int(UE_ARRAY_COUNT(VMGear::Stats));++I)
            if(Allowed(Slot,Id,I) && CanPair(Prev,I)) Pool.Add(I);
        if(Pool.IsEmpty()) return 0;
        const int Key=Pool[Stream.RandRange(0,Pool.Num()-1)];
        return 100*Key+Stream.RandRange(VMGear::Stats[Key].Low,VMGear::Stats[Key].High);
    };
    R.First=Draw(0);
    R.Second=Draw(R.First/100);
    return R;
}

// Elite finds keep their two random effects. Map the existing strength of
// each effect into the upper quarter of its own range, including durations.
void FVMRoll::PromoteAffixes()
{
    auto Raise=[](int32 Code)
    {
        const int32 Stat=Code/100;
        if(Stat<=0 || Stat>=int32(UE_ARRAY_COUNT(VMGear::Stats))) return Code;
        const int32 MaxCode=Stat*100+VMGear::Stats[Stat].High;
        return MaxCode-(MaxCode-Code)/4;
    };
    First=Raise(First);
    Second=Raise(Second);
}

bool FVMRoll::Valid(VMGear::ESlot Slot,int32 Id) const
{
    using namespace VMGear;
    if(!Level) return First==0 && Second==0;
    if(Level<1 || Level>16 || !CanPair(First/100,Second/100)) return false;
    for(int Code:{First,Second})
    {
        const int Key=Code/100;
        if(Key<=0 || Key>=int(UE_ARRAY_COUNT(VMGear::Stats)) || !Allowed(Slot,Id,Key)) return false;
        if(Code%100<VMGear::Stats[Key].Low || Code%100>VMGear::Stats[Key].High) return false;
    }
    return true;
}

FString FVMRoll::Stats() const
{
    if(!Level) return TEXT("Base kit");
    return VMGear::Explain(First)+TEXT("     ")+VMGear::Explain(Second);
}
FString FVMRoll::Summary() const
{
    return Level?FString::Printf(TEXT("Lv %d     %s"),Level,*Stats()):Stats();
}
void FVMRoll::Affect(FVMFoe& Foe) const
{
    if(Foe.HP<=0 || Foe.ControlLock>0) return;
    const float Scale=Foe.Boss?.25f:1.f;
    const float Snare=.1f*Value(VMGear::Root)*Scale;
    const float Stop=.1f*Value(VMGear::Stun)*Scale;
    if(Snare<=0 && Stop<=0) return;
    Foe.RootTime=FMath::Max(Foe.RootTime,Snare);
    Foe.Freeze=FMath::Max(Foe.Freeze,Stop);
    // Pellets, beams and overlapping blasts share the target's recovery.
    Foe.ControlLock=FMath::Max(Stop,Snare)+(Foe.Boss?6.f:2.5f);
}
