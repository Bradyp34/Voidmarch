#include "VMBlade.h"
#include "VMGame.h"
#include "VMMelee.h"

namespace VMBlade
{
namespace
{
// In VM::Blades order. Each art inherits the blade's damage element.
struct FBladeArt
{
    FInfo Card;
    float Damage;
    float Radius;
    int32 Limit;
};
constexpr FBladeArt Arts[]={
    {{TEXT("Reap"),TEXT("Gain 5 shield per enemy within 5 m, up to 20."),0xFF6046},100,500,8},
    {{TEXT("Aftershock"),TEXT("Push back enemies within 6 m and stun them for 1 second."),0xFFB343},155,600,8},
    {{TEXT("Live wire"),TEXT("Shock up to 5 enemies. Lightning jumps up to 6 m."),0x69BBFF},160,600,5},
    {{TEXT("Icefall"),TEXT("Freeze enemies within 5 m for 2 seconds."),0x7EF7FF},115,500,8},
    {{TEXT("Sever"),TEXT("Hit wounded foes harder. Execute non-bosses below 30% HP."),0xBC86FF},280,400,1}
};
static_assert(UE_ARRAY_COUNT(Arts)==UE_ARRAY_COUNT(VMMelee::Stats));

FVector ArtCenter(const FVMFoe& F)
{
    return F.Pos+FVector(0,0,(F.Type==0?42:100)*F.Size());
}

void Stagger(FVMFoe& F,float Duration)
{
    if(F.ControlLock>0) return;
    F.Freeze=FMath::Max(F.Freeze,Duration*(F.Boss?.25f:1.f));
    F.ControlLock=F.Freeze+(F.Boss?6.f:2.5f);
    F.Interrupt();
}

float SeverDamage(const FVMFoe& F,float Base,float Factor)
{
    const float Health=F.MaxHP>0?FMath::Clamp(F.HP/F.MaxHP,0.f,1.f):1.f;
    const float Damage=(Base+350.f*(1.f-Health))*Factor;
    if(F.Boss) return Damage*1.5f;
    // Leave kills, shield breaks and damage credit with DamageFoe. Even an
    // armored foe (83% damage) must lose all remaining HP on an execution.
    return Health<.3f?FMath::Max(Damage,1.25f*(F.HP+F.Shield)):Damage;
}
}

const FInfo& Info(int32 Blade)
{
    return Arts[uint32(Blade)<UE_ARRAY_COUNT(Arts)?Blade:0].Card;
}

void Release(AVMPilot& P,int32 Blade,int32 Primary,FVector At,float Factor,TArray<FVector>& Targets)
{
    Targets.Reset();
    if(!P.HasAuthority() || !P.State || P.Kit.HP<=0 || P.State->Run.Stage!=VM::Fight ||
        uint32(Blade)>=UE_ARRAY_COUNT(Arts) || !FMath::IsFinite(Factor) || Factor<=0) return;
    auto& S=*P.State;
    const auto& Art=Arts[Blade];
    TArray<int32,TInlineAllocator<8>> Hit;
    FVector From=At;
    while(Hit.Num()<Art.Limit)
    {
        // Keep the original victim first when it survived. A lethal swing
        // can still release its art from the fallen enemy's position.
        int32 Index=INDEX_NONE;
        double Best=DBL_MAX;
        for(int32 I=0;I<S.Foes.Num();++I)
        {
            const auto& Candidate=S.Foes[I];
            if(Candidate.HP<=0 || Hit.Contains(I)) continue;
            const FVector To=ArtCenter(Candidate);
            const double Distance=FVector::DistSquared(From,To);
            if(Distance>FMath::Square(Art.Radius) || (I!=Primary && Distance>=Best) || !S.Clear(From,To)) continue;
            Index=I;
            Best=Distance;
            if(I==Primary) break;
        }
        if(Index==INDEX_NONE) break;
        Hit.Add(Index);
        auto& F=S.Foes[Index];
        const FVector To=ArtCenter(F);
        Targets.Add(To);
        float Damage=Art.Damage*Factor;
        switch(Blade)
        {
        case 1:
            if(!F.Boss && !F.Vaulting() && F.Perch==INDEX_NONE)
            {
                // At the epicenter, send the struck enemy away from the pilot.
                const FVector Out=(To-P.GetActorLocation()).GetSafeNormal2D(UE_SMALL_NUMBER,FVector::ForwardVector);
                F.RecoilTravel=(To-At).GetSafeNormal2D(UE_SMALL_NUMBER,Out)*350.;
            }
            Stagger(F,1.f);
            break;
        case 2: From=To; break; // Every jump needs a new line of sight.
        case 3: Stagger(F,2.f); break;
        case 4: Damage=SeverDamage(F,Art.Damage,Factor); break;
        default: break;
        }
        S.DamageFoe(Index,Damage,VMMelee::Stats[Blade].Element,&P);
    }
    if(Blade==0 && !Hit.IsEmpty()) P.Kit.Shield(5.f*FMath::Min(Hit.Num(),4));
}
}
