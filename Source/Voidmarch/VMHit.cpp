#include "VMHit.h"
#include "VMGame.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"

namespace VMHit
{
namespace
{
enum class EAccent { Silent, Flesh, Plate, WeakPoint, Elimination, Break };

EAccent Tone(uint8 Flags)
{
    if(Flags&Broken) return EAccent::Break;
    if(Flags&Kill) return EAccent::Elimination;
    if(Flags&(Periodic|Secondary)) return EAccent::Silent;
    if(Flags&Weak) return EAccent::WeakPoint;
    return Flags&(Armor|Shield)?EAccent::Plate:EAccent::Flesh;
}

void Feedback(AVMPilot& P,int32 Cue,float Gain,float Speed=1.f)
{
    if(P.Volume<=0 || !P.State || !P.State->FieldSounds.IsValidIndex(Cue)) return;
    if(auto* Sound=P.State->FieldSounds[Cue].Get())
        UGameplayStatics::PlaySound2D(&P,Sound,P.Volume*Gain,Speed);
}

void Add(AVMPilot& P,const FVMHitReceipt& D)
{
    const bool TickDamage=(D.Flags&Periodic)!=0;
    const bool Bonus=(D.Flags&Secondary)!=0;
    // Combine ticks, never fold a delayed burn into a later headshot. Direct
    // hits keep separate trigger pulls, including at high fire rates.
    FNumber* N=P.HitNumbers.FindByPredicate([&](const FNumber& H)
    {
        return !H.Kill && H.Target==D.Target && H.Element==D.Element &&
            H.Periodic==TickDamage && H.Secondary==Bonus &&
            (TickDamage?H.Age<.45f:Bonus && H.Age<.08f);
    });
    if(!N)
    {
        if(P.HitNumbers.Num()>=Limit) P.HitNumbers.RemoveAt(0,1,EAllowShrinking::No);
        N=&P.HitNumbers.AddDefaulted_GetRef();
        N->Target=D.Target;
        N->Element=D.Element;
        N->Secondary=Bonus;
        N->Periodic=TickDamage;
    }
    N->At=D.At;
    N->Damage+=D.Damage;
    N->Count+=D.Count;
    N->Weak|=(D.Flags&Weak)!=0;
    N->Broken|=(D.Flags&Broken)!=0;
    N->Kill|=(D.Flags&Kill)!=0;
    N->Shield|=(D.Flags&Shield)!=0;
    N->Armor|=(D.Flags&Armor)!=0;
}
}

void Reset(AVMPilot& P)
{
    P.HitQueue.Pending.Reset();
    P.HitQueue.Room=P.State?P.State->Run.Serial:INDEX_NONE;
    P.HitQueue.Accent=0;
    P.HitQueue.Gun=P.Kit.Gun;
    P.HitQueue.Ammo=P.Kit.Ammo;
    P.HitNumbers.Reset();
    P.HitMark=P.ShownDamage=0;
    P.Crit=false;
}

void Record(AVMPilot& P,int32 Target,const FVector& At,float Damage,int32 Element,uint8 Flags)
{
    if(!P.State || !P.HasAuthority() || Target<0 || !(Damage>0) || !FMath::IsFinite(Damage) ||
       uint32(Element)>=UE_ARRAY_COUNT(VM::Tints) || At.ContainsNaN()) return;
    auto& Q=P.HitQueue;
    if(Q.Room!=P.State->Run.Serial) Reset(P);
    if(P.IsLocallyControlled() && !(Flags&Periodic))
        P.Confirm(Damage,(Flags&Weak)!=0,(Flags&Kill)!=0);
    // Coalesce pellets and splash on the server before sending one small
    // owner-only batch. A crowded chain cannot grow the packet without bound.
    constexpr int Kind=Periodic|Secondary;
    auto* D=Q.Pending.FindByPredicate([&](const FVMHitReceipt& Other)
    {
        return Other.Target==Target && Other.Element==Element && !((Flags^Other.Flags)&Kind);
    });
    if(!D)
    {
        if(Q.Pending.Num()>=Limit)
        {
            int Lightest=0;
            for(int I=1;I<Limit;++I) if(Tone(Q.Pending[I].Flags)<Tone(Q.Pending[Lightest].Flags)) Lightest=I;
            if(Tone(Q.Pending[Lightest].Flags)>=Tone(Flags)) return;
            Q.Pending.RemoveAtSwap(Lightest,1,EAllowShrinking::No);
        }
        D=&Q.Pending.AddDefaulted_GetRef();
        D->Target=Target;
        D->Element=uint8(Element);
        D->At=At;
    }
    D->Damage+=Damage;
    D->Flags|=Flags;
    if(D->Count<255) ++D->Count;
}

void Tick(AVMPilot& P,float Dt)
{
    auto& Q=P.HitQueue;
    if(Q.Room!=P.State->Run.Serial) Reset(P);
    if(P.IsLocallyControlled())
    {
        Q.Accent=FMath::Max(0.f,Q.Accent-Dt);
        for(auto& H:P.HitNumbers) H.Age+=Dt;
        P.HitNumbers.RemoveAll([](const FNumber& H){return H.Age>=Life;});
        const int Threshold=FMath::Max(1,P.Kit.MaxAmmo()/5);
        if(P.Kit.Gun==Q.Gun && Q.Ammo>Threshold && P.Kit.Ammo<=Threshold && P.Kit.Ammo>0)
            Feedback(P,5,.31f);
        Q.Gun=P.Kit.Gun;
        Q.Ammo=P.Kit.Ammo;
    }
    if(P.HasAuthority() && Q.Pending.Num())
    {
        P.ConfirmHits(Q.Room,Q.Pending);
        Q.Pending.Reset();
    }
}

void Receive(AVMPilot& P,int32 Room,const TArray<FVMHitReceipt>& Batch)
{
    if(!P.State || !P.IsLocallyControlled() || Room!=P.State->Run.Serial || Batch.Num()>Limit) return;
    if(P.HitQueue.Room!=Room) Reset(P);
    EAccent Best=EAccent::Silent;
    for(const auto& D:Batch)
    {
        if(!(D.Damage>0) || !FMath::IsFinite(D.Damage) || D.Element>=UE_ARRAY_COUNT(VM::Tints) ||
           D.At.ContainsNaN() || !D.Count || D.Target<0) continue;
        Add(P,D);
        if(!P.HasAuthority() && !(D.Flags&Periodic))
            P.Confirm(D.Damage,(D.Flags&Weak)!=0,(D.Flags&Kill)!=0);
        if(Tone(D.Flags)>Best) Best=Tone(D.Flags);
    }
    if(Best==EAccent::Silent || (P.HitQueue.Accent>0 && Best<EAccent::Elimination)) return;
    P.HitQueue.Accent=.065f;
    switch(Best)
    {
    case EAccent::Break: Feedback(P,3,.42f); break;
    case EAccent::Plate: Feedback(P,4,.22f); break;
    case EAccent::WeakPoint: P.State->Sound(9,.31f,1.35f); break;
    case EAccent::Elimination: P.State->Sound(10,.48f); break;
    default: P.State->Sound(9,.21f); break;
    }
}
#if !UE_BUILD_SHIPPING
bool Test(AVMPilot& P)
{
    if(!P.State || !P.IsLocallyControlled() || !P.HasAuthority()) return false;
    TGuardValue<float> Volume(P.Volume,0),Mark(P.HitMark,0),Shown(P.ShownDamage,0);
    TGuardValue<bool> Critical(P.Crit,false);
    TGuardValue<FQueue> Queue(P.HitQueue,FQueue());
    TGuardValue<TArray<FNumber>> Saved(P.HitNumbers,TArray<FNumber>());
    const int Serial=P.State->Run.Serial;
    Reset(P);
    int Errors=0,Checks=0;
    auto Check=[&](bool Value){++Checks;if(!Value) ++Errors;};
    Check(P.State->FieldSounds.Num()==6);
    for(const auto& Sound:P.State->FieldSounds)
        Check(Sound && Sound->NumChannels==1 && Sound->Duration>.25f);
    const FVector At(900,90,180);
    for(int I=0;I<10;++I) Record(P,2,At,17.5f,VM::Shock,I==3?Broken|Shield:I==5?Weak:0);
    Record(P,3,At,35,VM::Toxic,Armor);
    Record(P,2,At,3,VM::Heat,Periodic);
    Record(P,2,At,15,VM::Shock,Secondary);
    const auto Batch=P.HitQueue.Pending;
    Check(Batch.Num()==4 && P.Crit && P.ShownDamage==225);
    Check(Tone(Kill|Weak|Broken)==EAccent::Break && Tone(Secondary|Kill)==EAccent::Elimination);
    Check(Tone(Periodic)==EAccent::Silent && Tone(Armor)==EAccent::Plate);
    Receive(P,Serial-1,Batch);
    Check(!P.HitNumbers.Num());
    Tick(P,.01f);
    Check(P.HitNumbers.Num()==4 && P.HitNumbers[0].Count==10 && P.HitNumbers[0].Damage==175 &&
        P.HitNumbers[0].Broken && P.HitNumbers[0].Shield && P.HitNumbers[0].Weak && P.HitNumbers[1].Armor &&
        P.HitNumbers[2].Periodic && P.HitNumbers[3].Secondary && P.HitQueue.Pending.IsEmpty());
    P.HitMark=0;
    Record(P,2,At,7,VM::Heat,Periodic);
    Tick(P,.21f);
    Check(P.HitNumbers.Num()==4 && P.HitNumbers[2].Damage==10 && !P.HitMark);
    Record(P,2,At,12,VM::Shock,Kill);
    Tick(P,.03f);
    Check(P.HitNumbers.Num()==5 && P.HitNumbers.Last().Kill && P.ShownDamage==12);
    Tick(P,Life);
    Check(P.HitNumbers.IsEmpty());
    for(int I=0;I<64;++I) Record(P,I,At,1,VM::Heat,Periodic);
    Record(P,70,At,42,VM::Cold,Weak);
    Tick(P,.01f);
    Check(P.HitNumbers.Num()==Limit && P.HitNumbers.Last().Target==70);
    Record(P,70,At,42,VM::Cold,Weak);
    P.HitQueue.Room=Serial-1;
    Tick(P,.01f);
    Check(!P.HitNumbers.Num() && !P.HitMark && !P.HitQueue.Pending.Num());
    UE_LOG(LogTemp,Display,TEXT("VM HIT checks=%d errors=%d"),Checks,Errors);
    return !Errors;
}
#endif
}

void AVMPilot::ConfirmHits_Implementation(int32 Room,const TArray<FVMHitReceipt>& Batch)
{
    VMHit::Receive(*this,Room,Batch);
}
