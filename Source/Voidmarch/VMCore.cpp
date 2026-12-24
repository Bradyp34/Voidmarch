#include "VMCore.h"
#include "VMGame.h"
#include "VMRange.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"

namespace VMCore
{
bool Practice(const AVMState& S)
{
    static const bool Requested=FParse::Param(FCommandLine::Get(),TEXT("VMCoreRange"));
    return Requested && VMRange::Enabled(S);
}

bool Live(const AVMPilot& P)
{
    const auto& C=P.OrdnanceCore;
    return C.Id>=0 && C.Id<int32(UE_ARRAY_COUNT(VM::Powers)) && C.Life>0 && P.State &&
        P.State->Run.Stage==VM::Fight && P.State->Run.Serial==C.Serial;
}

static void Expire(AVMPilot& P)
{
    P.OrdnanceCore={};
    P.CoreLeft=0;
    P.ForceNetUpdate();
}

void Reset(AVMPilot& P)
{
    if(P.OrdnanceCore.Id!=INDEX_NONE) Expire(P);
    P.RangeCores=0;
    ClearVisual(P);
}

void Tick(AVMPilot& P,float Dt)
{
    if(P.OrdnanceCore.Id==INDEX_NONE || !P.HasAuthority()) return;
    P.CoreLeft-=Dt;
    if(!Live(P) || P.CoreLeft<=.0001f){Expire(P);return;}
    // Keep precise time on the server while sending at most ten timer updates per second.
    P.OrdnanceCore.Life=.1f*FMath::CeilToInt(P.CoreLeft*10.f);
}

// Keep the target above the action. Short throws and self-casts need room
// in front of the camera. The effect itself stays at the original impact.
static FVector Locate(const AVMPilot& P,FVector At)
{
    const auto& S=*P.State;
    const FVector Eye=P.Origin();
    FVector Dir=(At-Eye).GetSafeNormal2D();
    if(Dir.IsNearlyZero()) Dir=P.GetControlRotation().Vector().GetSafeNormal2D();
    if(Dir.IsNearlyZero()) Dir=FVector::ForwardVector;
    const bool Near=FVector::DistSquared(Eye,At)<FMath::Square(245.);
    const FVector Right=FVector::CrossProduct(FVector::UpVector,Dir);
    const FVector Base=At+FVector(0,0,4);
    FVector Raised=At-Dir*46;
    Raised.Z=FMath::Max(S.Level.Floor(At)+139.,At.Z+88.);
    const FVector Front=Eye+Dir*310+FVector(0,0,18);
    // A bounced throw can land around a corner. Never teleport the marker
    // back to the player through the very cover that blocked their shot.
    auto Fits=[&](FVector V){
        return V.Z>S.Level.Floor(V)+42. && S.Clear(Base,V) &&
            S.Clear(V-FVector(0,0,24),V+FVector(0,0,24),16);
    };
    if(Near)
        for(FVector V:{Front,Eye+Right*245+Dir*120,Eye-Right*245+Dir*120})
            if(Fits(V) && S.Clear(Eye,V)) return V;
    for(FVector V:{Raised,Raised+Right*74,Raised-Right*74,Base-Dir*85,At+FVector(0,0,85)})
        if(Fits(V) && S.Clear(Eye,V)) return V;
    for(FVector V:{At+FVector(0,0,115),Raised,Base+Right*85,Base-Right*85})
        if(Fits(V)) return V;
    return Base;
}

void Create(AVMPilot& P,int32 Id,FVector At,float Factor,const FVMRoll& Roll)
{
    if(!P.HasAuthority() || !P.State || P.State->Run.Stage!=VM::Fight || !P.State->Run.WaveBand ||
        P.State->Run.Countdown>0 || Id<0 || Id>=int32(UE_ARRAY_COUNT(VM::Powers)) ||
        Roll.Level<1 || !Roll.Valid(VMGear::Ordnance,Id) || At.ContainsNaN() ||
        !FMath::IsFinite(Factor) || Factor<=0) return;
    auto& C=P.OrdnanceCore;
    C.Id=Id;
    C.Serial=P.State->Run.Serial;
    C.At=At;
    C.Point=Locate(P,At);
    C.Token=++P.CoreSequence;
    C.Factor=FMath::Clamp(Factor*Roll.Strength(),1.f,3.f);
    C.Life=P.CoreLeft=Lifetime;
    P.ForceNetUpdate();
}

AVMPilot* Aim(const AVMPilot& P,FVector Start,FVector Direction,float Limit)
{
    if(!P.State || P.State->Run.Stage!=VM::Fight || P.Kit.HP<=0 || Start.ContainsNaN() ||
        Direction.ContainsNaN() || Direction.IsNearlyZero() || !FMath::IsFinite(Limit) || Limit<=0) return nullptr;
    Direction.Normalize();
    AVMPilot* Best=nullptr;
    double Closest=Limit;
    for(TActorIterator<AVMPilot> It(P.GetWorld());It;++It)
    {
        auto& Owner=**It;
        if(Owner.State!=P.State || !Live(Owner) || (P.HasAuthority() && !Owner.GetController())) continue;
        const FVector Delta=Owner.OrdnanceCore.Point-Start;
        const double Along=Delta|Direction;
        if(Along<=0 || Along>=Closest || (Delta-Along*Direction).SizeSquared()>AimRadius*AimRadius) continue;
        if(!P.State->Clear(Start,Owner.OrdnanceCore.Point)) continue;
        Best=&Owner;
        Closest=Along;
    }
    // The reticle and the server both require a clear center ray.
    if(Best && P.State->Trace(Start,Direction,Limit)<float(Closest)) return nullptr;
    return Best;
}

void Shoot(AVMPilot& P,FVector Start,FVector Direction,float Limit)
{
    if(!P.HasAuthority() || !P.State || !P.GetController() || P.Proc) return;
    auto* Owner=Aim(P,Start,Direction,Limit);
    if(!Owner) return;
    auto& S=*P.State;
    const FVMCore C=Owner->OrdnanceCore;
    Expire(*Owner);
    TGuardValue<bool> Secondary(Owner->Proc,true),Blade(Owner->IsMelee,false);
    TGuardValue<EVMSource> Source(Owner->DamageSource,EVMSource::OrdnanceCore);
    if(VMRange::Active(S)) ++Owner->RangeCores;
    else ++Owner->Kit.Output.Cores;
    TArray<FVector> Targets;
    Release(*Owner,P,C,Targets);
    S.CoreBurst(C.Serial,C.Id,C.Point,C.At,Info(C.Id).Radius,Targets);
}
}

void AVMState::CoreBurst_Implementation(int32 Room,int32 Id,FVector_NetQuantize10 Crystal,
    FVector_NetQuantize10 At,float Radius,const TArray<FVector>& Targets)
{
    if(GetNetMode()==NM_DedicatedServer || Run.Serial!=Room || Id<0 || Id>=int32(UE_ARRAY_COUNT(VM::Powers))) return;
    VMCore::Flash(*this,Id,Crystal,At,Radius,Targets);
}
