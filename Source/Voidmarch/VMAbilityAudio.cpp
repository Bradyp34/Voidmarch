#include "VMAbilityAudio.h"
#include "VMGame.h"
#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWaveProcedural.h"

namespace VMAbility
{
namespace
{
constexpr int32 CueRate=24000;
enum class EVoice { Metal, Arc, Fire, Glass, Spores, Gravity, Rift, Heal, Cycle, Shield };
struct FTimbre
{
    EVoice Voice;
    float Root,Interval;
};
// Use the same note and interval from cast through recovery. Indexed by cue ID.
constexpr FTimbre Voices[]={
    {EVoice::Metal,196,1.50f},  // Shatter
    {EVoice::Arc,370,1.41f},
    {EVoice::Fire,220,1.20f},
    {EVoice::Glass,523,1.50f},
    {EVoice::Spores,294,1.12f},
    {EVoice::Gravity,147,1.33f},
    {EVoice::Rift,247,1.41f},
    {EVoice::Heal,392,1.25f},
    {EVoice::Metal,165,1.33f},  // Vanguard
    {EVoice::Heal,330,1.50f},
    {EVoice::Cycle,440,1.33f},
    {EVoice::Fire,262,1.50f},
    {EVoice::Rift,311,1.20f},
    {EVoice::Shield,349,1.50f},
    {EVoice::Arc,233,1.50f},
    {EVoice::Glass,466,1.33f},
    {EVoice::Gravity,175,1.41f},
    {EVoice::Cycle,294,1.50f},
    {EVoice::Spores,392,1.50f},
    {EVoice::Cycle,494,1.25f},
    {EVoice::Glass,415,1.20f},
    {EVoice::Shield,196,1.25f},
    {EVoice::Glass,622,1.41f},  // Glacier
    {EVoice::Gravity,123,1.20f}, // Singularity
    {EVoice::Arc,392,1.33f},    // Thunder lance
    {EVoice::Fire,185,1.41f}    // Solar eruption
};
static_assert(UE_ARRAY_COUNT(Voices)==UE_ARRAY_COUNT(VM::Powers)+UE_ARRAY_COUNT(VM::Ops));

bool ValidCue(int32 Id,int32 Beat)
{
    return Id>=0 && Id<int32(UE_ARRAY_COUNT(Voices)) && Beat>=0 && Beat<4 &&
        (Beat!=1 || VM::IsGrenade(PowerIndex(Id)));
}
}

TArray<int16> RenderCue(int32 Id,int32 Beat)
{
    if(!ValidCue(Id,Beat)) return {};
    const auto& Timbre=Voices[Id];
    const float H=Timbre.Root,Upper=H*Timbre.Interval;
    FRandomStream Noise(839+Id*4+Beat);
    TArray<float> Mix;
    Mix.Reserve(CueRate/2);
    // Time in milliseconds. A positive initial frequency sweeps linearly
    // to EndHz. Zero selects filtered noise with the same attack and tail.
    auto Layer=[&](int32 At,int32 Length,float StartHz,float EndHz,float Gain,int32 Attack=2)
    {
        const int32 Begin=At*(CueRate/1000),SampleCount=Length*(CueRate/1000);
        if(Begin+SampleCount>Mix.Num()) Mix.SetNumZeroed(Begin+SampleCount);
        float Low=0,High=0;
        for(int32 I=0;I<SampleCount;++I)
        {
            const float T=float(I)/(SampleCount-1);
            const float Fade=FMath::Min(1.f,float(I)/(Attack*(CueRate/1000)))*FMath::Square(1.f-T);
            float Sample;
            if(StartHz>0)
            {
                const float Hz=StartHz+.5f*T*(EndHz-StartHz);
                Sample=FMath::Sin(UE_TWO_PI*Hz*(float(I)/CueRate));
            }
            else
            {
                const float White=Noise.FRandRange(-1.f,1.f);
                High+=.67f*(White-High);
                Low+=.08f*(White-Low);
                Sample=High-Low;
            }
            Mix[Begin+I]+=Gain*Fade*Sample;
        }
    };

    if(Beat==3)
    {
        // A quiet rising pair. The longer gap identifies an operator tactical.
        Layer(0,104,H+196,H+196,.34f,5);
        Layer(IsPower(Id)?39:69,140,Upper+196,Upper+196,.29f,6);
    }
    else if(Beat==1)
    {
        Layer(0,136,0,0,.37f,12);
        Layer(0,76,H*3,H,.43f);
        Layer(22,95,Upper*3,Id?H:Upper*2,.22f);
        if(Id==1) Layer(36,49,0,0,.41f);
    }
    else
    {
        const bool Hit=Beat==2;
        // Short anticipatory rise on activation, low decaying body on impact.
        if(Hit)
        {
            const bool Support=Timbre.Voice==EVoice::Heal || Id==18;
            Layer(0,252,85+H*.29f,48,Support?.22f:.66f);
            Layer(0,72,0,0,Support?.17f:.58f);
        }
        else
        {
            Layer(0,135,H*.72f,Upper,.38f,7);
            Layer(0,59,0,0,.28f);
        }
        const int32 Tail=Hit?308:142;
        const float Level=Hit?.46f:.23f;
        switch(Timbre.Voice)
        {
            case EVoice::Metal:
                Layer(0,Tail,H*1.6f,H*.51f,Level);
                for(int32 J=0;J<5;++J)
                    Layer(J*J*5,75,Upper*(3+J),H*(4+J),Level*.37f,1);
                break;
            case EVoice::Arc:
                for(int32 J=0;J<4;++J)
                {
                    Layer(J*29,42,Upper*(J+2),H,Level*.79f,1);
                    Layer(J*29,21,0,0,Level,1);
                }
                Layer(13,Tail,H,H*.63f,Level*.49f);
                break;
            case EVoice::Fire:
                Layer(3,Tail,0,0,Level*1.31f,18);
                Layer(0,Tail,H,H*.29f,Level);
                for(int32 J=0;J<8;++J) Layer(Noise.RandRange(9,Tail-14),13,0,0,Level,1);
                break;
            case EVoice::Glass:
                for(int32 J=0;J<5;++J)
                {
                    const float Chime=(J%2?Upper:H)*(1.6f+.58f*J);
                    Layer(J*23,Tail,Chime,Chime*1.005f,Level*.49f);
                }
                break;
            case EVoice::Spores:
                Layer(5,Tail,0,0,Level*.67f,25);
                for(int32 J=0;J<5;++J)
                    Layer(J*27,78,H*(.68f+.22f*J),Upper*2,Level*.72f,5);
                break;
            case EVoice::Gravity:
                Layer(0,Tail,Upper*2,H*.27f,Level);
                Layer(12,Tail,H*2,64,Level*.79f,28);
                Layer(8,Tail,0,0,Level*.61f,63);
                break;
            case EVoice::Rift:
                Layer(3,Tail,H,Upper*2,Level*.76f,9);
                Layer(5,Tail,Upper*2,H,Level*.65f);
                Layer(47,Tail,H+9,Upper*2+14,Level*.41f,7);
                break;
            case EVoice::Heal:
                Layer(0,Tail,H,H,Level*.7f,14);
                Layer(45,Tail,Upper,Upper,Level*.63f,16);
                Layer(86,Tail,H*2,H*2,Level*.46f,19);
                break;
            case EVoice::Cycle:
                for(int32 J=0;J<3;++J)
                {
                    Layer(J*34,69,H*(J+1),Upper*(J+1),Level*.87f);
                    Layer(J*34,25,0,0,Level*.71f);
                }
                break;
            case EVoice::Shield:
                Layer(0,Tail,H,H,Level);
                Layer(0,Tail,H+12,H+4,Level*.71f);
                Layer(41,Tail,Upper*2,Upper,Level*.53f,12);
                break;
        }
    }
    TArray<int16> PCM;
    PCM.Reserve(Mix.Num());
    for(float Sample:Mix) PCM.Add(int16(24300.f*FMath::Tanh(Sample)));
    return PCM;
}

void Sound(AVMState* State,const FVector& At,int32 Id,int32 Beat,float Gain)
{
#if !UE_BUILD_SHIPPING
    if(IsValid(State) && State->Test && FParse::Param(FCommandLine::Get(),TEXT("VMAbilityReview")))
        UE_LOG(LogTemp,Display,TEXT("VM REEL CUE %d %d %.6f %.2f"),Id,Beat,State->GetWorld()->GetTimeSeconds(),Gain);
#endif
    if(!ValidCue(Id,Beat) || !IsValid(State) || State->GetNetMode()==NM_DedicatedServer ||
        !GEngine || !GEngine->UseSound() || Gain<=0) return;
    const auto* Pilot=Cast<AVMPilot>(UGameplayStatics::GetPlayerPawn(State,0));
    if(!Pilot || Pilot->Volume<=0) return;
    const float Distance=FVector::Dist(Pilot->Origin(),At);
    const float Volume=Gain*Pilot->Volume*(1.f-FMath::SmoothStep(210.f,2600.f,Distance));
    if(Volume<=.001f) return;

    // Preserve local feedback. Limit overlapping world cues per play session
    // and coalesce simultaneous copies of the same ability and beat.
    struct FActiveCue { TWeakObjectPtr<UAudioComponent> Voice; int32 Id,Beat; };
    static TArray<FActiveCue> Active;
    const bool Limited=Distance>160.f || (Distance>50.f && Gain<.5f && Beat!=3);
    if(Limited)
    {
        Active.RemoveAllSwap([](const FActiveCue& Cue){return !Cue.Voice.IsValid() || !Cue.Voice->IsPlaying();});
        int32 WorldVoices=0;
        for(const auto& Cue:Active)
        {
            if(Cue.Voice->GetWorld()!=State->GetWorld()) continue;
            if((Cue.Id==Id && Cue.Beat==Beat) || ++WorldVoices>=4) return;
        }
    }
    // Cache PCM only. Procedural queues are consumed by individual voices.
    static TArray<int16> Cache[UE_ARRAY_COUNT(Voices)][4];
    auto& PCM=Cache[Id][Beat];
    if(PCM.IsEmpty()) PCM=RenderCue(Id,Beat);
    auto* Wave=NewObject<USoundWaveProcedural>();
    Wave->SetSampleRate(CueRate);
    Wave->NumChannels=1;
    Wave->Duration=float(PCM.Num())/CueRate;
    Wave->bLooping=false;
    Wave->QueueAudio(reinterpret_cast<const uint8*>(PCM.GetData()),PCM.Num()*int32(sizeof(int16)));

    UAudioComponent* Voice=nullptr;
    if(Beat==2 && Distance>160.f)
    {
        auto* Spatial=NewObject<USoundAttenuation>(Wave);
        Spatial->Attenuation.bSpatialize=true;
        Spatial->Attenuation.bAttenuate=false; // Distance gain already applied above.
        Voice=UGameplayStatics::SpawnSoundAtLocation(State,Wave,At,FRotator::ZeroRotator,Volume,1,0,Spatial);
    }
    else Voice=UGameplayStatics::SpawnSound2D(State,Wave,Volume);
    if(Voice)
    {
        // Empty procedural streams emit silence indefinitely until stopped.
        Voice->StopDelayed(Wave->Duration+.05f);
        if(Limited) Active.Add(FActiveCue{Voice,Id,Beat});
    }
}
}
