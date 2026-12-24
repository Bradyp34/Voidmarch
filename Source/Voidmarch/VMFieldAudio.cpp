#include "VMFieldAudio.h"
#include "VMGame.h"
#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"

namespace VMFieldAudio
{
namespace Field
{
// Keep the warning budget independent of the number of players firing.
// No global state. Separate PIE worlds and new rooms start with clear slots.
enum class EBus : uint8 { Warning, Weapon, Explosion };
constexpr int32 Charge=103; // Local elite cue, sent by the CrownFX multicast.
struct FMix
{
    EBus Bus;
    float Gain,Range;
    int32 Limit;
    float Separation;
};

FMix Profile(int32 Id)
{
    switch(Id)
    {
    case Blast:   return {EBus::Explosion,.42f,3250,2,.060f};
    case Roar:    return {EBus::Warning,.41f,4500,4,.280f};
    case Pounce:  return {EBus::Warning,.57f,2150,4,.125f};
    case Crush:   return {EBus::Warning,.60f,2800,4,.125f};
    case LockOn:  return {EBus::Warning,.56f,4250,4,.125f};
    case Charge:  return {EBus::Warning,.65f,3900,4,.100f};
    default:      return {EBus::Weapon,.28f,2600,3,.033f};
    }
}

USoundWave* Clip(const AVMState& S,int32 Id)
{
    if(Id==Charge) return S.CrownSounds.IsValidIndex(0)?S.CrownSounds[0].Get():nullptr;
    if(Id>=Pounce && Id<=LockOn)
        return S.FieldSounds.IsValidIndex(Id-Pounce)?S.FieldSounds[Id-Pounce].Get():nullptr;
    return S.Audio.IsValidIndex(Id)?S.Audio[Id].Get():nullptr;
}

float Gain(const FMix& Mix,float Master,float Distance,bool Covered)
{
    const float Direct=1.f-FMath::SmoothStep(200.f,Mix.Range,Distance);
    const float Through=Mix.Bus==EBus::Warning?.49f:.28f;
    return FMath::Clamp(Master,0.f,1.f)*Mix.Gain*Direct*(Covered?Through:1.f);
}

struct FVoice
{
    TWeakObjectPtr<UAudioComponent> Sound;
    FVector Direction;
    double Began;
    float Weight;
    int32 Id;
    uint32 Source;
};
constexpr int32 Skip=-2;
}

struct FMixer
{
    TArray<Field::FVoice,TInlineAllocator<9>> Playing;
    TWeakObjectPtr<USoundAttenuation> Pan;

    // Keep left and right warnings independent. Coalesce overlapping cues
    // from a cluster, retaining the most audible one rather than the first.
    int32 Choose(const Field::FVoice& Next,float& Level) const
    {
        using namespace Field;
        const FMix Mix=Profile(Next.Id);
        int32 Count=0,Least=INDEX_NONE;
        float Low=FLT_MAX;
        bool Threat=false;
        for(int32 I=0;I<Playing.Num();++I)
        {
            const auto& V=Playing[I];
            const EBus Bus=Profile(V.Id).Bus;
            Threat|=Bus==EBus::Warning;
            if(Bus!=Mix.Bus) continue;
            const float Age=float(Next.Began-V.Began);
            if(V.Id==Next.Id && V.Source==Next.Source && Age<Mix.Separation &&
                (Mix.Bus==EBus::Weapon || (V.Direction|Next.Direction)>.86))
                return V.Weight+.025f>=Next.Weight?Skip:I;
            ++Count;
            const float Value=V.Weight/(1.f+3.f*Age);
            if(Value<Low){Least=I;Low=Value;}
        }
        if(Threat && Mix.Bus!=EBus::Warning) Level*=.68f;
        Level/=FMath::Sqrt(1.f+.45f*Count);
        if(Count<Mix.Limit) return INDEX_NONE;
        return Next.Weight>Low?Least:Skip;
    }

