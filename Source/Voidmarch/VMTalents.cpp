#include "VMTalents.h"
#include "VMGame.h"
#include "VMBuild.h"

namespace VMTalents
{
namespace
{
enum class EPath
{
    Untrained,
    Ramjet,Retort,Triage,Adrenaline,Tailwind,Crosswind,Flashpoint,Bellows,
    LongOrbit,Reclaimer,Repulsor,BorrowedLight,GridFault,SurgeReturn,Brittle,ColdSnap,
    HollowPoint,Veil,WideArc,Flourish,SharedRoots,SporeRing,Standoff,Rangefinder,
    MeshLink,Whiteout,LastStand,Redline
};

struct FPath
{
    EPath Id;
    const TCHAR* Name;
    const TCHAR* Benefit;
    float PerRank;
};

// Match VM::Ops. The number shown on a card uses the same units as the
// corresponding event hook. Ranks replace one another, never compound.
constexpr FPath Paths[][2]={
    {{EPath::Ramjet,TEXT("Ramjet"),TEXT("+@% damage within 4 m"),12},
     {EPath::Retort,TEXT("Retort"),TEXT("Taking a hit cuts tactical cooldown by @s"),1}},
    {{EPath::Triage,TEXT("Triage"),TEXT("Give @ extra shield to allies below half HP"),10},
     {EPath::Adrenaline,TEXT("Adrenaline"),TEXT("Your support casts grant +35% damage for @s"),1.2f}},
    {{EPath::Tailwind,TEXT("Tailwind"),TEXT("Weak hits grant +27% move speed for @s"),.7f},
     {EPath::Crosswind,TEXT("Crosswind"),TEXT("Using ordnance cuts tactical cooldown by @s"),1.5f}},
    {{EPath::Flashpoint,TEXT("Flashpoint"),TEXT("Heat kills erupt for @ damage in 3.5 m"),30},
     {EPath::Bellows,TEXT("Bellows"),TEXT("+@% damage to burning or poisoned targets"),8}},
    {{EPath::LongOrbit,TEXT("Long Orbit"),TEXT("Void hits slow for @s"),1},
     {EPath::Reclaimer,TEXT("Reclaimer"),TEXT("Killing slowed foes restores @s of ordnance"),1}},
    {{EPath::Repulsor,TEXT("Repulsor"),TEXT("Tactical blasts nearby foes for @ shock"),45},
     {EPath::BorrowedLight,TEXT("Borrowed Light"),TEXT("Break an enemy shield to gain @ shield"),8}},
    {{EPath::GridFault,TEXT("Grid Fault"),TEXT("Shield breaks burst for @ shock in 4 m"),35},
     {EPath::SurgeReturn,TEXT("Surge Return"),TEXT("Shock kills cut tactical cooldown by @s"),1.5f}},
    {{EPath::Brittle,TEXT("Brittle"),TEXT("+@% damage to slowed or frozen enemies"),10},
     {EPath::ColdSnap,TEXT("Cold Snap"),TEXT("Cold kills freeze nearby foes for up to @s"),.5f}},
    {{EPath::HollowPoint,TEXT("Hollow Point"),TEXT("Void kills refill @% of your magazine"),10},
     {EPath::Veil,TEXT("Veil"),TEXT("+@% damage while guard is active"),10}},
    {{EPath::WideArc,TEXT("Wide Arc"),TEXT("+@% melee impact radius"),15},
     {EPath::Flourish,TEXT("Flourish"),TEXT("Melee kills grant +35% damage for @s"),1}},
    {{EPath::SharedRoots,TEXT("Shared Roots"),TEXT("Kills give every standing pilot @ shield"),1},
     {EPath::SporeRing,TEXT("Spore Ring"),TEXT("Tactical deals @ extra toxin damage nearby"),40}},
    {{EPath::Standoff,TEXT("Standoff"),TEXT("+@% damage beyond 12 m"),9},
     {EPath::Rangefinder,TEXT("Rangefinder"),TEXT("Aimed weak kills cut tactical cooldown by @s"),1.5f}},
    {{EPath::MeshLink,TEXT("Mesh Link"),TEXT("Kills cut squad ordnance cooldowns by @s"),.3f},
     {EPath::Whiteout,TEXT("Whiteout"),TEXT("Tactical gains @ m of radius"),1}},
    {{EPath::LastStand,TEXT("Last Stand"),TEXT("Take @% less damage while below half HP"),7},
     {EPath::Redline,TEXT("Redline"),TEXT("+@% damage below 25% magazine capacity"),9}}
};
static_assert(UE_ARRAY_COUNT(Paths)==UE_ARRAY_COUNT(VM::Ops));

const FPath& Find(int Op,int Path)
{
    static constexpr FPath Missing{EPath::Untrained,TEXT("Untrained"),TEXT(""),0};
    return Op>=0 && Op<int(UE_ARRAY_COUNT(Paths)) && (Path==0 || Path==1)?Paths[Op][Path]:Missing;
}

struct FActive
{
    EPath Id;
    float Value;

