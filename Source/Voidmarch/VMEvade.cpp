#include "VMEvade.h"
#include "VMEvadeArt.h"
#include "VMGame.h"
#include "VMRange.h"
#include "Components/CapsuleComponent.h"
#include "Kismet/GameplayStatics.h"

namespace VMEvade
{
namespace
{
bool Eligible(const AVMPilot& P)
{
    if(!P.HasAuthority() || !P.State || P.Kit.HP<=0 || VMRange::Active(*P.State)) return false;
    const auto& R=P.State->Run;
    return R.Stage==VM::Fight && R.WaveBand>0 && R.Countdown<=0;
}
}

void Cancel(AVMPilot& P){P.Evade={};}

void Start(AVMPilot& P)
{
    Cancel(P);
    if(!Eligible(P)) return;
    auto& E=P.Evade;
    E.Room=P.State->Run.Serial;
    E.Begin=P.State->FightAge;
    E.Start=P.GetActorLocation();
    E.Feet=E.Start-FVector(0,0,P.GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    E.Crouched=P.bIsCrouched;
}

bool Armed(const AVMPilot& P)
{
    const auto& E=P.Evade;
    if(E.Room==INDEX_NONE || !Eligible(P) || E.Room!=P.State->Run.Serial) return false;
    // A 180 ms dash can finish just before impact. Freeze this window
    // with the encounter and require actual horizontal travel.
    const float Age=P.State->FightAge-E.Begin;
    return Age>=0 && Age<=WindowSeconds && FVector::DistSquared2D(E.Start,P.GetActorLocation())>=65.*65.;
}

void Escaped(AVMPilot& P,int Attacker,FVector Attack)
{
    auto& E=P.Evade;
    if(!Armed(P) || E.Pending) return;
    E.Pending=true;
    E.Attacker=Attacker;
    E.Attack=Attack;
}

// Wait until every impact in the frame has resolved. A second footprint
// that connected cancels the reward. Counter damage cannot change the
// current attack loop or consume another player's opportunity to evade.
void Resolve(AVMState& S)
{
    if(!S.HasAuthority()) return;
    for(auto* P:S.Team())
    {
        if(P->Evade.Room==INDEX_NONE) continue;
        const bool Valid=Armed(*P);
        if(!P->Evade.Pending)
        {
            if(S.FightAge-P->Evade.Begin>WindowSeconds || P->Evade.Room!=S.Run.Serial) Cancel(*P);
            continue;
        }
        const FWindow Saved=P->Evade;
        Cancel(*P);
        if(!Valid) continue;
        const auto Here=P->GetActorLocation();
        Reward(*P,Saved.Attacker,Saved.Start);
        S.CounterFX(S.Run.Serial,P,P->Kit.Op,Saved.Start,Here,Saved.Attack);
#if !UE_BUILD_SHIPPING
        if(S.Test) UE_LOG(LogTemp,Display,TEXT("VM EVADE SUCCESS op=%d world=%d leg=%d delay=%.3f travel=%.1f"),
            P->Kit.Op,S.Run.World,S.Run.Leg,S.FightAge-Saved.Begin,FVector::Dist2D(Saved.Start,Here));
#endif
    }
}
}

void AVMState::CounterFX_Implementation(int32 Room,AVMPilot* Pilot,int32 Op,
    FVector_NetQuantize10 Start,FVector_NetQuantize10 End,FVector_NetQuantize10 Attack)
{
    if(!IsValid(Pilot) || Room!=Run.Serial || Op<0 || Op>=int(UE_ARRAY_COUNT(VM::Ops)) ||
        GetNetMode()==NM_DedicatedServer) return;
    const bool Self=Pilot->IsLocallyControlled();
    if(Self){Pilot->EvadeId=Op; Pilot->EvadeFlash=1.65f;}
    VMEvade::Show(*this,*Pilot,Op,Start,End,Attack);
    const auto* Viewer=Cast<AVMPilot>(UGameplayStatics::GetPlayerPawn(this,0));
    if(!Viewer || Viewer->Volume<=0) return;
    constexpr int Sounds[]={0,1,2,2,1,0,2,0,1,2,1,0,1,0};
    static_assert(UE_ARRAY_COUNT(Sounds)==UE_ARRAY_COUNT(VM::Ops));
    const int Cue=Sounds[Op];
    const float Gain=Self?.49f:.13f*FMath::Max(0.f,1.f-float(FVector::Dist(End,Viewer->GetActorLocation()))/1400.f);
    if(Gain>.01f && EvadeSounds.IsValidIndex(Cue) && EvadeSounds[Cue])
        UGameplayStatics::PlaySound2D(this,EvadeSounds[Cue],Viewer->Volume*Gain);
}
