#include "VMAwaken.h"
#include "VMAwakenArt.h"
#include "VMGame.h"
#include "VMNav.h"
#include "VMObjective.h"
#include "VMRange.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"

namespace VMAwaken
{
static constexpr FInfo Powers[]={
    {TEXT("Blood bond"),TEXT("Kill an enemy with a direct hit"),TEXT("Drain 3 foes. Give the squad 4 shield per foe."),5.5f},
    {TEXT("Chain storm"),TEXT("Shoot an enemy in the eye"),TEXT("Shock up to 4 more enemies for 95 each."),3.f},
    {TEXT("Fire swarm"),TEXT("Throw a grenade or cast a spell"),TEXT("Hit 4 nearby foes for 120 fire damage each."),6.f},
    {TEXT("Cold snap"),TEXT("Finish a reload"),TEXT("Freeze nearby enemies and deal 90 damage."),5.f},
    {TEXT("Razor wake"),TEXT("Dash along the ground"),TEXT("Cut through foes ahead for 220 damage."),3.5f},
    {TEXT("Rebirth"),TEXT("Survive a lethal hit with Second heart"),TEXT("Fully heal, blast foes and guard nearby allies."),0.f},
    {TEXT("Meltdown"),TEXT("Kill an enemy with a direct hit"),TEXT("Pull nearby enemies into a burning vortex."),4.f},
    {TEXT("Gold rush"),TEXT("Hit a foe at full strength without killing it"),TEXT("Strike for 100 plus up to 250 held salvage."),2.f},
    {TEXT("Quill burst"),TEXT("Take damage and survive"),TEXT("Fire spikes at 5 nearby foes for 145 each."),5.f},
    {TEXT("Prism fan"),TEXT("Shoot an enemy in the eye"),TEXT("Hit it again and slice through foes behind it."),4.f},
    {TEXT("Afterimage"),TEXT("Land a melee attack"),TEXT("Slam the area. Cut your active cooldown by 3s."),3.5f},
    {TEXT("Overcharge"),TEXT("Use your active ability"),TEXT("Shock 4 foes. Gain 1s of guard per hit."),7.f}
};
static_assert(UE_ARRAY_COUNT(Powers)==UE_ARRAY_COUNT(VM::Artifacts));
const FInfo& Info(int32 Id)
{
    static constexpr FInfo Empty{TEXT(""),TEXT(""),TEXT(""),0.f};
    return Id>=0 && Id<int32(UE_ARRAY_COUNT(Powers))?Powers[Id]:Empty;
}
bool Valid(const FVMKit& K)
{
    return K.Awakened==0 || (K.Awakened>0 && K.Awakened<=int32(UE_ARRAY_COUNT(Powers)) && K.Has(K.Awakened-1));
}
int32 Active(const FVMKit& K){return Valid(K)?K.Awakened-1:INDEX_NONE;}
bool Practice(const AVMState& S)
{
#if UE_BUILD_SHIPPING
    return false;
#else
    static const bool Enabled=FParse::Param(FCommandLine::Get(),TEXT("VMAwakeTour"));
    return Enabled && VMObjective::Tour(&S);
#endif
}

bool Choose(AVMPilot& P,int32 Id)
{
    auto* S=P.State.Get();
    if(!S || !P.HasAuthority() || S->Run.Stage!=VM::Gate || P.Kit.HP<=0 ||
        Id<0 || Id>=int32(UE_ARRAY_COUNT(Powers)) || !P.Kit.Has(Id) || Active(P.Kit)==Id) return false;
    P.Kit.Awakened=Id+1;
    P.AwakeTime=0;
    P.ForceNetUpdate();
    S->Save(true);
    S->AwakeBurst(S->Run.Serial,&P,Id+12,P.GetActorLocation(),P.GetActorLocation(),{});
    return true;
}

static FVector Center(const FVMFoe& F)
{
    return F.Pos+FVector(0,0,(F.Type==0?42:100)*F.Size());
}

static bool Ready(const AVMPilot& P)
{
    return P.HasAuthority() && P.State && P.State->Run.Stage==VM::Fight && P.State->Run.Countdown<=0 &&
        P.Kit.HP>0 && P.AwakeTime<=0 && Active(P.Kit)>=0 && !VMRange::Active(*P.State);
}

// Select each target once. Chain hops check their own line of sight. Other
// attacks follow the original impact point, even if a victim is pulled.
static void Cast(AVMPilot& P,int32 Id,int32 Index,FVector Dir)
{
    auto& S=*P.State;
    const FVector From=P.GetActorLocation();
    FVector At=S.Foes.IsValidIndex(Index)?Center(S.Foes[Index]):From;
    const FVector Forward=(At-From).GetSafeNormal();
    if(Id==Dash)
    {
        Dir=Dir.GetSafeNormal2D();
        if(Dir.IsNearlyZero()) return;
        At=From+Dir*FMath::Max(0.f,S.Trace(From,Dir,540)-2.f);
    }
    int32 Limit=1,Element=VM::Kinetic;
    float Radius=0,Amount=0;
    switch(Id)
    {
        case 0: Limit=3; Radius=850; Amount=75; Element=VM::Void; break;
        case 1: Limit=4; Radius=920; Amount=95; Element=VM::Shock; break;
        case 2: Limit=4; Radius=1750; Amount=120; Element=VM::Heat; break;
        case 3: Limit=6; Radius=900; Amount=90; Element=VM::Cold; break;
        case 4: Limit=6; Radius=750; Amount=220; break;
        case 5: Limit=6; Radius=1100; Amount=350; Element=VM::Heat; break;
        case 6: Limit=6; Radius=740; Amount=140; Element=VM::Heat; break;
        case 7: Amount=100+FMath::Clamp(P.Kit.Money,0,250); break;
        case 8: Limit=5; Radius=850; Amount=145; break;
        case 9: Limit=5; Radius=1250; Amount=155; Element=VM::Void; break;
        case 10: Limit=5; Radius=515; Amount=190; break;
        case 11: Limit=4; Radius=1450; Amount=140; Element=VM::Shock; break;
        default: return;
    }
    TArray<int32,TInlineAllocator<6>> Picks;
    TArray<FVector> Targets;
    FVector Origin=Id==Dash?From:At;
    while(Picks.Num()<Limit)
    {
        int32 Best=INDEX_NONE;
        double Nearest=DBL_MAX;
        for(int32 I=0;I<S.Foes.Num();++I)
        {
            const auto& F=S.Foes[I];
            if(F.HP<=0 || F.Arrival<.26f || Picks.Contains(I)) continue;
            const FVector Point=Center(F);
            const FVector Delta=Point-Origin;
            const double Range=Delta.Size();
            if(Range>=Nearest || Range>Radius) continue;
            if(I==Index && (Id==0 || Id==1 || Id==6)) continue;
            if(Id==7 && I!=Index) continue;
            if(Id==9 && I!=Index && (Forward|Delta)<.65*Range) continue;
            if(Id==Dash && ((Delta|Dir)<0 || FVector::DistSquared(Point,FMath::ClosestPointOnSegment(Point,From,At))>165.*165.)) continue;
            if(I!=Index && !S.Clear(Origin,Point)) continue;
            Nearest=Range;
            Best=I;
        }
        if(Best==INDEX_NONE) break;
        Picks.Add(Best);
        Targets.Add(Center(S.Foes[Best]));
        if(Id==1) Origin=Targets.Last();
    }
    if(Picks.IsEmpty() && Id!=Heart && Id!=10) return;

    // Reserve the one shared cooldown before damage, including lethal hits
    // and any subsequent kill hooks. Relic strikes never roll another proc.
    P.AwakeTime=Info(Id).Cooldown;
    if(Id==Heart)
    {
        P.Kit.HP=P.Kit.MaxHP();
        P.Kit.Awakened=0;
    }
    if(Id==0 || Id==Heart)
        for(auto* Ally:S.Team())
        {
            if(Ally->Kit.HP<=0 || FVector::DistSquared(Ally->GetActorLocation(),From)>1200.*1200. ||
                (Ally!=&P && !S.Clear(From,Ally->GetActorLocation()))) continue;
            if(Id==0) Ally->Kit.Shield(4*Picks.Num());
            else Ally->Guard=FMath::Max(Ally->Guard,3.f);
        }
    if(Id==10) P.Skill=FMath::Max(0.f,P.Skill-3.f);
    if(Id==11) P.Guard=FMath::Max(P.Guard,float(Picks.Num()));
    TGuardValue<bool> Chain(P.Proc,true);
    TGuardValue<EVMSource> Source(P.DamageSource,EVMSource::Effects);
    for(int32 I:Picks)
    {
        auto& F=S.Foes[I];
        if(F.HP<=0) continue;
        if(Id==Reload) F.Freeze=FMath::Max(F.Freeze,F.Boss?.5f:2.35f);
        if(Id==6 && !F.Boss && !F.Vaulting() && F.Perch==INDEX_NONE)
        {
            FVector Goal=FMath::Lerp(FVector(F.Pos),At,.54);
            Goal.Z=S.Level.Floor(Goal);
            if(VMNav::Walkable(S.Level,F.Pos,Goal,58*F.Size())) F.Pos=Goal;
        }
        S.DamageFoe(I,Amount*P.Kit.Damage,Element,&P);
    }
    P.ForceNetUpdate();
    S.AwakeBurst(S.Run.Serial,&P,Id,From,At,Targets);
#if !UE_BUILD_SHIPPING
    if(S.Test) UE_LOG(LogTemp,Display,TEXT("VM AWAKE CAST id=%d targets=%d"),Id,Picks.Num());
#endif
}

void Hit(AVMPilot& P,int32 Index,bool Eye,bool Full,bool Killed)
{
    if(!Ready(P) || !P.State->Foes.IsValidIndex(Index)) return;
    const int Id=Active(P.Kit);
    const bool Gun=P.DamageSource==EVMSource::Gun;
    if(((Id==0 || Id==6) && Killed) || ((Id==1 || Id==9) && Eye && Gun) ||
       (Id==7 && Full && !Killed) || (Id==10 && P.IsMelee))
        Cast(P,Id,Index,FVector::ZeroVector);
}
void Fire(AVMPilot& P,ECast Event,FVector Dir)
{
    if((Event==Heart || !P.Proc) && Active(P.Kit)==int32(Event) && Ready(P)) Cast(P,Event,INDEX_NONE,Dir);
}
}

