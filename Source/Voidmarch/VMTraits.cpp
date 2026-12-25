#include "VMTraits.h"
#include "VMGame.h"

namespace VMTraits
{
const TCHAR* Description(int32 Op)
{
    static constexpr const TCHAR* Options[]={
        TEXT("Counterfire   /   1.4s overdrive when hurt"),
        TEXT("Vital signs   /   weak point kills grant 4 squad shield"),
        TEXT("Second wind   /   +16% damage below 40% stamina"),
        TEXT("Kiln   /   fire kills refund 1.25s of ordnance"),
        TEXT("Crossfade   /   +30% void damage vs burning or chilled foes"),
        TEXT("Bulwark   /   guard lasts 0.8s after a hit"),
        TEXT("Feedback   /   shield breaks refund 2s of both abilities"),
        TEXT("Permafrost   /   weak hits root slowed non-bosses for 1s"),
        TEXT("Eclipse   /   +28% vs unshielded foes below 30% HP"),
        TEXT("Blade dance   /   melee hits grant +27% speed for 1.5s"),
        TEXT("Pollinate   /   toxin kills slow nearby foes for 2s"),
        TEXT("Ambush   /   +28% weak point damage on the first round"),
        TEXT("Conduit   /   every fourth kill cuts squad tactical timers by 2s"),
        TEXT("Reserve plate   /   34% less damage while reloading")
    };
    static_assert(UE_ARRAY_COUNT(Options)==UE_ARRAY_COUNT(VM::Ops));
    return Options[FMath::Clamp(Op,0,int32(UE_ARRAY_COUNT(Options))-1)];
}

// Sample prior status and shield state before the attack adds its own marks.
// FirstShot belongs to this trigger pull, including its pellets and pierces.
float Hit(const AVMPilot& P,const FVMFoe& F,float Damage,int32 Element,bool Critical)
{
    if(P.Kit.Trait!=1 || P.Kit.HP<=0 || P.Proc) return Damage;
    switch(P.Kit.Op)
    {
    case 2: if(P.Energy<.4f) return Damage*1.16f; break;
    case 4:
        if(Element==VM::Void && ((F.Burn>0 && (F.ElementMarks&1)) || (F.Slow>0 && (F.ElementMarks&4))))
            return Damage*1.30f;
        break;
    case 8: if(F.Shield<=0 && F.HP*10.f<F.MaxHP*3.f) return Damage*1.28f; break;
    case 11: if(P.FirstShot && Critical) return Damage*1.28f; break;
    }
    return Damage;
}

// Never use DamageFoe or Burst here. These effects resolve once for the
// original attack and cannot chain through talent and relic explosions.
void Resolve(AVMPilot& P,FVMFoe& F,int32 Element,bool Critical,bool BrokeShield)
{
    const auto& K=P.Kit;
    if(K.Trait!=1 || K.HP<=0 || P.Proc) return;
    const bool Kill=F.HP<=0;
    auto Refund=[](float& Cooldown,float Seconds){Cooldown=FMath::Max(0.f,Cooldown-Seconds);};
    switch(K.Op)
    {
    case 1:
        if(Kill && Critical)
            for(auto* Mate:P.State->Team()) if(Mate->Kit.HP>0) Mate->Kit.Shield(4);
        break;
    case 3:
        if(Kill && Element==VM::Heat) Refund(P.Grenade,1.25f);
        break;
    case 6:
        if(BrokeShield)
        {
            Refund(P.Skill,2);
            Refund(P.Grenade,2);
        }
        break;
    case 7:
        if(Critical && !Kill && F.Slow>0 && !F.Boss && F.ControlLock<=0)
        {
            F.RootTime=FMath::Max(1.f,F.RootTime);
            F.ControlLock=F.RootTime+2.5f;
        }
        break;
    case 9:
        if(P.IsMelee) P.Rush=FMath::Max(1.5f,P.Rush);
        break;
    case 10:
        if(Kill && Element==VM::Toxic)
        {
            const FVector Source=F.Pos+FVector(0,0,52*F.Size());
            for(auto& Other:P.State->Foes)
            {
                const FVector Target=Other.Pos+FVector(0,0,52*Other.Size());
                if(Other.HP<=0 || FVector::DistSquared(Source,Target)>500.*500. ||
                    !P.State->Clear(Source,Target)) continue;
                Other.Slow=FMath::Max(Other.Slow,Other.Boss?.4f:2.f);
            }
        }
        break;
    case 12:
        if(Kill && K.Frags>0 && K.Frags%4==0)
            for(auto* Mate:P.State->Team()) if(Mate->Kit.HP>0) Refund(Mate->Skill,2);
        break;
    }
}

float Incoming(const AVMPilot& P,float Damage)
{
    const auto& K=P.Kit;
    if(!K.Trait && (K.Op==0 || K.Op==5 || K.Op==13)) return Damage*.84f;
    if(K.Trait==1 && K.Op==13 && P.Reload>0) return Damage*.66f;
    return Damage;
}

void Injured(AVMPilot& P)
{
    if(P.Kit.Trait!=1 || P.Kit.HP<=0) return;
    if(P.Kit.Op==0) P.Buff=FMath::Max(P.Buff,1.4f);
    if(P.Kit.Op==5) P.Guard=FMath::Max(P.Guard,.8f);
}
}