    explicit FActive(const FVMKit& K,bool Other=false)
    {
        const auto& Path=Find(K.Op,Other?1-K.Path:K.Path);
        const bool Eligible=K.Rank>=1 && K.Rank<=3 && (!Other || VMBuild::Has(K,VMBuild::Class,4));
        Id=Eligible?Path.Id:EPath::Untrained;
        Value=Id==EPath::Untrained?0:Path.PerRank*(Other?1:K.Rank+int(VMBuild::Has(K,VMBuild::Class,3)));
    }
};

void Recharge(float& Timer,float Seconds)
{
    Timer=FMath::Max(0.f,Timer-Seconds);
}
}

const TCHAR* Name(int Op,int Path)
{
    return Find(Op,Path).Name;
}

FString Benefit(int Op,int Path,int Rank)
{
    const auto& Data=Find(Op,Path);
    if(Rank<1 || Rank>4) return FString();
    const float Value=Data.PerRank*Rank;
    const FString Number=FMath::IsNearlyEqual(Value,float(FMath::RoundToInt(Value)))?
        FString::FromInt(FMath::RoundToInt(Value)):FString::Printf(TEXT("%.1f"),Value);
    return FString(Data.Benefit).Replace(TEXT("@"),*Number);
}

float Hit(const AVMPilot& P,const FVMFoe& F,float Amount)
{
    for(const FActive A:{FActive(P.Kit),FActive(P.Kit,true)})
    {
        bool Boost=false;
        switch(A.Id)
        {
        case EPath::Ramjet: Boost=FVector::DistSquared(P.GetActorLocation(),F.Pos)<=400.*400.; break;
        case EPath::Bellows: Boost=F.Burn>0; break;
        case EPath::Brittle: Boost=F.Slow>0 || F.Freeze>0; break;
        case EPath::Veil: Boost=P.Guard>0; break;
        case EPath::Standoff: Boost=FVector::DistSquared(P.GetActorLocation(),F.Pos)>1200.*1200.; break;
        case EPath::Redline: Boost=P.Kit.Ammo*4<P.Kit.MaxAmmo(); break;
        default: break;
        }
        if(Boost) Amount*=1.f+A.Value*.01f;
    }
    return Amount;
}

static void ResolvePath(AVMPilot& P,FVMFoe& F,int Element,bool Critical,bool BrokeShield,const FActive& A)
{
    auto& K=P.Kit;
    if(K.HP<=0 || K.Rank<=0) return;
    const FVector Core=F.Pos+FVector(0,0,52*F.Size());
    // DamageFoe holds the proc guard here so a burst can kill, earn drops
    // and break other shields without starting a second burst.
    switch(A.Id)
    {
    case EPath::LongOrbit:
        if(Element==VM::Void) F.Slow=FMath::Max(F.Slow,A.Value);
        return;
    case EPath::Tailwind:
        if(Critical) P.Rush=FMath::Max(P.Rush,A.Value);
        return;
    case EPath::BorrowedLight:
        if(BrokeShield) K.Shield(A.Value);
        return;
    case EPath::GridFault:
        if(BrokeShield) P.State->Burst(Core,400,A.Value,VM::Shock,&P);
        return;
    default: break;
    }
    if(F.HP>0) return;
    switch(A.Id)
    {
    case EPath::Flashpoint:
        if(Element==VM::Heat) P.State->Burst(Core,350,A.Value,VM::Heat,&P);
        break;
    case EPath::Reclaimer:
        if(F.Slow>0) Recharge(P.Grenade,A.Value);
        break;
    case EPath::SurgeReturn:
        if(Element==VM::Shock) Recharge(P.Skill,A.Value);
        break;
    case EPath::ColdSnap:
        if(Element==VM::Cold)
        {
            P.State->FX(Core,Core,VM::Tints[VM::Cold],450,-1);
            for(auto& Other:P.State->Foes)
            {
                const FVector At=Other.Pos+FVector(0,0,52*Other.Size());
                if(Other.HP<=0 || FVector::DistSquared(Core,At)>450.*450. || !P.State->Clear(Core,At)) continue;
                Other.Freeze=FMath::Max(Other.Freeze,A.Value*(Other.Boss?.2f:1.f));
            }
        }
        break;
    case EPath::HollowPoint:
        if(Element==VM::Void) K.Ammo=FMath::Min(K.MaxAmmo(),K.Ammo+FMath::CeilToInt(K.MaxAmmo()*A.Value/100.f));
        break;
    case EPath::Flourish:
        if(P.IsMelee) P.Buff=FMath::Max(P.Buff,A.Value);
        break;
    case EPath::SharedRoots:
        for(auto* Member:P.State->Team()) if(Member->Kit.HP>0) Member->Kit.Shield(A.Value);
        break;
    case EPath::Rangefinder:
        if(Critical && P.Scoped) Recharge(P.Skill,A.Value);
        break;
    case EPath::MeshLink:
        for(auto* Member:P.State->Team()) if(Member->Kit.HP>0) Recharge(Member->Grenade,A.Value);
        break;
    default: break;
    }
}

void Resolve(AVMPilot& P,FVMFoe& F,int Element,bool Critical,bool BrokeShield)
{
    ResolvePath(P,F,Element,Critical,BrokeShield,FActive(P.Kit));
    if(VMBuild::Has(P.Kit,VMBuild::Class,4)) ResolvePath(P,F,Element,Critical,BrokeShield,FActive(P.Kit,true));
}
float Wound(AVMPilot& P,float Damage)
{
    float Refund=0;
    for(const FActive A:{FActive(P.Kit),FActive(P.Kit,true)})
    {
        if(A.Id==EPath::Retort) Refund=A.Value;
        if(A.Id==EPath::LastStand && P.Kit.HP<P.Kit.MaxHP()*.5f) Damage*=1-A.Value*.01f;
    }
    if(Refund>0 && Damage>P.Kit.Barrier) Recharge(P.Skill,Refund);
    return Damage;
}

void Shield(const FVMKit& Caster,AVMPilot& Target,float Amount)
{
    if(Target.Kit.HP<=0) return;
    for(const FActive A:{FActive(Caster),FActive(Caster,true)})
    {
        if(A.Id==EPath::Triage && Target.Kit.HP<Target.Kit.MaxHP()*.5f) Amount+=A.Value;
        if(A.Id==EPath::Adrenaline) Target.Buff=FMath::Max(Target.Buff,A.Value);
    }
    Target.Kit.Shield(Amount);
}

float MeleeRadius(const FVMKit& K,float Radius)
{
    for(const FActive A:{FActive(K),FActive(K,true)})
        if(A.Id==EPath::WideArc) return Radius*(1.f+A.Value*.01f);
    return Radius;
}

float TacticalRadius(const FVMKit& K,float Radius)
{
    for(const FActive A:{FActive(K),FActive(K,true)})
        if(A.Id==EPath::Whiteout) return Radius+100*A.Value;
    return Radius;
}

void Ordnance(AVMPilot& P)
{
    for(const FActive A:{FActive(P.Kit),FActive(P.Kit,true)})
        if(A.Id==EPath::Crosswind) Recharge(P.Skill,A.Value);
}

void Tactical(AVMPilot& P)
{
    for(const FActive A:{FActive(P.Kit),FActive(P.Kit,true)})
        switch(A.Id)
        {
        case EPath::Repulsor: P.State->Burst(P.Origin(),520,A.Value,VM::Shock,&P); break;
        case EPath::SporeRing: P.State->Burst(P.Origin(),580,A.Value,VM::Toxic,&P); break;
        default: break;
        }
}

#if !UE_BUILD_SHIPPING
// One inactive control plus each rank. Trigger the actual damage, melee,
// tactical and shield paths, and check observable results independently.
bool Test(AVMState* S,AVMPilot* P)
{
    if(!S || !P || !S->Test || !S->HasAuthority() || S->GetNetMode()!=NM_Standalone ||
       P->State!=S || S->Team().Num()!=1) return false;
    TGuardValue<FVMKit> Original(P->Kit,FVMKit());
    TGuardValue<FVMRun> SavedRun(S->Run,S->Run);
    TGuardValue<FVMLevel> Level(S->Level,FVMLevel());
    TGuardValue<TArray<FVMFoe>> Enemies(S->Foes,{});
    TGuardValue<TArray<FVMEffect>> Effects(S->Effects,{});
    TGuardValue<TArray<VMAbility::FMarker>> Markers(S->Markers,{});
    TGuardValue<int32> Events(S->AbilityEvents,0),Mask(S->AbilityMask,0),Power(P->CastPower,0),Cue(P->CueId,-1);
    TGuardValue<FVector> Point(P->CuePoint,FVector::ZeroVector);
    TGuardValue<float> CueTime(P->CueTime,0),Volume(P->Volume,0),Harm(P->Harm,0),Mark(P->HitMark,0),Shown(P->ShownDamage,0);
    TGuardValue<float> Reload(P->Reload,0),Cast(P->TacticalTime,0),Throw(P->ThrowTime,0),Swing(P->Swing,0);
    TGuardValue<float> Energy(P->Energy,1);
    TGuardValue<float> Buff(P->Buff,0),Guard(P->Guard,0),Rush(P->Rush,0),Grenade(P->Grenade,0),Skill(P->Skill,0);
    TGuardValue<bool> Crit(P->Crit,false),Scope(P->Scoped,false),Melee(P->IsMelee,false),Proc(P->Proc,false),Shot(P->FirstShot,false);
    S->Run.Stage=VM::Fight;
    S->Run.Leg=4; // Suppress randomly rolled floor drops.
    S->Run.Remaining=500;
    const FVector Eye=P->Origin(),Axis=FVector::ForwardVector;
    int Checks=0,Failures=0;
    for(int Op=0;Op<int(UE_ARRAY_COUNT(Paths));++Op)
    for(int Branch=0;Branch<2;++Branch)
    for(int R=0;R<=3;++R)
    {
        auto& K=P->Kit;
        K=FVMKit();
        K.Op=Op; K.Path=Branch; K.Rank=R; K.HP=30; K.Ammo=1;
        P->Guard=P->Swing=P->ThrowTime=P->TacticalTime=P->Buff=P->Rush=0;
        P->Skill=P->Grenade=15;
        P->Scoped=false;
        S->Foes.Reset();
        S->Foes.AddDefaulted(2);
        auto& F=S->Foes[0];
        auto& Other=S->Foes[1];
        F.Pos=Eye+Axis*200-FVector(0,0,42);
        Other.Pos=F.Pos+FVector(0,0,10);
        F.HP=Other.HP=F.MaxHP=Other.MaxHP=500;
        auto HitTarget=[&](int Element=VM::Kinetic,bool Weak=false)
        {
            S->DamageFoe(0,100,Element,P,Weak);
        };
        auto CastTactical=[&]()
        {
            P->Skill=0;
            P->UseSkill(4,Axis);
        };
        auto Check=[&](float Actual,float Expected)
        {
            ++Checks;
            if(FMath::Abs(Actual-Expected)<.01f) return;
            ++Failures;
            UE_LOG(LogTemp,Error,TEXT("VM TALENT FAIL op=%d path=%s rank=%d actual=%.2f expected=%.2f"),
                Op,Name(Op,Branch),R,Actual,Expected);
        };
        if(R>0)
        {
            const FString Text=Benefit(Op,Branch,R);
            Check(float(!Text.IsEmpty() && Text.Len()<=55 && Text!=Benefit(Op,Branch,R-1)),1);
        }
        switch(Paths[Op][Branch].Id)
        {
        case EPath::Ramjet:
            HitTarget(); Check(F.HP,400-12*R); break;
        case EPath::Retort:
            K.Shield(20);
            P->Wound(20); Check(P->Skill,15); Check(K.HP,30);
            P->Guard=0;
            P->Wound(20); Check(P->Skill,15-R); break;
        case EPath::Triage:
        case EPath::Adrenaline:
            K.HP=10; K.Power=7; P->Grenade=0;
            P->UseSkill(3,Axis);
            Check(K.HP,10); Check(K.Barrier,36+(Branch?0:10*R));
            Check(P->Buff,Branch?1.2f*R:0.f);
            break;
        case EPath::Tailwind:
            HitTarget(VM::Shock,true); Check(P->Rush,.7f*R); break;
        case EPath::Crosswind:
            K.Power=7; P->Grenade=0;
            P->UseSkill(3,Axis); Check(P->Skill,15-1.5f*R); break;
        case EPath::Flashpoint:
            F.HP=1; HitTarget(VM::Heat); Check(Other.HP,500-30*R*1.35f*1.41f); break;
        case EPath::Bellows:
            F.Burn=2; HitTarget(); Check(F.HP,400-8*R); break;
        case EPath::LongOrbit:
            HitTarget(VM::Void); Check(F.Slow,R?float(R):.44f); break;
        case EPath::Reclaimer:
            F.HP=1; HitTarget(VM::Void); Check(P->Grenade,15-R); break;
        case EPath::Repulsor:
            F.Pos=Eye-FVector(0,0,42); CastTactical(); Check(F.HP,500-45*R); break;
        case EPath::BorrowedLight:
            F.Shield=1; HitTarget(); HitTarget(); Check(K.HP,30); Check(K.Barrier,8*R); break;
        case EPath::GridFault:
            F.Shield=1; Other.Shield=3.5f; HitTarget();
            // Breaking a second shield must not trigger a third hit.
            Check(Other.HP,R?501-35*R:500); break;
        case EPath::SurgeReturn:
            F.HP=1; HitTarget(VM::Shock); Check(P->Skill,15-1.5f*R); break;
        case EPath::Brittle:
            F.Slow=2; HitTarget(); Check(F.HP,400-10*R); break;
        case EPath::ColdSnap:
            F.HP=1; HitTarget(VM::Cold); Check(Other.Freeze,.5f*R); break;
        case EPath::HollowPoint:
            K.Gun=4; K.Ammo=0; F.HP=1; HitTarget(VM::Void);
            Check(K.Ammo,FMath::CeilToInt(6.4f*R)); break;
        case EPath::Veil:
            P->Guard=1; HitTarget(); Check(F.HP,400-10*R); break;
        case EPath::WideArc:
        case EPath::Whiteout:
        {
            const bool Blade=Op==9;
            const float Radius=Blade?163*(1+.15f*R):860+100*R;
            const FVector Center=Blade?Eye+Axis*129-FVector(0,0,38):Eye;
            F.Pos=Center+Axis*(Radius+40)-FVector(0,0,42);
            Other.Pos=F.Pos+Axis*10;
            if(Blade) P->UseSkill(2,Axis); else CastTactical();
            Check(float(F.HP<500),1);
            Check(Other.HP,500);
            break;
        }
        case EPath::Flourish:
            F.HP=1; P->UseSkill(2,Axis); Check(P->Buff,R); break;
        case EPath::SharedRoots:
            F.HP=1; HitTarget(); Check(K.HP,30); Check(K.Barrier,3+R); break;
        case EPath::SporeRing:
            F.Pos=Eye-FVector(0,0,42); CastTactical(); Check(F.HP,410-40*R); break;
        case EPath::Standoff:
            F.Pos=Eye+Axis*1400; HitTarget(); Check(F.HP,400-9*R); break;
        case EPath::Rangefinder:
            P->Scoped=true; F.HP=1; HitTarget(VM::Kinetic,true); Check(P->Skill,15-1.5f*R); break;
        case EPath::MeshLink:
            F.HP=1; HitTarget(); Check(P->Grenade,15-.3f*R); break;
        case EPath::LastStand:
            P->Wound(20); Check(K.HP,30-20*.84f*(1-.07f*R)); break;
        case EPath::Redline:
            HitTarget(); Check(F.HP,400-9*R); break;
        default:
            Check(0,1); break;
        }
        for(auto& FX:S->Effects) if(auto* Actor=FX.Actor.Get()) Actor->Destroy();
        for(auto& M:S->Markers) if(auto* Actor=M.Actor.Get()) Actor->Destroy();
        S->Effects.Reset();
        S->Markers.Reset();
    }
    for(int Op=0;Op<int(UE_ARRAY_COUNT(Paths));++Op) for(int Branch=0;Branch<2;++Branch)
    {
        FVMKit Probe;
        Probe.Op=Op;Probe.Path=Branch;Probe.Rank=3;
        Probe.Growth.Init(0,VMBuild::Class+1);
        Probe.Growth[VMBuild::Class]=11;
        if(FActive(Probe).Value!=Find(Op,Branch).PerRank*4 || FActive(Probe,true).Id!=EPath::Untrained) ++Failures;
        Probe.Growth[VMBuild::Class]=19;
        if(FActive(Probe).Value!=Find(Op,Branch).PerRank*3 || FActive(Probe,true).Id!=Find(Op,1-Branch).Id ||
            FActive(Probe,true).Value!=Find(Op,1-Branch).PerRank) ++Failures;
        Checks+=2;
    }
    UE_LOG(LogTemp,Display,TEXT("VM TALENT paths=%d checks=%d errors=%d"),int(UE_ARRAY_COUNT(Paths))*2,Checks,Failures);
    return Failures==0;
}
#endif
}
