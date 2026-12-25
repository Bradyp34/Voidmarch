#include "VMConversion.h"
#include "VMFollow.h"
#include "VMObjective.h"
#include "Camera/CameraComponent.h"

float FVMKit::Strength() const
{
    constexpr float Scale[]={1.f,.82f,.85f,.85f};
    return BaseStrength()*Scale[FMath::Clamp(Conversion,0,3)];
}

namespace VMConversion
{
#if !UE_BUILD_SHIPPING
// The single-player benchmark samples the delta at the end of each room.
static int Confirmed=0;
int BonusHits(){return Confirmed;}
#endif
int Option(const FVMRun& R,int Row)
{
    if(R.ShortVisit()) return Row>=0 && Row<3?Row+1:Stock;
    if(Row<0 || Row>1) return Stock;
    // Every depot omits a different mode. Seeing two consecutive depots
    // guarantees a look at all three, even when choosing different routes.
    const uint32 Seed=uint32(R.Seed);
    const int Start=int(((Seed^(Seed>>13))*0x9e3779b9u)%3);
    const int Offset=FMath::Max(0,R.Leg/4-1);
    return 1+(Start+Offset+Row)%3;
}

const TCHAR* Name(int Id)
{
    constexpr const TCHAR* Names[]={TEXT("Standard"),TEXT("Bank shot"),TEXT("Fork shot"),TEXT("Aftershock")};
    return Names[FMath::Clamp(Id,0,3)];
}
const TCHAR* Benefit(int Id)
{
    switch(Id)
    {
    case Bank:return TEXT("Bounce one shot off cover or ground for 180% base damage.");
    case Fork:return TEXT("Hit two more visible foes within 12 m for 60% damage each.");
    case Delay:return TEXT("Pair two body hits or two weak hits in 2.4 s for 125% extra shock.");
    default:return TEXT("Fire the original shot at full strength.");
    }
}
const TCHAR* Cost(int Id)
{
    switch(Id)
    {
    case Bank:return TEXT("18% less direct damage. Only one bounce.");
    case Fork:return TEXT("15% less direct damage, even against a lone target.");
    case Delay:return TEXT("15% less direct damage. Shock hits 0.35 s later.");
    default:return TEXT("Remove the current conversion for free.");
    }
}
uint32 Color(int Id)
{
    constexpr uint32 Colors[]={0xCDDDE9,0x5BF0FF,0xFFBB49,0xF694FF};
    return Colors[FMath::Clamp(Id,0,3)];
}
bool Hidden(const FVMRun& R,int Id)
{
    return Id<Bank || Id>Delay || !(R.SeenConversions&(1<<Id));
}

void ClearPrime(AVMPilot& P)
{
    P.PrimeFoe=P.PrimeGun=INDEX_NONE;
    P.PrimeSpawn=0;
    P.PrimeWeak=false;
    P.PrimeTime=0;
}
void Reset(AVMPilot& P)
{
    ClearPrime(P);
    P.Aftershocks.Reset();
}
void Equip(AVMPilot& P,int Value)
{
    if(Value<0 || !P.State || !P.HasAuthority() || P.Kit.HP<=0 || !P.Near(0)) return;
    auto& S=*P.State;
    auto& R=S.Run;
    const int Id=Value%4;
    if(!R.Cache() || R.Stage!=VM::Gate || R.Serial!=Value/4 ||
        (Id!=Stock && Id!=Option(R,0) && Id!=Option(R,1) && Id!=Option(R,2))) return;
    if(P.Kit.Conversion==Id) return;
    Reset(P);
    P.Kit.Conversion=Id;
    P.ForceNetUpdate();
    S.Save(true);
    P.Tell(FString::Printf(TEXT("%s   /   %s"),Name(Id),Id==Stock?TEXT("Full damage restored"):TEXT("Conversion equipped")),13);
}

float Sphere(const FVector& Start,const FVector& D,const FVector& Center,float Radius)
{
    const FVector To=Center-Start;
    const float Along=To|D;
    const float Delta=Radius*Radius-(To^D).SizeSquared();
    if(Delta<0 || Along+FMath::Sqrt(Delta)<0) return BIG_NUMBER;
    return FMath::Max(0.f,Along-FMath::Sqrt(Delta));
}
float Intersect(const FVMFoe& F,const FVMCreature& Model,const FVector& Start,const FVector& Ray,float Extra,float& Weak)
{
    const FVector Center=Model.Core();
    const float Radius=(F.Type==0?42:F.Type==1?64:48)*F.Size();
    float Hit=Sphere(Start,Ray,Center,Radius+Extra);
    if(F.Type==1) Hit=FMath::Min(Hit,Sphere(Start,Ray,Center-FVector(0,0,62*F.Size()),36*F.Size()+Extra));
    Weak=Sphere(Start,Ray,Model.WeakSpot(),(F.Type==0?14:18)*F.Size()+Extra);
    return FMath::Min(Hit,Weak);
}

namespace
{
bool Live(const AVMState& S,int I)
{
    return S.Foes.IsValidIndex(I) && S.Foes[I].HP>0 &&
        S.Puppets.IsValidIndex(I) && S.Puppets[I].Actor.IsValid();
}
bool SameTarget(const AVMState& S,int I,int Spawn)
{
    return Live(S,I) && S.Foes[I].Reinforcement==Spawn;
}
FVector Zone(const AVMState& S,int I,bool Weak)
{
    const auto& Model=S.Puppets[I].Model;
    return Weak?Model.WeakSpot():Model.Core();
}
float Power(const AVMPilot& P)
{
    const auto& Arm=P.Kit.Arm();
    return Arm.Impact*Arm.Lanes*P.Kit.BaseStrength();
}
int Find(const AVMState& S,const FVector& A,const FVector& Ray,float& Limit,float Extra=0,bool* Critical=nullptr)
{
    int Target=INDEX_NONE;
    const float Wall=Limit;
    for(int I=0;I<S.Foes.Num();++I)
    {
        if(!Live(S,I)) continue;
        float Weak;
        const float Hit=Intersect(S.Foes[I],S.Puppets[I].Model,A,Ray,Extra,Weak);
        if(Hit<Limit)
        {
            Limit=Hit;
            Target=I;
            if(Critical) *Critical=Weak<Wall;
        }
    }
    return Target;
}

struct FPath
{
    FVector Begin,End;
    int Foe=INDEX_NONE;
    bool Weak=false,Surface=false;
};
bool Reflect(const AVMPilot& P,const FVector& Ray,float Travel,const FVector& Normal,FPath& Out)
{
    if(Travel<2.f || Travel>=Range-3 || Normal.IsNearlyZero() || (Ray|Normal)>=-1.e-4) return false;
    const auto& S=*P.State;
    Out.Begin=P.Origin()+Ray*Travel;
    const FVector Reflected=(Ray-2.*(Ray|Normal)*Normal).GetSafeNormal();
    const FVector A=Out.Begin+Normal*.5;
    float Limit=S.Trace(A,Reflected,Range-Travel);
    Out.Surface=Limit<Range-Travel;
    Out.Foe=Find(S,A,Reflected,Limit,0,&Out.Weak);
    Out.End=A+Reflected*FMath::Max(0.f,Limit-float(Out.Surface && Out.Foe==INDEX_NONE));
    return true;
}
void Secondary(AVMPilot& P,int I,float Amount,int Element,bool Weak=false,EVMSource Source=EVMSource::Effects)
{
    // Conversion damage can kill and pay out, but cannot recursively
    // activate other shot, melee, or kill chains.
    TGuardValue<bool> Proc(P.Proc,true);
    TGuardValue<bool> Blade(P.IsMelee,false);
    TGuardValue<EVMSource> Attribution(P.DamageSource,Source);
    P.State->DamageFoe(I,Amount,Element,&P,Weak);
#if !UE_BUILD_SHIPPING
    if(P.State->Test) ++Confirmed;
#endif
}
}

bool Preview(const AVMPilot& P,FVector& BouncePoint,FVector& End,bool& HitsFoe,bool* Weak)
{
    if(!P.State || !P.Eye || P.Kit.Conversion!=Bank || P.State->Run.Stage!=VM::Fight) return false;
    const auto& S=*P.State;
    const auto& R=S.Run;
    const FVector Ray=P.Eye->GetForwardVector(),A=P.Origin();
    FVector Normal;
    float Limit=S.Trace(A,Ray,Range,&Normal);
    if(Limit>=Range || Normal.IsNearlyZero()) return false;
    if(R.Hold() && R.Charge<1 && VMObjective::Shootable(R))
        for(const auto& N:VMObjective::Nodes(P.State))
        {
            const FVector At=VMObjective::Center(R,N);
            if(VMObjective::BlocksShot(R,N) && ((At-A)|Ray)>0 && Sphere(A,Ray,At,N.Radius)<Limit) return false;
        }
    const int Family=P.Kit.Arm().Family;
    const bool Piercing=Family==2 || Family==4 || (P.FocusedShot() && Family!=5);
    if(Find(S,A,Ray,Limit,Piercing?6:0)!=INDEX_NONE) return false;
    FPath Path;
    if(!Reflect(P,Ray,Limit,Normal,Path)) return false;
    BouncePoint=Path.Begin;
    End=Path.End;
    HitsFoe=Path.Foe!=INDEX_NONE;
    if(Weak) *Weak=HitsFoe && Path.Weak;
    return true;
}

bool Bounce(AVMPilot& P,const FVector& Direction,float Distance,const FVector& Normal,int& WeakContact)
{
    if(!P.HasAuthority() || !P.State || P.State->Run.Stage!=VM::Fight || P.Kit.Conversion!=Bank) return false;
    FPath Path;
    if(!Reflect(P,Direction,Distance,Normal,Path)) return false;
    auto& S=*P.State;
    const bool Hit=Path.Foe!=INDEX_NONE;
    const auto& Arm=P.Kit.Arm();
    const float Energy=1.8f*Power(P);
    if(Hit)
    {
        P.Kit.GunRoll.Affect(S.Foes[Path.Foe]);
        if(Path.Weak && WeakContact==INDEX_NONE) WeakContact=Path.Foe;
        Secondary(P,Path.Foe,Energy*(Arm.Family==5?.42f:1.f),Arm.Element,Path.Weak,EVMSource::BankShot);
        // A banked center ray replaces the entire trigger pull.
        VMWeaponTrait::Record(P,Path.Foe,Path.Weak);
        VMLink::Hit(P,Path.Foe);
        if(!Path.Weak) VMFollow::Try(P,VMFollow::Shot,Path.Foe);
    }
    // Launchers retain their splash at the terminal contact, never on the
    // first surface or on an open-sky miss. Use the regular occlusion test.
    if(Arm.Family==5 && (Path.Surface || Hit))
    {
        TGuardValue<bool> Proc(P.Proc,true);
        TGuardValue<EVMSource> Source(P.DamageSource,EVMSource::BankShot);
        S.Burst(Path.End,320.f*P.Kit.GunRoll.Radius(),Energy,Arm.Element,&P,false,false,P.Kit.GunRoll);
    }
    S.ConversionFX(&P,Bank,Path.Begin,Path.End,S.Run.Serial,Hit,Path.Foe,Path.Weak);
    return true;
}

void FShot::Record(int Lane,int Index,float Travel,const FVector& Point,bool Critical)
{
    if(Lane>PrimaryLane || (Lane==PrimaryLane && Travel>=Distance)) return;
    PrimaryLane=Lane;
    Foe=Index;
    Weak=Critical;
    Impact=Point;
    Distance=Travel;
}
void FShot::Resolve(AVMPilot& P) const
{
    const int Id=P.Kit.Conversion;
    if(Id<Bank || Id>Delay || !P.HasAuthority() || !P.State || P.State->Run.Stage!=VM::Fight) return;
    auto& S=*P.State;
    auto& R=S.Run;
    auto& OwnerArchive=P.Progress();
    if(Hidden(OwnerArchive,Id))
    {
        OwnerArchive.SeenConversions|=1<<Id;
        S.Save(false);
        S.ForceNetUpdate();
        P.Tell(FString::Printf(TEXT("Archive   /   %s discovered"),Name(Id)),13);
    }
    if(Foe==INDEX_NONE || Id==Bank) return;
    if(Id==Fork)
    {
        int Previous=INDEX_NONE;
        for(int N=0;N<2;++N)
        {
            int Best=INDEX_NONE;
            double Limit=1200.*1200.;
            for(int I=0;I<S.Foes.Num();++I)
            {
                if(I==Foe || I==Previous || !Live(S,I)) continue;
                const FVector To=Zone(S,I,false);
                const double D=FVector::DistSquared(To,Impact);
                if(D<=Limit && S.Clear(Impact,To)){Limit=D;Best=I;}
            }
            if(Best==INDEX_NONE) break;
            Previous=Best;
            const FVector End=Zone(S,Best,false);
            Secondary(P,Best,.60f*Power(P),P.Kit.Arm().Element);
            S.ConversionFX(&P,Fork,Impact,End,R.Serial,true,Best,false);
        }
        return;
    }
    if(!Live(S,Foe)){ClearPrime(P);return;}
    const int Spawn=S.Foes[Foe].Reinforcement;
    if(P.PrimeTime>0 && P.PrimeGun==P.Kit.Gun && P.PrimeFoe==Foe && P.PrimeSpawn==Spawn && P.PrimeWeak==Weak)
    {
        P.Aftershocks.Add(AVMPilot::FAftershock{Foe,Spawn,Fuse,1.25f*Power(P),Weak});
        ClearPrime(P);
    }
    else
    {
        P.PrimeFoe=Foe;
        P.PrimeSpawn=Spawn;
        P.PrimeGun=P.Kit.Gun;
        P.PrimeWeak=Weak;
        P.PrimeTime=PairTime;
        const FVector At=Zone(S,Foe,Weak);
        S.ConversionFX(&P,Mark,At,At,R.Serial,true,Foe,Weak);
    }
    P.ForceNetUpdate();
}

void Step(AVMPilot& P,float Dt)
{
    if(!P.HasAuthority() || !P.State || (!P.Aftershocks.Num() && P.PrimeTime<=0)) return;
    auto& S=*P.State;
    if(S.Run.Stage!=VM::Fight || P.Kit.Conversion!=Delay || P.Kit.HP<=0){Reset(P);return;}
    if(P.PrimeTime>0)
    {
        P.PrimeTime-=Dt;
        if(P.PrimeTime<=0 || P.PrimeGun!=P.Kit.Gun || !SameTarget(S,P.PrimeFoe,P.PrimeSpawn)) ClearPrime(P);
    }
    for(int I=P.Aftershocks.Num()-1;I>=0;--I)
    {
        auto& Strike=P.Aftershocks[I];
        if(SameTarget(S,Strike.Foe,Strike.Spawn))
        {
            Strike.Delay-=Dt;
            if(Strike.Delay>0) continue;
            const FVector At=Zone(S,Strike.Foe,Strike.Weak);
            Secondary(P,Strike.Foe,Strike.Power,VM::Shock);
            S.ConversionFX(&P,Delay,At,At,S.Run.Serial,true,Strike.Foe,Strike.Weak);
        }
        P.Aftershocks.RemoveAtSwap(I,1,EAllowShrinking::No);
    }
}
}
