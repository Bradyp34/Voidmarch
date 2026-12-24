#include "VMRange.h"
#include "VMMove.h"
#include "VMObjective.h"
#include "VMesh.h"
#include "VMHit.h"
#include "Misc/App.h"
#include "GameFramework/PlayerController.h"

namespace VMRange
{
namespace
{
struct FLane
{
    int32 Forward,Side,Type;
    float Health,Shield;
};

// Inside the guaranteed clear deployment apron. The right group is close
// enough to share a blast. The caster and bulwark are outside that radius.
constexpr FLane Lanes[]={
    {1100,   0,2,840,180},
    { 800,-335,1,960,  0},
    { 870, 163,0,245,  0},
    { 795, 276,0,245,  0},
    { 845, 428,0,245,  0}
};
constexpr int32 Targets=UE_ARRAY_COUNT(Lanes);
constexpr float RespawnSeconds=1.4f;
constexpr FLane BladeLanes[]={
    {1100,0,2,1280,0}, {390,-445,1,2600,0},
    {875,167,0,630,0}, {870,-164,0,630,0}, {1090,437,0,630,0}
};
static_assert(UE_ARRAY_COUNT(BladeLanes)==Targets);
const FLane& LaneFor(const AVMState& S,int32 Id)
{
    return VMBlade::Practice(S)?BladeLanes[Id]:Lanes[Id];
}

void Restore(AVMState& S,int32 Id)
{
    const auto& Lane=LaneFor(S,Id);
    auto& F=S.Foes[Id];
    // Replacements get a fresh identity so an old skill or tracer can't
    // transfer a primed status to a different life in the same lane.
    const int32 Generation=F.Reinforcement+1;
    F=FVMFoe();
    F.Reinforcement=Generation;
    F.Type=Lane.Type;
    F.Variant=Id*3+1;
    F.Pos=S.Level.Start+FVector(Lane.Forward,Lane.Side,0);
    F.Pos.Z=S.Level.Floor(F.Pos);
    F.HP=F.MaxHP=Lane.Health;
    F.Shield=F.MaxShield=Lane.Shield;
    F.Arrival=1;
    F.Wait=RespawnSeconds;
    F.Yaw=float((S.Level.Start-F.Pos).Rotation().Yaw);
}

// Recessed lane lights, index marks and split-ring target pads. Cosmetic
// geometry is attached to the generated arena and never blocks a live shot.
void LanesArt(AVMState& S)
{
    if(!S.Arena.IsValid() || !FApp::CanEverRender()) return;
    FVMesh Art;
    const FVector Origin=S.Level.Start;
    constexpr uint32 Dark=0x162738,Cyan=0xff6ceeff,Amber=0xffffac3b,Green=0xff89f7ab;
    for(int I=0;I<Targets;++I)
    {
        const FLane& Lane=LaneFor(S,I);
        const uint32 C=Lane.Shield>0?Cyan:Lane.Type==1?Amber:Green;
        const FVector Pad=S.Foes[I].Pos+FVector(0,0,2.2);
        const double Radius=Lane.Type==0?54.:90.;
        Art.Tube(Pad-FVector(0,0,2),Pad,Radius+4,Radius,Dark,24);
        Art.Tube(Pad,Pad+FVector(0,0,.5),Radius*.78,Radius*.78,0x385067,24);
        for(int J=0;J<24;++J)
        {
            if(J%6==0) continue;
            auto Rim=[&](int N){
                const float Angle=N*UE_TWO_PI/24;
                return Pad+FVector(FMath::Cos(Angle)*Radius*.91,FMath::Sin(Angle)*Radius*.91,1);
            };
            Art.Tube(Rim(J),Rim(J+1),2.f,2.f,C,5);
        }
        const FVector Along=(Pad-Origin).GetSafeNormal2D();
        for(double Dist=223;Dist<Lane.Forward-Radius-45;Dist+=72)
        {
            const FVector Base=Origin+Along*Dist+FVector(0,0,1.4);
            Art.Box(Base,FVector(45,9,1.1),Dark,Along.Rotation());
            Art.Box(Base+FVector(0,0,.8),FVector(40,3,.7),C,Along.Rotation());
        }
    }
    for(double Side:{-1.,1.})
    {
        const FVector At=Origin+FVector(154,Side*247,2);
        Art.Box(At,FVector(18,462,1.7),Dark);
        Art.Box(At+FVector(0,0,1),FVector(4,454,.7),Cyan);
        for(int J=0;J<11;++J)
            Art.Box(At+FVector(-14,Side*(J-5)*41,0),FVector(19,8,1),Dark,FRotator(0,Side*26,0));
    }
    Art.Attach(S.Arena->GetRootComponent(),false);
}
}

bool Enabled(const AVMState& S)
{
    static const bool Requested=FParse::Param(FCommandLine::Get(),TEXT("VMRange"));
    return Requested && VMObjective::Tour(&S);
}

bool Active(const AVMState& S)
{
    return Enabled(S) && S.Run.Stage==VM::Fight;
}

void Start(AVMState& S)
{
    if(!Enabled(S) || !S.HasAuthority()) return;
    S.Run.Seed=100002;
    S.SetRoom(1,1,false);
    S.Drops.Reset();
    S.Pending=S.OpeningBudget=0;
    S.Run.Remaining=Targets;
    S.Run.WaveBand=3;
    S.Foes.SetNum(Targets);
    for(auto* P:S.Team()) Select(*P,VMCore::Practice(S) || VMBlade::Practice(S)?0:P->Kit.Gun);
    LanesArt(S);
}

bool Select(AVMPilot& P,int32 Gun)
{
    if(!P.State || !Active(*P.State) || !P.HasAuthority() || Gun<0) return false;
    auto& S=*P.State;
    const bool Lab=VMCore::Practice(S);
    const bool Blade=VMBlade::Practice(S);
    if(Gun>=int32(Blade?UE_ARRAY_COUNT(VM::Blades):Lab?UE_ARRAY_COUNT(VM::Powers):UE_ARRAY_COUNT(VM::Guns))) return false;
    if(S.Foes.Num()!=Targets) return false;
    // Don't let a previous pellet, throw or poison tick affect a comparison.
    for(auto& Shot:S.Thrown) if(Shot.Visual.IsValid()) Shot.Visual->Destroy();
    S.Thrown.Reset();
    for(int I=0;I<Targets;++I) Restore(S,I);
    auto& K=P.Kit;
    VMCore::Reset(P);
    VMBlade::Reset(P);
    P.RangeParries=P.RangeArts=0;
    P.RangeCast=.35f;
    if(Blade)
    {
        K.Blade=Gun;
        K.HP=Gun==0?K.MaxHP()*.65f:K.MaxHP();
        FRandomStream Seed(7501+Gun);
        K.BladeRoll=P.RangeTraits?FVMRoll::Make(Seed,VMGear::Melee,Gun,1):FVMRoll{};
    }
    if(Lab)
    {
        K.Power=Gun;
        K.HP=Gun==7?K.MaxHP()*.4f:K.MaxHP();
        P.Guard=0;
        FRandomStream Seed(4901+Gun);
        K.PowerRoll=P.RangeTraits?FVMRoll::Make(Seed,VMGear::Ordnance,Gun,1):FVMRoll{};
        P.CastPower=Gun;
    }
    K.Gun=Lab || Blade?0:Gun;
    K.GunRoll=FVMRoll();
    K.Mod=K.Tier=K.Money=0;
    K.Ammo=K.MaxAmmo();
    K.Shots=K.DamageDone=K.WeakHits=0;
    K.Output={};
    P.RangeDamage=0;
    P.Reload=P.FireTimer=P.LocalDelay=P.Swing=P.ThrowTime=P.TacticalTime=0;
    P.DashCooldown=P.Grenade=P.Skill=P.Buff=P.Rush=P.Kick=P.HitMark=P.CueTime=0;
    P.Crit=P.HeldTrigger=false;
    P.PendingSpell=INDEX_NONE;
    P.NextReaction=0;
    P.LastReaction=INDEX_NONE;
    VMHit::Reset(P);
    VMWeaponTrait::Reset(P);
    P.Recoil={};
    P.HipSpread={};
    return true;
}

bool Input(AVMPilot& P,APlayerController& PC)
{
    if(!P.State || !Active(*P.State) || P.Screen!=VM::None) return false;
    auto Pressed=[&](FKey Key)
    {
        return Key.IsValid() && !(P.WaitNeutral && Key.IsGamepadKey()) && PC.WasInputKeyJustPressed(Key);
    };
    auto FreeKey=[&](FKey Key)
    {
        return !(Key.IsGamepadKey()?P.PadBinds:P.Binds).Contains(Key) && Pressed(Key);
    };
    const bool Lab=VMCore::Practice(*P.State);
    const bool Blade=VMBlade::Practice(*P.State);
    const int Index=Blade?P.Kit.Blade:Lab?P.Kit.Power:P.Kit.Gun;
    if(Pressed(P.Binds[VM::PackKey]) || Pressed(P.PadBinds[VM::PackKey]) || FreeKey(EKeys::T))
    {
        P.RangeTraits=!P.RangeTraits;
        Select(P,Index);
        P.State->Sound(P.RangeTraits?7:6,.3f);
        return true;
    }
    if(Pressed(P.Binds[VM::UseKey]) || Pressed(P.PadBinds[VM::UseKey]))
    {
        P.State->Place(&P,0);
        Select(P,Index);
        P.State->Sound(7,.3f);
        return true;
    }
    const bool Next=Pressed(EKeys::MouseScrollDown) || FreeKey(EKeys::Right) || FreeKey(EKeys::Gamepad_DPad_Right);
    const bool Prev=Pressed(EKeys::MouseScrollUp) || FreeKey(EKeys::Left) || FreeKey(EKeys::Gamepad_DPad_Left);
    if(Next==Prev) return false;
    const int Count=Blade?UE_ARRAY_COUNT(VM::Blades):Lab?UE_ARRAY_COUNT(VM::Powers):UE_ARRAY_COUNT(VM::Guns);
    if(!Select(P,(Index+Count+(Next?1:-1))%Count)) return false;
    P.State->Sound(6,.27f);
    return true;
}

void Tick(AVMState& S,float Dt)
{
    if(!Active(S) || S.RoomMesh || S.Foes.Num()!=Targets) return;
    const auto Crew=S.Team();
    if(Crew.Num()!=1 || Crew[0]->Screen!=VM::None) return;
    S.RunClock+=Dt;
    S.FightAge+=Dt;
    // Keep real hit, armor, reaction, burn, freeze and reload behavior.
    // Only the caster in blade practice can fire. Loot and rewards stay disabled.
    for(int I=0;I<Targets;++I)
    {
        auto& F=S.Foes[I];
        if(F.HP<=0)
        {
            F.Wait-=Dt;
            if(F.Wait<=0) Restore(S,I);
            continue;
        }
        const auto& Lane=LaneFor(S,I);
        // Let the normal steering pass displace a training target, then
        // slide it back onto the mark once the impulse has finished.
        const FVector Home=S.Level.Start+FVector(Lane.Forward,Lane.Side,0);
        if(F.RecoilTravel.IsNearlyZero(2.))
            F.Pos=FMath::VInterpConstantTo(F.Pos,Home,Dt,310.f);
        F.Pos.Z=S.Level.Floor(F.Pos);
        F.Yaw=float((Crew[0]->GetActorLocation()-F.Pos).Rotation().Yaw);
    }
    if(VMBlade::Practice(S))
    {
        auto& Caster=S.Foes[0];
        auto& P=*Crew[0];
        if(Caster.HP>0 && Caster.Freeze<=0 && Caster.Attack<=0 && (P.RangeCast-=Dt)<=0)
        {
            Caster.Pattern=VMNav::Dart;
            Caster.Target=P.GetActorLocation();
            Caster.Target.Z=S.Level.Floor(Caster.Target);
            Caster.Source=Caster.Pos;
            Caster.Spent=0;
            Caster.Attack=.001f;
            Caster.Duration=1.52f;
            ++Caster.Sequence;
            P.RangeCast=.5f;
        }
    }
    S.Simulate(FMath::Min(.075f,Dt));
    for(auto& F:S.Foes) if(F.HP>0) F.Wait=RespawnSeconds;
}
}
