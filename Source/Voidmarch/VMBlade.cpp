#include "VMBlade.h"
#include "VMGame.h"
#include "VMRange.h"
#include "VMMelee.h"
#include "VMMove.h"

namespace VMBlade
{
namespace
{
bool Live(const AVMPilot& P)
{
    return P.State && P.State->Run.Stage==VM::Fight && P.Kit.HP>0 &&
        uint32(P.Kit.Blade)<UE_ARRAY_COUNT(VMMelee::Stats);
}

// Sweep each bolt against a small guard centered in front of the pilot.
// The facing at swing time is fixed, even if the player turns mid-swing.
bool Catch(const AVMPilot& P,FVector Facing,FVector Start,FVector End,FVector& Point)
{
    const FVector Here=P.GetActorLocation();
    const FVector Motion=End-Start;
    if((Motion.GetSafeNormal2D()|Facing)>-.48) return false;
    const FVector Guard=Here+Facing*126.;
    const double U=FMath::Clamp(((Guard-Start)|Motion)/FMath::Max(Motion.SizeSquared(),.001),0.,1.);
    Point=Start+Motion*U;
    return FVector::DistSquared2D(Point,Guard)<=120.*120. && FMath::Abs(Point.Z-Here.Z)<145. &&
        P.State->Clear(Here,Point);
}

void Strike(AVMPilot& P,int32 Primary,FVector From,bool Parry)
{
    auto& S=*P.State;
    auto& K=P.Kit;
    const int32 Blade=K.Blade;
    const bool Art=Enabled(P);
    const auto& F=S.Foes[Primary];
    const FVector At=F.Pos+FVector(0,0,(F.Type==0?42:100)*F.Size());
    const float Factor=K.Damage*K.BladeRoll.Strength()*(1+.01f*K.EdgePower);
    TGuardValue<bool> Secondary(P.Proc,true),Melee(P.IsMelee,false);
    TGuardValue<EVMSource> Source(P.DamageSource,EVMSource::BladeArt);
    const bool Range=VMRange::Active(S);
    if(Parry)
    {
        ++(Range?P.RangeParries:K.Output.Parries);
        S.DamageFoe(Primary,150.f*Factor,VMMelee::Stats[Blade].Element,&P);
    }
    TArray<FVector> Targets;
    if(Art)
    {
        ++(Range?P.RangeArts:K.Output.Arts);
        Release(P,Blade,Primary,At,Factor,Targets);
    }
    S.BladeBurst(S.Run.Serial,&P,Blade,Parry,Art,From,At,Targets);
}
}

bool Practice(const AVMState& S)
{
    static const bool Requested=FParse::Param(FCommandLine::Get(),TEXT("VMBladeRange"));
    return Requested && VMRange::Enabled(S) && !VMCore::Practice(S);
}

bool Enabled(const AVMPilot& P)
{
    return uint32(P.Kit.Blade)<UE_ARRAY_COUNT(VMMelee::Stats) &&
        P.Kit.BladeRoll.Level>0 && P.Kit.BladeRoll.Valid(VMGear::Melee,P.Kit.Blade);
}

void Reset(AVMPilot& P)
{
    P.ParryLeft=P.ParryFlash=P.ArtFlash=0;
    P.LastBlade=INDEX_NONE;
    P.BladeHits=0;
    P.ParryDir=FVector::ZeroVector;
}

void Tick(AVMPilot& P,float Dt)
{
    P.ParryFlash=FMath::Max(0.f,P.ParryFlash-Dt);
    P.ArtFlash=FMath::Max(0.f,P.ArtFlash-Dt);
    if(!P.HasAuthority()) return;
    if(!Live(P)){Reset(P);return;}
    P.ParryLeft=FMath::Max(0.f,P.ParryLeft-Dt);
    if(P.BladeHits && !Enabled(P)) P.BladeHits=0;
}

void Begin(AVMPilot& P,FVector Aim)
{
    if(!P.HasAuthority() || !Live(P) || P.Proc || Aim.ContainsNaN()) return;
    P.ParryDir=Aim.GetSafeNormal2D();
    P.ParryLeft=.29f;
}

void Contact(AVMPilot& P,int32 Primary)
{
    if(!P.HasAuthority() || !Live(P) || P.Proc || !Enabled(P) || !P.State->Foes.IsValidIndex(Primary)) return;
    if(++P.BladeHits<3) return;
    P.BladeHits=0;
    Strike(P,Primary,P.Origin()+P.ParryDir*60-FVector(0,0,35),false);
}

bool Intercept(AVMState& S,int32 Index,int32 Shot,FVector Start,FVector End,const TArray<AVMPilot*>& Party)
{
    if(!S.HasAuthority() || !S.Foes.IsValidIndex(Index) || uint32(Shot)>=5) return false;
    auto& F=S.Foes[Index];
    const int32 Bit=1<<Shot;
    if(F.HP<=0 || F.Attack<VMNav::LaunchTime || (F.Spent&Bit) || !VMNav::Shoots(F.Pattern)) return false;
    AVMPilot* Winner=nullptr;
    FVector From=FVector::ZeroVector;
    double Best=DBL_MAX;
    for(auto* P:Party)
    {
        if(!P || P->State!=&S || P->ParryLeft<=0 || !Live(*P)) continue;
        FVector Point;
        if(!Catch(*P,P->ParryDir,Start,End,Point)) continue;
        const double D=FVector::DistSquared(Start,Point);
        if(D<Best){Best=D;Winner=P;From=Point;}
    }
    if(!Winner) return false;
    // Consume before damage. A kill, freeze or second player must never
    // resolve the same strike again, including the ordinary splash.
    F.Spent|=Bit;
    Winner->ParryLeft=0;
    Strike(*Winner,Index,From,true);
    return true;
}

bool Incoming(const AVMPilot& P)
{
    if(!Live(P) || P.Swing>0 || P.Casting() || P.Screen!=VM::None) return false;
    const auto& S=*P.State;
    const FVector Facing=P.GetControlRotation().Vector().GetSafeNormal2D();
    for(const auto& F:S.Foes)
    {
        if(F.HP<=0 || F.Attack<VMNav::LaunchTime || !VMNav::Shoots(F.Pattern)) continue;
        const auto Zones=F.Strikes(&S.Level);
        for(int32 I=0;I<Zones.Num();++I)
        {
            if((F.Spent&(1<<I)) || F.Attack>=Zones[I].At) continue;
            const FVector Now=VMNav::Orb(F,Zones[I],F.Attack);
            if(FVector::DistSquared2D(Now,P.GetActorLocation())>480.*480.) continue;
            FVector Point;
            if(Catch(P,Facing,Now,VMNav::Orb(F,Zones[I],Zones[I].At),Point) && S.Clear(Now,Point))
                return true;
        }
    }
    return false;
}
}

void AVMState::BladeBurst_Implementation(int32 Room,AVMPilot* Pilot,int32 Blade,bool Parry,bool Art,
    FVector_NetQuantize10 From,FVector_NetQuantize10 At,const TArray<FVector>& Targets)
{
    if(GetNetMode()==NM_DedicatedServer || Run.Serial!=Room || uint32(Blade)>=UE_ARRAY_COUNT(VM::Blades)) return;
    if(IsValid(Pilot) && Pilot->IsLocallyControlled())
    {
        Pilot->LastBlade=Blade;
        if(Parry) Pilot->ParryFlash=1.1f;
        if(Art) Pilot->ArtFlash=1.1f;
    }
    VMBlade::Flash(*this,Blade,Parry,Art,From,At,Targets);
}
