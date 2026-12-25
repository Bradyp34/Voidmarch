#include "VMFollow.h"
#include "VMEvolution.h"
#include "VMGame.h"
#include "VMObjective.h"
#include "VMTactics.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"

namespace VMFollow
{
namespace
{
float Stamp(const AVMPilot& P)
{
    return P.GetNetMode()==NM_Standalone?P.State->RunClock:float(P.State->GetServerWorldTimeSeconds());
}

bool Fighting(const AVMPilot& P)
{
    return P.State && P.Kit.HP>0 && P.State->Run.Stage==VM::Fight &&
        P.State->Run.WaveBand>0 && P.State->Run.Countdown<=0;
}
}

bool Practice(const AVMState& S)
{
    static const bool Enabled=FParse::Param(FCommandLine::Get(),TEXT("VMFollowTour"));
    return Enabled && VMObjective::Tour(&S);
}

int32 IdFor(const FVMKit& K)
{
    return K.Op>=0 && K.Op<Count/2 && (K.Path==0 || K.Path==1) && K.Rank>0 && K.Rank<=3?
        2*K.Op+K.Path:INDEX_NONE;
}

float Remaining(const AVMPilot& P)
{
    const auto& F=P.Follow;
    if(F.Id<0 || !Fighting(P) || F.Room!=P.State->Run.Serial || F.Id!=IdFor(P.Kit)) return 0;
    return FMath::Clamp(F.Until-Stamp(P),0.f,Window);
}

void Arm(AVMPilot& P)
{
    if(!P.HasAuthority() || P.Proc || !Fighting(P)) return;
    const int Id=IdFor(P.Kit);
    if(Id<0) return;
    P.Follow.Id=Id;
    P.Follow.Room=P.State->Run.Serial;
    P.Follow.Until=Stamp(P)+Window;
    // A long spell timer must not make a freshly earned follow-up impossible.
    if(Info(Id).Action==Ordnance) P.Grenade=FMath::Min(P.Grenade,2.f);
    if(Practice(*P.State)) P.Skill=FMath::Min(P.Skill,7.f);
    P.ForceNetUpdate();
}

void Try(AVMPilot& P,EAction Action,int32 Contact)
{
    if(P.Follow.Id<0 || !P.HasAuthority() || P.Proc || Remaining(P)<=0) return;
    const int Id=P.Follow.Id;
    const auto Need=Info(Id).Action;
    if(Need!=Action && !(Need==Shot && Action==Eye)) return;
    auto& S=*P.State;
    FVector At=P.Origin();
    if(Action==Melee || Action==Shot || Action==Eye)
    {
        if(!S.Foes.IsValidIndex(Contact)) return;
        // A lethal hit still anchors the burst. Never move it to another foe.
        const auto& Target=S.Foes[Contact];
        At=Target.Pos+FVector(0,0,(Target.Type==0?42:100)*Target.Size());
    }
    const int Room=P.Follow.Room;
    P.Follow={};
    TGuardValue<bool> Secondary(P.Proc,true);
    Apply(P,Id,At,Contact);
    // The hit was accepted before the base move dealt damage. Keep its
    // original location even if that attack killed or displaced the target.
    const int32 Branch=VMEvolution::Choice(P.Kit);
    if(Branch) VMEvolution::Apply(P,Id,At,Contact);
    S.FollowFX(&P,Id,AtContact(Id)?At:P.Origin(),Room,Branch,P.Kit.Rank);
    P.ForceNetUpdate();
}

FString Start(const AVMPilot& P)
{
    const auto& K=P.Kit;
    return FString::Printf(TEXT("[%s] Use %s"),*P.Button(VM::SkillKey),K.Alt?VMTactics::Name(K.Op):VM::Ops[K.Op].Skill);
}

FString Step(const AVMPilot& P,int32 Id)
{
    if(Id<0 || Id>=Count) return {};
    const auto Action=Info(Id).Action;
    constexpr int Keys[]={VM::FireKey,VM::FireKey,VM::MeleeKey,VM::DashKey,VM::CastKey,VM::ReloadKey};
    const TCHAR* Prompts[]={TEXT("Shoot an enemy"),TEXT("Shoot an enemy in the eye"),TEXT("Land a melee hit"),TEXT("Dash on the ground"),
        VM::IsGrenade(P.Kit.Power)?TEXT("Throw your grenade"):TEXT("Cast your spell"),TEXT("Finish a reload")};
    auto Key=P.Button(Keys[Action]);
    if(Action==Dash && P.PadActive && !P.PadBinds[VM::DashKey].IsValid() &&
        P.Modes.DoubleTapDash && P.PadBinds[VM::CrouchKey].IsValid())
        Key=P.Button(VM::CrouchKey)+TEXT(" twice");
    return FString::Printf(TEXT("[%s] %s"),*Key,Prompts[Action]);
}
}

void AVMState::FollowFX_Implementation(AVMPilot* Pilot,int32 Id,FVector_NetQuantize10 At,int32 Room,int32 Choice,int32 Rank)
{
    if(Room!=Run.Serial || Id<0 || Id>=VMFollow::Count || !IsValid(Pilot) ||
       GetNetMode()==NM_DedicatedServer) return;
    // The kit and the reliable receipt travel on different actor channels.
    // Render the exact branch that fired, regardless of replication order.
    if(Choice<0 || Choice>2 || Rank<1 || Rank>3 || (Choice && Rank<2)) return;
    Pilot->FollowChoice=Choice;
    Pilot->FollowRank=Rank;
    Pilot->FollowReceipt=Id;
    Pilot->FollowRoom=Room;
    Pilot->FollowFlash=GetWorld()->GetTimeSeconds()+1.6f;
#if !UE_BUILD_SHIPPING
    ++Pilot->FollowBursts;
#endif
    // A predicted dash spends and then immediately restores the cooldown
    // in one server tick. There may be no changed value to replicate.
    const bool RefundDash=Id==4 || (Choice==2 && (Id==10 || Id==24));
    if(RefundDash && Pilot->IsLocallyControlled()) Pilot->DashCooldown=0;
    if(Choice) VMEvolution::Draw(*this,Id,Choice,Rank,At,Pilot->IsLocallyControlled());
    else VMFollow::Draw(*this,Id,At);
    const auto* Listener=Cast<AVMPilot>(UGameplayStatics::GetPlayerPawn(this,0));
    if(!Listener || Listener->Volume<=0) return;
    const auto Style=VMFollow::Info(Id).Style;
    int Cue=Style==VMFollow::Heal || Style==VMFollow::Shield;
    if(Choice)
    {
        switch(VMEvolution::Info(Id,Choice,Rank).Style)
        {
        case VMFollow::Frost: case VMFollow::Chain: Cue=3;break;
        case VMFollow::Vortex: case VMFollow::Flame: Cue=4;break;
        case VMFollow::Heal: case VMFollow::Shield: Cue=5;break;
        default: Cue=2;break;
        }
    }
    if(!FollowSounds.IsValidIndex(Cue) || !FollowSounds[Cue]) return;
    const float Gain=Listener==Pilot?.55f:.22f*FMath::Clamp(1.f-float(FVector::Dist(Listener->Origin(),At))/2300.f,0.f,1.f);
    if(Gain>0) UGameplayStatics::PlaySound2D(this,FollowSounds[Cue],Gain*Listener->Volume);
}
