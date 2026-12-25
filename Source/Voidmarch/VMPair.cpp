#include "VMPair.h"
#include "VMGame.h"
#include "VMImpact.h"
#include "VMObjective.h"
#include "VMSurge.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"

namespace VMPair
{
namespace
{
constexpr FInfo Combos[]={
    {TEXT("Solar flare"),TEXT("Chain 180 shock to up to 4 foes"),8},
    {TEXT("Icebreaker"),TEXT("Shatter ice in 6 m and reset dash"),6},
    {TEXT("Starfall"),TEXT("Pull foes into a 220 fire blast"),8},
    {TEXT("Lifeline"),TEXT("Give 20 shield and guard to allies in 10 m"),12},
    {TEXT("Winter rot"),TEXT("Freeze and poison foes in 9 m"),9},
    {TEXT("Thunderhead"),TEXT("Gun hits add 40% shock for 4 s"),10}
};
constexpr const TCHAR* Moves[]={
    TEXT("Every 3rd weak hit"),TEXT("Hit from full mag"),
    TEXT("Swing melee"),TEXT("Dash"),
    TEXT("Use ordnance"),TEXT("Use active"),
    TEXT("Survive a hit"),TEXT("Break a shield"),
    TEXT("Every 3rd kill"),TEXT("Reload from empty"),
    TEXT("Land last round"),TEXT("Get a melee kill")
};
static_assert(UE_ARRAY_COUNT(Moves)==VMSurge::Count && UE_ARRAY_COUNT(Combos)*2==VMSurge::Count);
static_assert(Rest>=4.f);

// The solo bag freezes the encounter clock. Networked games share UE's
// synchronized clock so a late packet doesn't restart a player's window.
float Stamp(const AVMPilot& P)
{
    return P.GetNetMode()==NM_Standalone?P.State->RunClock:float(P.State->GetServerWorldTimeSeconds());
}

bool Active(const AVMPilot& P)
{
    return P.State && P.Combo.Room==P.State->Run.Serial && P.State->Run.Stage==VM::Fight &&
        P.State->Run.WaveBand>0 && P.State->Run.Countdown<=0 && P.Kit.HP>0;
}

FVector Center(const FVMFoe& F)
{
    return F.Pos+FVector(0,0,(F.Type==0?42:100)*F.Size());
}

// Pick every jump from the last enemy reached. Never jump across solid cover
// or count the same target twice, even against a lone guardian.
void Chain(AVMState& S,AVMPilot& P,FVector From)
{
    TArray<int32,TInlineAllocator<4>> Hit;
    for(int N=0;N<4;++N)
    {
        int Best=INDEX_NONE;
        double Range=700;
        for(int I=0;I<S.Foes.Num();++I)
        {
            const auto& F=S.Foes[I];
            if(F.HP<=0 || Hit.Contains(I)) continue;
            const FVector To=Center(F);
            const double D=FVector::Dist(From,To);
            if(D<=Range && S.Clear(From,To)){Best=I;Range=D;}
        }
        if(Best<0) break;
        Hit.Add(Best);
        const FVector To=Center(S.Foes[Best]);
        S.FX(From,To,VM::Tints[VM::Shock],0,-1);
        S.DamageFoe(Best,180,VM::Shock,&P);
        From=To;
    }
}

void Payoff(AVMPilot& P,int Pair,FVector At)
{
    AVMState& S=*P.State;
    switch(Pair)
    {
    case 0:
        Chain(S,P,At);
        break;
    case 1:
        P.DashCooldown=0;
        for(int I=0;I<S.Foes.Num();++I)
        {
            auto& F=S.Foes[I];
            const FVector To=Center(F);
            if(F.HP<=0 || FVector::Dist(At,To)>600 || !S.Clear(At,To)) continue;
            S.DamageFoe(I,F.Freeze>0?210:90,VM::Cold,&P);
        }
        break;
    case 2:
    {
        // Collapse the pack around its toughest visible member. This gives a
        // caster a target for the ordnance already in flight.
        float Best=0;
        const FVector From=P.Origin();
        for(const auto& F:S.Foes)
        {
            if(F.HP<=0 || F.HP+F.Shield<=Best) continue;
            const FVector To=Center(F);
            if(FVector::Dist(From,To)<=2400 && S.Clear(From,To)){At=To;Best=F.HP+F.Shield;}
        }
        S.Burst(At,700,220,VM::Heat,&P,true,true);
        break;
    }
    case 3:
        At=P.GetActorLocation();
        for(auto* Ally:S.Team())
        {
            if(Ally->Kit.HP<=0 || FVector::Dist(At,Ally->GetActorLocation())>1000) continue;
            Ally->Kit.Shield(20);
            Ally->Guard=FMath::Max(Ally->Guard,2.5f);
        }
        break;
    case 4:
        for(int I=0;I<S.Foes.Num();++I)
        {
            auto& F=S.Foes[I];
            const FVector To=Center(F);
            if(F.HP<=0 || FVector::Dist(At,To)>900 || !S.Clear(At,To)) continue;
            F.Freeze=FMath::Max(F.Freeze,F.Boss?.32f:2.4f);
            S.DamageFoe(I,115,VM::Toxic,&P);
        }
        break;
    case 5:
        P.Kit.Ammo=P.Kit.MaxAmmo();
        break;
    }
    S.ComboFX(&P,Pair,At,S.Run.Serial);
}
}

bool Practice(const AVMState& S)
{
    static const bool Enabled=FParse::Param(FCommandLine::Get(),TEXT("VMComboTour"));
    return Enabled && VMObjective::Tour(&S);
}

int32 PracticePair(int32 World)
{
    constexpr int32 Map[]={1,0,2,4,3,5};
    return Map[World];
}

const FInfo& Info(int32 Pair){return Combos[Pair];}
const TCHAR* Follow(int32 Id){return Moves[Id];}

int32 Primed(const AVMPilot& P,float& Seconds)
{
    Seconds=0;
    if(!Active(P) || !VMSurge::Evolved(P.Kit,P.Combo.Need)) return INDEX_NONE;
    // A joining client's first clock estimate can lag the server. Never
    // advertise more time than the rules allow, even on that first packet.
    Seconds=FMath::Clamp(P.Combo.Until-Stamp(P),0.f,Info(P.Combo.Need/2).Window);
    return Seconds>0?P.Combo.Need:INDEX_NONE;
}

int32 Finished(const AVMPilot& P,float& Seconds)
{
    Seconds=0;
    if(!Active(P) || P.Combo.Last<0 || !VMSurge::Evolved(P.Kit,2*P.Combo.Last)) return INDEX_NONE;
    Seconds=FMath::Max(0.f,P.Combo.ReadyAt-Rest+2.1f-Stamp(P));
    return Seconds>0?P.Combo.Last:INDEX_NONE;
}

bool Charged(const AVMPilot& P)
{
    return P.Combo.Last==5 && Active(P) && VMSurge::Evolved(P.Kit,VMSurge::Spike) &&
        P.Combo.ReadyAt-Rest+4.f>Stamp(P);
}

void Trigger(AVMPilot& P,int32 Id,FVector At)
{
    if(!P.HasAuthority() || !P.State || !VMSurge::Evolved(P.Kit,Id)) return;
    auto& C=P.Combo;
    if(C.Room!=P.State->Run.Serial){C={};C.Room=P.State->Run.Serial;}
    if(!Active(P)) return;
    const float Now=Stamp(P);
    if(Now<C.ReadyAt) return;
    // Repeating the same action never extends the countdown. Once it expires
    // either action may begin a new chain. No frame-by-frame timer replication.
    if(Now<C.Until && C.Need==VMSurge::Partner(Id)) return;
    if(C.Need==Id && Now<C.Until)
    {
        C.Need=INDEX_NONE;
        C.Until=0;
        C.ReadyAt=Now+Rest;
        C.Last=Id/2;
        TGuardValue<bool> Guard(P.Proc,true);
        Payoff(P,C.Last,At);
    }
    else
    {
        C.Need=VMSurge::Partner(Id);
        C.Until=Now+Info(Id/2).Window;
    }
    P.ForceNetUpdate();
}

void LoadSounds(AVMState& S)
{
    if(S.GetNetMode()==NM_DedicatedServer) return;
    constexpr const TCHAR* Names[]={TEXT("Solar"),TEXT("Icebreaker"),TEXT("Starfall"),TEXT("Lifeline"),TEXT("WinterRot"),TEXT("Thunderhead")};
    static_assert(UE_ARRAY_COUNT(Names)==UE_ARRAY_COUNT(Combos));
    for(auto Name:Names)
        S.ComboSounds.Add(LoadObject<USoundWave>(nullptr,*FString::Printf(TEXT("/Game/Audio/Combos/%s.%s"),Name,Name)));
}
}

