#include "VMCore.h"
#include "VMGame.h"
#include "VMTalents.h"

namespace VMCore
{
namespace
{
// Same order and damage elements as VM::Powers. Radii are in cm. A core
// captures its damage multiplier at cast time, before either player can swap.
struct FPower
{
    FInfo Card;
    float Damage;
    int32 Limit;
};
constexpr FPower Powers[]={
    {{TEXT("Shrapnel"),TEXT("Hit up to 5 foes within 8 m for 180 base damage each."),0xFFB068,800},180,5},
    {{TEXT("Arc relay"),TEXT("Shock up to 5 foes. 120 base damage, 6 m per jump."),0xFFE46A,600},120,5},
    {{TEXT("Firebreak"),TEXT("Ignite foes within 6 m and push them back 2.5 m."),0xFF733F,600},105,8},
    {{TEXT("Ice splinters"),TEXT("110 base cold damage in 6 m. Double if slowed or frozen."),0x83F3FF,600},110,8},
    {{TEXT("Stranglethorn"),TEXT("Poison foes within 6 m. Stop them moving for 2 s."),0xABF345,600},95,8},
    {{TEXT("Undertow"),TEXT("Pull enemies within 8 m toward the blast."),0x9F81FF,800},85,8},
    {{TEXT("Rift tap"),TEXT("Up to 5 foes in 7 m. Each hit cuts skill cooldown by 1 s."),0xF29CFF,700},100,5},
    {{TEXT("Sanctuary"),TEXT("Heal allies within 12 m for 24+ HP. Guard them for 2 s."),0x72FFC0,1200},0,8},
    {{TEXT("Whiteout"),TEXT("Freeze enemies within 7 m for 2 s."),0x75B7FF,700},75,8},
    {{TEXT("Repulsor"),TEXT("Scatter enemies within 7 m and stun them for 0.8 s."),0xCA84FF,700},100,8},
    {{TEXT("Storm nail"),TEXT("390 base shock damage to 1 foe in 10 m. Shields first."),0xFFCE50,1000},390,1},
    {{TEXT("Flashpoint"),TEXT("120 base fire damage in 7 m. Double if already burning."),0xFF9442,700},120,8}
};
static_assert(UE_ARRAY_COUNT(Powers)==UE_ARRAY_COUNT(VM::Powers));

FVector Center(const FVMFoe& F)
{
    return F.Pos+FVector(0,0,(F.Type==0?42:100)*F.Size());
}

void Restrain(FVMFoe& F,float Seconds,bool Root)
{
    if(F.ControlLock>0) return;
    float& Timer=Root?F.RootTime:F.Freeze;
    Timer=FMath::Max(Timer,Seconds*(F.Boss?.25f:1.f));
    F.ControlLock=Timer+(F.Boss?6.f:2.5f);
    if(!Root) F.Interrupt();
}

void Impulse(FVMFoe& F,const FVector& At,const AVMPilot& Shooter,double Travel)
{
    if(F.Boss || F.Vaulting() || F.Perch!=INDEX_NONE) return;
    const FVector Out=F.Pos-At;
    // Pull up to the center, never through it. The ordinary AI movement
    // sweep handles walls, elevation and recovery in the range as well.
    if(Travel<0)
    {
        if(Out.Size2D()<=75.) return;
        Travel=FMath::Max(Travel,75.-Out.Size2D());
    }
    const FVector Forward=(F.Pos-Shooter.GetActorLocation()).GetSafeNormal2D(UE_SMALL_NUMBER,FVector::ForwardVector);
    F.RecoilTravel=Out.GetSafeNormal2D(UE_SMALL_NUMBER,Forward)*Travel;
}

// Pick each body once. Only Arc relay can turn a corner, and every jump
// must have a clear shot from its predecessor, even on a lethal hit.
int32 Next(const AVMState& S,const FVector& From,const FVMCore& Core,const TArray<int32,TInlineAllocator<8>>& Hit)
{
    const float RangeSq=FMath::Square(Powers[Core.Id].Card.Radius);
    int32 Best=INDEX_NONE;
    double Score=DBL_MAX;
    for(int32 I=0;I<S.Foes.Num();++I)
    {
        const auto& F=S.Foes[I];
        if(F.HP<=0 || Hit.Contains(I)) continue;
        const FVector To=Center(F);
        const double Distance=FVector::DistSquared(From,To);
        if(Distance>RangeSq) continue;
        const double Rank=Distance+(Core.Id==10 && F.Shield<=0?RangeSq+1.:0.);
        if(Rank>=Score || !S.Clear(From,To)) continue;
        Score=Rank;
        Best=I;
    }
    return Best;
}
}

const FInfo& Info(int32 Id)
{
    return Powers[uint32(Id)<UE_ARRAY_COUNT(Powers)?Id:0].Card;
}

void Release(AVMPilot& Owner,AVMPilot& Shooter,const FVMCore& Core,TArray<FVector>& Targets)
{
    Targets.Reset();
    if(!Owner.HasAuthority() || !Owner.State || Shooter.State!=Owner.State || Shooter.Kit.HP<=0 ||
        Owner.State->Run.Stage!=VM::Fight || uint32(Core.Id)>=UE_ARRAY_COUNT(Powers)) return;
    auto& S=*Owner.State;
    const auto& Power=Powers[Core.Id];
    if(Core.Id==7)
    {
        for(auto* Ally:S.Team())
        {
            const FVector To=Ally->GetActorLocation();
            if(Ally->Kit.HP<=0 || FVector::DistSquared(Core.At,To)>FMath::Square(Power.Card.Radius) ||
                !S.Clear(Core.At,To)) continue;
            VMTalents::Heal(Owner.Kit,*Ally,24.f*Core.Factor);
            Ally->Guard=FMath::Max(Ally->Guard,2.f);
            Targets.Add(To);
            if(Targets.Num()>=Power.Limit) break;
        }
        return;
    }

    TArray<int32,TInlineAllocator<8>> Hit;
    FVector From=Core.At;
    while(Hit.Num()<Power.Limit)
    {
        const int32 Index=Next(S,From,Core,Hit);
        if(Index==INDEX_NONE) break;
        Hit.Add(Index);
        auto& F=S.Foes[Index];
        const FVector To=Center(F);
        Targets.Add(To);
        float Damage=Power.Damage*Core.Factor;
        // Read the old elemental state before DamageFoe applies a fresh mark.
        switch(Core.Id)
        {
        case 1: From=To; break;
        case 2: Impulse(F,Core.At,Shooter,250); break;
        case 3: if(F.Slow>0 || F.Freeze>0) Damage*=2; break;
        case 4: Restrain(F,2,true); break;
        case 5: Impulse(F,Core.At,Shooter,-520); break;
        case 8: Restrain(F,2,false); break;
        case 9:
            Impulse(F,Core.At,Shooter,350);
            Restrain(F,.8f,false);
            break;
        case 11: if(F.Burn>0 && (F.ElementMarks&3)==1) Damage*=2; break;
        default: break;
        }
        S.DamageFoe(Index,Damage,VM::PowerElements[Core.Id],&Owner);
    }
    if(Core.Id==6 && !Hit.IsEmpty())
    {
        const float Refund=float(Hit.Num());
        if(Owner.Kit.HP>0) Owner.Skill=FMath::Max(0.f,Owner.Skill-Refund);
        if(&Shooter!=&Owner) Shooter.Skill=FMath::Max(0.f,Shooter.Skill-Refund);
    }
}
}
