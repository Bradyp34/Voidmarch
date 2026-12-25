#include "VMRedline.h"
#include "VMGame.h"
#include "VMRange.h"
#include "VMRedlineFX.h"

namespace VMRedline
{
namespace
{
struct FModule
{
    const TCHAR *Title,*Action,*Effect;
    uint32 Tint;
    int Element,Targets,Charges;
    float Damage,Range,Rest;
};
constexpr FModule Modules[]={
    {TEXT("None"),TEXT(""),TEXT(""),0,0,0,0,0,0,0},
    {TEXT("Deadeye"),TEXT("Hit an eye with 3 shots in a row."),
        TEXT("Deal 230 piercing damage through up to 3 more foes."),0x58EAFF,VM::Kinetic,4,0,230,1400,1.25f},
    {TEXT("Splitstream"),TEXT("Dash to charge your next 4 hits."),
        TEXT("Chain 125 shock damage to 2 more foes within 12 m."),0xFFCB55,VM::Shock,3,4,125,1200,0},
    {TEXT("Faultbreaker"),TEXT("Land a melee hit."),
        TEXT("Knock foes back for 350 damage in 8 m. Dash 0.55 s sooner."),0xFF8744,VM::Kinetic,5,0,350,800,1.8f},
    {TEXT("Last Ember"),TEXT("Hit with the last round in your gun."),
        TEXT("Ignite up to 5 foes in a 6 m blast for 500 fire damage."),0xFF536A,VM::Heat,5,0,500,600,2},
    {TEXT("Rimeburst"),TEXT("Use ordnance, then land a shot."),
        TEXT("Freeze foes in 9 m for 440 damage. Ordnance returns 3 s sooner."),0x83AAFF,VM::Cold,5,1,440,900,0},
    {TEXT("Sky Volley"),TEXT("Use your active to charge 5 hits."),
        TEXT("Each hit calls down 210 void damage in a 4 m blast."),0xC395FF,VM::Void,5,5,210,400,0}
};
static_assert(UE_ARRAY_COUNT(Modules)==Count+1);
const FModule& Spec(int Id){return Modules[Id>0 && Id<=Count?Id:0];}
bool Live(const AVMPilot& P)
{
    return P.HasAuthority() && P.State && P.Kit.Overclocked() && P.Kit.HP>0 && !P.Proc &&
        P.State->Run.Stage==VM::Fight && P.State->Run.WaveBand>0 && P.State->Run.Countdown<=0 &&
        !VMRange::Active(*P.State);
}
FVMRedlineState& Current(AVMPilot& P)
{
    auto& C=P.RedlineState;
    if(C.Room!=P.State->Run.Serial)
    {
        C={};
        C.Room=P.State->Run.Serial;
    }
    return C;
}
FVector Center(const FVMFoe& F)
{
    return F.Pos+FVector(0,0,(F.Type==0?42:100)*F.Size());
}

// Direct shots can already have killed the target. Keep the impact point
// and find secondary contacts from it, even when the primary took lethal damage.
void Release(AVMPilot& P,int Index)
{
    auto& S=*P.State;
    const int Id=P.Kit.Redline;
    const FModule& M=Spec(Id);
    auto& C=P.RedlineState;
    C.Count=M.Charges?C.Count-1:0;
    C.Until=M.Rest;
    if(Id==Faultbreaker) P.DashCooldown=FMath::Max(0.f,P.DashCooldown-.55f);
    if(Id==Rimeburst) P.Grenade=FMath::Max(0.f,P.Grenade-3.f);
    const FVector At=Center(S.Foes[Index]);
    const FVector Axis=(At-P.Origin()).GetSafeNormal();
    TArray<int,TInlineAllocator<5>> Hits;
    TArray<FVector> Paths;
    Hits.Add(Index);
    FVector From=At;
    while(Hits.Num()<M.Targets)
    {
        int Next=INDEX_NONE;
        double Best=FMath::Square(M.Range);
        for(int I=0;I<S.Foes.Num();++I)
        {
            const auto& F=S.Foes[I];
            if(F.HP<=0 || F.Arrival<1 || Hits.Contains(I)) continue;
            const FVector To=Center(F);
            const double D=FVector::DistSquared(From,To);
            if(D>Best) continue;
            if(Id==Deadeye)
            {
                const double Ahead=FVector::DotProduct(To-At,Axis);
                if(Ahead<=0 || FVector::DistSquared(At+Axis*Ahead,To)>FMath::Square(105.*F.Size())) continue;
            }
            if(!S.Clear(From,To)) continue;
            Next=I;
            Best=D;
        }
        if(Next==INDEX_NONE) break;
        Hits.Add(Next);
        Paths.Add(Center(S.Foes[Next]));
        if(Id==Splitstream) From=Paths.Last();
    }
    TGuardValue<bool> Secondary(P.Proc,true);
    TGuardValue<EVMSource> Source(P.DamageSource,EVMSource::Effects);
    const float Strength=P.Kit.Strength();
    const int Before=P.Kit.DamageDone;
    for(int I:Hits)
    {
        auto& F=S.Foes[I];
        if(F.HP<=0) continue;
        if(Id==Rimeburst && F.ControlLock<=0)
        {
            F.Freeze=FMath::Max(F.Freeze,F.Boss?.5f:2.f);
            F.ControlLock=F.Freeze+(F.Boss?6.f:2.5f);
            F.Interrupt();
        }
        if(Id==Faultbreaker && !F.Boss && !F.Vaulting() && F.Perch==INDEX_NONE)
            F.RecoilTravel=(Center(F)-(I==Index?P.Origin():At)).GetSafeNormal2D()*320.;
        S.DamageFoe(I,M.Damage*Strength,M.Element,&P);
        if(Id==LastEmber && F.HP>0)
        {
            F.BurnDamage=FMath::Max(F.BurnDamage,12.f*Strength);
            F.Burn=FMath::Max(F.Burn,3.5f);
        }
    }
    ++P.RedlineBursts;
    P.RedlineDamage+=FMath::Max(0,P.Kit.DamageDone-Before);
    VMRedlineFX::Burst(P,Id,At,Paths);
    P.ForceNetUpdate();
}
}

const TCHAR* Name(int Id){return Spec(Id).Title;}
const TCHAR* Trigger(int Id){return Spec(Id).Action;}
const TCHAR* Benefit(int Id){return Spec(Id).Effect;}
uint32 Color(int Id){return Spec(Id).Tint;}

bool Valid(const FVMKit& K)
{
    if(!K.Redline)
        return !K.RedlineActive && !K.RedlineStop && !K.RedlinePrior && !K.RedlineRevision;
    return K.Redline>0 && K.Redline<=Count && K.RedlineStop>=1 && K.RedlineStop<=6 &&
        K.RedlinePrior>=0 && K.RedlinePrior<=Count && K.RedlineRevision>=0 && K.RedlineRevision<=32767;
}
void Reset(AVMPilot& P){P.RedlineState={};}
void Tick(AVMPilot& P,float Dt)
{
    auto& C=P.RedlineState;
    if(C.Room==INDEX_NONE || !P.HasAuthority()) return;
    if(!P.State || P.State->Run.Stage!=VM::Fight || P.Kit.HP<=0 || !P.Kit.Overclocked() ||
        C.Room!=P.State->Run.Serial){Reset(P);return;}
    C.Until=FMath::Max(0.f,C.Until-Dt);
}
void Arm(AVMPilot& P,int Module)
{
    if(!Live(P) || P.Kit.Redline!=Module || !Spec(Module).Charges) return;
    Current(P).Count=Spec(Module).Charges;
    P.ForceNetUpdate();
}
void Melee(AVMPilot& P,int Target)
{
    if(!Live(P) || P.Kit.Redline!=Faultbreaker || !P.State->Foes.IsValidIndex(Target) ||
        Current(P).Until>0) return;
    Release(P,Target);
}
void Shot(AVMPilot& P,int Target,bool Eye,bool Last)
{
    if(!Live(P)) return;
    const int Id=P.Kit.Redline;
    auto& C=Current(P);
    if(C.Until>0) return;
    // A direct hit counts as soon as the model can be shot. Only automatic
    // secondary targeting waits for the full spawn animation.
    if(!P.State->Foes.IsValidIndex(Target) || (Id==Deadeye && !Eye))
    {
        if(Id==Deadeye) C.Count=0;
        return;
    }
    if(Id==Faultbreaker || (Id==Deadeye && ++C.Count<3) ||
        (Id==LastEmber && !Last) || (Spec(Id).Charges && !C.Count)) return;
    Release(P,Target);
}
FString Status(const AVMPilot& P)
{
    const auto& C=P.RedlineState;
    const int Id=P.Kit.Redline;
    const bool Here=P.State && C.Room==P.State->Run.Serial;
    if(Here && C.Until>0) return FString::Printf(TEXT("%.1f s"),C.Until);
    const int Hits=Here?C.Count:0;
    if(Id==Deadeye) return FString::Printf(TEXT("Eyes  %d of 3"),Hits);
    if(Hits>0) return FString::Printf(TEXT("%d charged"),Hits);
    switch(Id)
    {
        case Splitstream:return TEXT("Dash to arm");
        case Faultbreaker:return TEXT("Melee ready");
        case LastEmber:return TEXT("Last round");
        case Rimeburst:return TEXT("Use ordnance");
        case SkyVolley:return TEXT("Use active");
        default:return TEXT("");
    }
}
}
