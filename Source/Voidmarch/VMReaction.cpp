#include "VMReaction.h"
#include "VMGame.h"
#include "VMMelee.h"
#include "VMTactics.h"
#include "VMObjective.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"

namespace VMReaction
{
namespace
{
float Now(const AVMState& S)
{
    return S.GetNetMode()==NM_Standalone?S.RunClock:float(S.GetServerWorldTimeSeconds());
}

struct FRecipe
{
    const TCHAR* Name;
    const TCHAR* Benefit;
    int32 Gun,Power;
};

constexpr FRecipe Recipes[]={
    {TEXT("Shatter"),TEXT("Deal 125 damage. Shards hit two more enemies nearby."),0,3},
    {TEXT("Wildfire"),TEXT("Burn up to five enemies within 4 m for 75 fire damage."),21,4},
    {TEXT("Conduction"),TEXT("Chain 65 shock damage to four enemies, up to 6 m apart."),14,2},
    {TEXT("Collapse"),TEXT("Pull up to five enemies together and deal 60 void damage."),12,2},
    {TEXT("Steam"),TEXT("Knock back and stun up to four enemies for 0.8 s."),17,2},
    {TEXT("Stasis"),TEXT("Freeze up to four enemies for 1.6 s and poison them."),19,3}
};
static_assert(UE_ARRAY_COUNT(Recipes)==Count);
}

const TCHAR* Name(int32 Kind){return Recipes[Kind].Name;}
const TCHAR* Effect(int32 Kind){return Recipes[Kind].Benefit;}
bool Practice(const AVMState& S)
{
    static const bool Enabled=FParse::Param(FCommandLine::Get(),TEXT("VMReactionTour"));
    return Enabled && VMObjective::Tour(&S);
}

void Equip(FVMKit& K,int32 Kind)
{
    if(Kind<0 || Kind>=Count) return;
    K.Gun=Recipes[Kind].Gun;
    K.Power=Recipes[Kind].Power;
    K.Ammo=K.MaxAmmo();
}

int32 Element(const FVMKit& K,int32 Slot)
{
    if(Slot==0) return K.Arm().Element;
    if(Slot==1) return VM::PowerElements[K.Power];
    if(Slot==2) return VMMelee::Stats[K.Blade].Element;
    if(Slot!=3) return INDEX_NONE;
    // Match the direct hit in CastTactical and Alternate. Some gestures are
    // shared across operators but the damage source belongs to the pilot.
    constexpr int32 Hits[][2]={
        {VM::Kinetic,INDEX_NONE},{INDEX_NONE,VM::Toxic},{INDEX_NONE,VM::Cold},
        {VM::Heat,VM::Heat},{VM::Void,VM::Void},{INDEX_NONE,VM::Shock},
        {VM::Shock,VM::Shock},{VM::Cold,VM::Cold},{VM::Void,VM::Void},
        {VM::Shock,VM::Heat},{VM::Toxic,INDEX_NONE},{INDEX_NONE,VM::Kinetic},
        {VM::Cold,VM::Shock},{VM::Kinetic,INDEX_NONE}
    };
    static_assert(UE_ARRAY_COUNT(Hits)==UE_ARRAY_COUNT(VM::Ops));
    return Hits[K.Op][K.Alt?1:0];
}

int32 Button(int32 Slot)
{
    return Slot==0?VM::FireKey:Slot==1?VM::CastKey:Slot==2?VM::MeleeKey:VM::SkillKey;
}

const TCHAR* Item(const FVMKit& K,int32 Slot)
{
    if(Slot==3) return K.Alt?VMTactics::Name(K.Op):VM::Ops[K.Op].Skill;
    return Slot==0?K.Arm().Name:Slot==1?VM::Powers[K.Power]:VM::Blades[K.Blade];
}

int32 Follow(const FVMKit& K,int32 Primer)
{
    for(int32 I=0;I<4;++I)
        if(Match(Primer,Element(K,I))!=INDEX_NONE) return I;
    return INDEX_NONE;
}

float Remaining(const AVMState& S,const FVMFoe& F)
{
    if(F.Primer==INDEX_NONE || F.HP<=0) return 0;
    return FMath::Clamp(F.PrimeUntil-Now(S),0.f,Window);
}

int32 Prime(AVMState& S,AVMPilot& P,FVMFoe& F,int32 Hit)
{
    if(!S.HasAuthority() || P.State!=&S || P.Kit.HP<=0 || S.Run.Stage!=VM::Fight ||
        S.Run.WaveBand<=0 || S.Run.Countdown>0 || Hit<VM::Kinetic || Hit>VM::Void) return INDEX_NONE;
    const float Time=Now(S);
    if(Time<F.ReactAfter) return INDEX_NONE;
    const int32 Kind=Time<F.PrimeUntil?Match(F.Primer,Hit):INDEX_NONE;
    if(Kind!=INDEX_NONE)
    {
        // One blast per volley, even if a spell lands on a whole marked pack.
        if(Time<P.NextReaction) return INDEX_NONE;
        P.NextReaction=Time+.3f;
        F.Primer=INDEX_NONE;
        F.PrimeUntil=0;
        F.ReactAfter=Time+Rest;
        return Kind;
    }
    // Kinetic is a finisher only. Ordinary rounds leave a teammate's setup
    // intact. Repeated elemental hits refresh the three-second window.
    if(Hit!=VM::Kinetic)
    {
        F.Primer=Hit;
        F.PrimedBy=&P;
        F.PrimeUntil=Time+Window;
    }
    return INDEX_NONE;
}
}

void AVMState::ReactionFX_Implementation(AVMPilot* Pilot,AVMPilot* Partner,int32 Kind,FVector_NetQuantize10 At,int32 Room)
{
    if(Room!=Run.Serial || Kind<0 || Kind>=VMReaction::Count || GetNetMode()==NM_DedicatedServer) return;
    const float Time=GetWorld()->GetTimeSeconds();
    const bool Shared=IsValid(Partner) && IsValid(Pilot) && Partner!=Pilot;
    auto Notice=[&](AVMPilot* Who)
    {
        if(!IsValid(Who)) return;
        Who->LastReaction=Kind;
        Who->ReactionRoom=Room;
        Who->ReactionNoticeUntil=Time+1.65f;
        Who->SharedReaction=Shared;
    };
    Notice(Pilot);
    if(Shared) Notice(Partner);
#if !UE_BUILD_SHIPPING
    if(IsValid(Pilot)) ++Pilot->ReactionBursts;
#endif
    VMReaction::Draw(*this,Kind,At);
    const auto* Listener=Cast<AVMPilot>(UGameplayStatics::GetPlayerPawn(this,0));
    if(!Listener || Listener->Volume<=0 || !ReactionSounds.IsValidIndex(Kind) || !ReactionSounds[Kind] || Time<ReactionSoundAt) return;
    const float Gain=(Listener==Pilot || Listener==Partner)?.5f:.24f;
    const float Near=1.f-FMath::SmoothStep(450.f,3100.f,float(FVector::Dist(Listener->Origin(),At)));
    if(Near<=0) return;
    ReactionSoundAt=Time+.15f;
    UGameplayStatics::PlaySound2D(this,ReactionSounds[Kind],Gain*Near*Listener->Volume);
}