void AVMState::ComboFX_Implementation(AVMPilot* Pilot,int32 Pair,FVector_NetQuantize10 At,int32 Room)
{
    constexpr float Gains[]={.8f,.49f,.26f,.62f,.96f,.28f};
    static_assert(UE_ARRAY_COUNT(Gains)*2==VMSurge::Count);
    if(Room!=Run.Serial || Pair<0 || Pair>=VMSurge::Count/2 || GetNetMode()==NM_DedicatedServer) return;
#if !UE_BUILD_SHIPPING
    if(IsValid(Pilot)) ++Pilot->ComboBursts;
#endif
    // A guest predicts spending dash locally. When dash is the finisher,
    // the host goes from zero to zero in one frame and has no delta to send.
    if(Pair==1 && IsValid(Pilot) && Pilot->IsLocallyControlled()) Pilot->DashCooldown=0;
    VMImpact::Combo(this,Pair,At);
    const auto* Listener=Cast<AVMPilot>(UGameplayStatics::GetPlayerPawn(this,0));
    if(!Listener || !ComboSounds.IsValidIndex(Pair) || !ComboSounds[Pair]) return;
    const float Near=Listener==Pilot?1.f:.45f*FMath::Clamp(1.f-float(FVector::Dist(Listener->Origin(),At))/2200.f,0.f,1.f);
    if(Near>0 && Listener->Volume>0) UGameplayStatics::PlaySound2D(this,ComboSounds[Pair],Near*Gains[Pair]*Listener->Volume);
}