    void Play(AVMState& S,const FVector& At,int32 Id,uint32 Source=0)
    {
        using namespace Field;
        USoundWave* Wave=Clip(S,Id);
        const auto* Listener=Cast<AVMPilot>(UGameplayStatics::GetPlayerPawn(&S,0));
        if(!IsValid(Wave) || !Listener || Listener->Volume<=0 || At.ContainsNaN()) return;
        const FMix Mix=Profile(Id);
        const FVector Ear=Listener->Origin();
        const FVector Offset=At-Ear;
        const float Distance=float(Offset.Size());
        if(Distance>=Mix.Range) return;
        // End the ray just short of a contact lying on the face of a wall.
        const FVector Dir=Offset.GetSafeNormal();
        const bool Covered=Distance>40 && !S.Clear(Ear,At-Dir*4.);
        float Level=Gain(Mix,Listener->Volume,Distance,Covered);
        if(Level<.004f) return;
        Playing.RemoveAllSwap([](const FVoice& V){return !V.Sound.IsValid() || !V.Sound->IsPlaying();});
        FVoice Next;
        Next.Direction=Dir;
        Next.Began=S.GetWorld()->GetTimeSeconds();
        Next.Weight=Level*(Id==Charge?3.f:Id==Roar?.6f:1.f);
        Next.Id=Id;
        Next.Source=Source;
        const int32 Slot=Choose(Next,Level);
        if(Slot==Skip) return;
        if(!Pan.IsValid())
        {
            Pan=NewObject<USoundAttenuation>(&S);
            auto& Settings=Pan->Attenuation;
            Settings.bSpatialize=true;
            Settings.bAttenuate=false; // Manual gain includes geometry and voice count.
            Settings.NonSpatializedRadiusStart=48;
            Settings.NonSpatializedRadiusEnd=10;
            Settings.StereoSpread=24;
            Settings.bApplyNormalizationToStereoSounds=true;
        }
        UAudioComponent* AC=UGameplayStatics::SpawnSoundAtLocation(&S,Wave,At,FRotator::ZeroRotator,Level,1,0,Pan.Get());
        if(!AC) return;
        if(Covered)
        {
            AC->SetLowPassFilterFrequency(Mix.Bus==EBus::Warning?3100.f:1650.f);
            AC->SetLowPassFilterEnabled(true);
        }
        Next.Sound=AC;
        if(Slot==INDEX_NONE) Playing.Add(Next);
        else
        {
            if(Playing[Slot].Sound.IsValid()) Playing[Slot].Sound->FadeOut(.012f,0);
            Playing[Slot]=Next;
        }
    }
};

static void Emit(AVMState& S,const FVector& At,int32 Id,uint32 Source=0)
{
    if(S.GetNetMode()==NM_DedicatedServer || !GEngine || !GEngine->UseSound()) return;
    if(!S.FieldMixer) S.FieldMixer=MakeShared<FMixer>();
    S.FieldMixer->Play(S,At,Id,Source);
}

bool Effect(AVMState& S,const FVector& At,int32 Cue)
{
    if(Cue==Blast || Cue==Roar || (Cue>=Pounce && Cue<=LockOn)) Emit(S,At,Cue);
    else return Cue>=Pounce; // Never route an unknown world effect to the UI bank.
    return true;
}

void Crown(AVMState& S,const FVector& At)
{
    Emit(S,At,Field::Charge);
}

void Muzzle(AVMState& S,const AVMPilot& Shooter,const FVector& At)
{
    // Local input already plays the shooter's report, before the network echo.
    if(Shooter.IsLocallyControlled() || uint32(Shooter.Kit.Gun)>=UE_ARRAY_COUNT(VM::Guns)) return;
    Emit(S,At,Shooter.Kit.Arm().Family,Shooter.GetUniqueID());
}

void Reset(AVMState& S)
{
    if(!S.FieldMixer) return;
    for(const auto& V:S.FieldMixer->Playing) if(V.Sound.IsValid()) V.Sound->Stop();
    S.FieldMixer.Reset();
}

#if !UE_BUILD_SHIPPING
bool Test(AVMPilot& P)
{
    using namespace Field;
    if(!P.State || !P.State->Test || !P.IsLocallyControlled() || P.GetNetMode()!=NM_Standalone) return false;
    auto& S=*P.State;
    int32 Checks=0,Errors=0;
    auto Expect=[&](bool Ok,const TCHAR* Why)
    {
        ++Checks;
        if(Ok) return;
        ++Errors;
        UE_LOG(LogTemp,Error,TEXT("VM FIELD AUDIO FAIL %s"),Why);
    };
    for(int32 Id:{int32(Pounce),int32(Crush),int32(LockOn),Charge,int32(Roar),int32(Blast),0,1,2,3,4,5})
    {
        const auto* Wave=Clip(S,Id);
        Expect(Wave && Wave->GetDuration()>0,TEXT("sound asset"));
        if(Id>=Pounce && Id<=LockOn) Expect(Wave && Wave->NumChannels==1,TEXT("mono windup"));
        const FMix Mix=Profile(Id);
        const float Near=Gain(Mix,1,100,false),Mid=Gain(Mix,1,Mix.Range*.5f,false);
        Expect(Near>Mid && Mid>0 && Gain(Mix,1,Mix.Range,false)==0,TEXT("range falloff"));
        Expect(Gain(Mix,0,100,false)==0 && Gain(Mix,.5f,100,false)==.5f*Near,TEXT("master volume"));
        Expect(Gain(Mix,1,100,true)>0 && Gain(Mix,1,100,true)<Near,TEXT("cover attenuation"));
    }
    Expect(!Effect(S,FVector::ZeroVector,13) && Effect(S,FVector::ZeroVector,999),TEXT("event routing"));

    FMixer Mix;
    auto Add=[&](int32 Id,uint32 Source,double Time,float Weight,FVector Dir)
    {
        const FVoice V{ {}, Dir,Time,Weight,Id,Source };
        const int32 Choice=Mix.Choose(V,Weight);
        if(Choice==INDEX_NONE) Mix.Playing.Add(V);
        else if(Choice!=Skip) Mix.Playing[Choice]=V;
        return Choice;
    };
    const FVector Left=-FVector::RightVector,Right=FVector::RightVector;
    Expect(Add(Pounce,0,0,.4f,Left)==INDEX_NONE,TEXT("first warning"));
    Expect(Add(Pounce,0,.02,.4f,Left)==Skip,TEXT("cluster coalesced"));
    Expect(Add(Pounce,0,.02,.4f,Right)==INDEX_NONE,TEXT("opposite bearing preserved"));
    Expect(Add(Pounce,0,.03,.55f,Right)==1,TEXT("nearest warning preferred"));
    Add(Crush,0,.04,.4f,Right);
    Add(LockOn,0,.05,.45f,Left);
    Expect(Add(Crush,0,.06,.05f,Left)==Skip,TEXT("distant cue dropped"));
    Expect(Add(Charge,0,.07,1.f,Left)>=0,TEXT("elite priority"));
    for(int32 I=0;I<90;++I)
    {
        Add(Blast,0,.1+I*.04,.25f,Right);
        Add(I%6,1+I%3,.1+I*.04,.25f,Right);
    }
    float Level=.3f;
    Mix.Choose(FVoice{{},Left,4,.4f,2,4},Level);
    Expect(Level<.3f,TEXT("gunfire subdued under warnings"));
    Expect(Mix.Playing.Num()==9 && Mix.Playing.ContainsByPredicate([](const FVoice& V){return V.Id==Charge;}),
        TEXT("separate bounded voices"));

    // Optional mixer pass on a machine with an audio device. No game clock
    // advance or generated PCM is required to inspect the actual components.
    const bool Live=FParse::Param(FCommandLine::Get(),TEXT("VMFieldReview"));
    if(Live)
    {
        TGuardValue<float> Volume(P.Volume,1.f);
        TGuardValue<FVMLevel> Arena(S.Level,FVMLevel());
        Reset(S);
        const FVector Ear=P.Origin();
        S.Level.Solids.Add(FBox(Ear+FVector(-100,180,-100),Ear+FVector(100,220,100)));
        const FVector Positions[]={Ear+Left*400,Ear+Right*400,Ear+FVector(650,0,0)};
        for(int32 I=0;I<3;++I)
        {
            Effect(S,Positions[I],Pounce+I);
            const auto* AC=S.FieldMixer && S.FieldMixer->Playing.IsValidIndex(I)?
                S.FieldMixer->Playing[I].Sound.Get():nullptr;
            const auto* Settings=AC?AC->GetAttenuationSettingsToApply():nullptr;
            Expect(AC && AC->IsPlaying() && AC->GetComponentLocation().Equals(Positions[I],.1),TEXT("world position"));
            Expect(Settings && AC->bAllowSpatialization && Settings->bSpatialize && !Settings->bAttenuate,TEXT("spatial voice"));
            // UE forwards the low-pass setter directly to its audio thread.
            // The component's gain is observable here on the game thread.
            Expect(AC && (AC->VolumeMultiplier<.30f)==(I==1),TEXT("covered voice quieter than open voices"));
        }
        Muzzle(S,P,Positions[0]);
        P.Volume=0;
        Effect(S,Positions[1],Blast);
        Expect(S.FieldMixer && S.FieldMixer->Playing.Num()==3,TEXT("no self echo or muted blast"));
        Reset(S);
        Expect(!S.FieldMixer,TEXT("stop on room change"));
    }
    UE_LOG(LogTemp,Display,TEXT("VM FIELD AUDIO checks=%d live=%d errors=%d"),Checks,int(Live),Errors);
    return !Errors;
}
#endif
}