void AVMState::AwakeBurst_Implementation(int32 Room,AVMPilot* Pilot,int32 Id,FVector_NetQuantize10 From,
    FVector_NetQuantize10 At,const TArray<FVector>& Targets)
{
    // A bind can arrive ahead of the new room stage on the client.
    // Empty combat bursts (e.g. Rebirth) are still real activations.
    const bool Equip=Id>=12;
    if(Equip) Id-=12;
    if(!Pilot || Room!=Run.Serial || GetNetMode()==NM_DedicatedServer || Id<0 || Id>=12 || Targets.Num()>6) return;
    const bool Local=Pilot->IsLocallyControlled();
    if(Equip && !Local) return;
    if(!Equip)
    {
        if(Run.Stage!=VM::Fight) return;
        if(Local){Pilot->AwakeLast=Id; Pilot->AwakeFlash=1.35f;}
        VMAwaken::Play(*this,Pilot,Id,From,At,Targets);
    }
    const int SoundId=Equip?0:(Id==0 || Id==5 || Id==6)?2:(Id==1 || Id==3 || Id==9 || Id==11)?1:3;
    const auto* Listener=Cast<AVMPilot>(UGameplayStatics::GetPlayerPawn(this,0));
    if(Listener && Listener->Volume>0 && AwakeSounds.IsValidIndex(SoundId) && AwakeSounds[SoundId])
    {
        const float Gain=Local?.56f:.22f*FMath::Clamp(1.f-float(FVector::Dist(Listener->GetActorLocation(),At))/2000.f,0.f,1.f);
        UGameplayStatics::PlaySound2D(this,AwakeSounds[SoundId],Gain*Listener->Volume);
    }
}
