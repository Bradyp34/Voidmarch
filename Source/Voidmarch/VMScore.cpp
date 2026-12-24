#include "VMScore.h"
#include "VMGame.h"
#include "Components/AudioComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"

namespace VMScore
{
namespace
{
constexpr const TCHAR* Names[]={
    TEXT("Hangar"), TEXT("Earth"), TEXT("Luna"), TEXT("Mars"), TEXT("Europa"),
    TEXT("Belt"), TEXT("Ruins"), TEXT("Guardian"), TEXT("Finale"),
    TEXT("Deimos"), TEXT("Io"), TEXT("Titan"), TEXT("Neptune")
};
static_assert(UE_ARRAY_COUNT(Names)==int(ETrack::Count));

FSoftObjectPath Path(int32 Index)
{
    return FSoftObjectPath(FString::Printf(TEXT("/Game/Audio/Score/%s.%s"),Names[Index],Names[Index]));
}

struct FMix
{
    ETrack Track;
    float Gain;
    float Cutoff;
};

ETrack RegionalTrack(int32 Id)
{
    // The two boss cues precede the expansion in the track table.
    return Id<6?ETrack(int(ETrack::Earth)+Id):ETrack(int(ETrack::Deimos)+Id-6);
}

FMix Scene(const FVMRun& R,int32 Screen,bool Down)
{
    const bool Base=R.Stage==VM::Base || R.Stage==VM::Extracted || R.World<0 || R.World>=6;
    const bool Active=R.Stage==VM::Fight && R.WaveBand>0 && R.Countdown<=0;
    const bool Quiet=Screen==VM::Pause || Screen==VM::Squad || Screen==VM::Backpack ||
        Screen==VM::Settings || Screen==VM::Keys || Screen==VM::RouteMap ||
        Screen==VM::Shop || Screen==VM::Loot || Screen==VM::EchoVault || Screen==VM::Junction;

    FMix Mix={ETrack::Hangar,.68f,20000};
    if(!Base)
    {
        const auto Planet=RegionalTrack(R.Destination());
        if(R.Stage==VM::Lost) Mix={Planet,.15f,630};
        else if(!Active) Mix={Planet,.28f,2500};
        else if(R.Boss()) Mix={R.FinalBoss()?ETrack::Finale:ETrack::Guardian,.51f,20000};
        else Mix={Planet,.46f,20000};

        if(Down){Mix.Gain*=.55f;Mix.Cutoff=930;}
    }
    if(Quiet)
    {
        Mix.Gain*=.62f;
        Mix.Cutoff=FMath::Min(Mix.Cutoff,1750.f);
    }
    return Mix;
}
}

struct FPlayer
{
    // Keep one async handle per world. UE streams the chunks of the active waves.
    TSharedPtr<FStreamableHandle> Library;
    float Position[int(ETrack::Count)]={};
    float Retry=0;
    float Gain=0;
    float Cutoff=20000;
    struct FVoice
    {
        TWeakObjectPtr<UAudioComponent> Audio;
        ETrack Track=ETrack::Count;
        float Fade=0;
        float Length=0;
        float LastGain=-1,LastCutoff=-1;
        void Stop()
        {
            if(auto* AC=Audio.Get()) AC->Stop();
            *this={};
        }
    };
    FVoice Slots[2];

    FPlayer()
    {
        TArray<FSoftObjectPath> Paths;
        for(int32 I=0;I<int(ETrack::Count);++I) Paths.Add(Path(I));
        Library=UAssetManager::GetStreamableManager().RequestAsyncLoad(Paths);
    }

    void Step(AVMPilot& P,const FMix& Mix,float Dt)
    {
        if(Library && !Library->HasLoadCompleted()) return;
        Retry=FMath::Max(0.f,Retry-Dt);
        const float Volume=P.Volume*P.Music;
        Gain=FMath::FInterpTo(Gain,Mix.Gain,Dt,5.f);
        Cutoff=FMath::FInterpTo(Cutoff,Mix.Cutoff,Dt,6.f);
        FVoice* Free=nullptr;
        bool Playing=false;
        for(auto& V:Slots)
        {
            auto* AC=V.Audio.Get();
            if(!AC || !AC->IsPlaying())
            {
                V={};
                Free=&V;
                continue;
            }
            float& Time=Position[int(V.Track)];
            Time=FMath::Fmod(Time+Dt,V.Length);
            Playing|=V.Track==Mix.Track;
        }

        // Track identity spans rooms. A fast third transition waits for a
        // free voice instead of hard-cutting a track or stacking more loops.
        if(!Playing && Volume>0 && Free && Retry<=0)
        {
            const int32 Id=int(Mix.Track);
            auto* Wave=Cast<USoundWave>(Path(Id).ResolveObject());
            UAudioComponent* AC=Wave && Wave->Duration>0?
                UGameplayStatics::CreateSound2D(&P,Wave,.001f):nullptr;
            if(AC)
            {
                AC->bIsMusic=true;
                AC->bAlwaysPlay=true;
                AC->SetLowPassFilterEnabled(true);
                AC->SetLowPassFilterFrequency(Cutoff);
                AC->Play(Position[Id]);
                Free->Audio=AC;
                Free->Track=Mix.Track;
                Free->Length=Wave->Duration;
                Playing=true;
            }
            else Retry=1.f;
        }

        for(auto& V:Slots)
        {
            auto* AC=V.Audio.Get();
            if(!AC) continue;
            if(Volume<=0){V.Stop();continue;}
            const bool Selected=Mix.Track==V.Track;
            const float Seconds=Playing?1.25f:.22f;
            V.Fade=FMath::FInterpConstantTo(V.Fade,Selected?1.f:0.f,Dt,1.f/Seconds);
            if(!Selected && V.Fade<=0){V.Stop();continue;}
            const float Weight=FMath::Sin(UE_HALF_PI*V.Fade);
            // Stable passages should not enqueue a pair of render commands every frame.
            if(FMath::Abs(V.LastCutoff-Cutoff)>1.f)
                AC->SetLowPassFilterFrequency(V.LastCutoff=Cutoff);
            const float Level=Volume*Gain*Weight;
            if(FMath::Abs(V.LastGain-Level)>.00001f)
                AC->SetVolumeMultiplier(V.LastGain=Level);
        }
    }
};

void Tick(AVMPilot& P,const FVMRun& Run,float Dt)
{
    if(!P.IsLocallyControlled() || !P.State || !P.GetWorld()->AllowAudioPlayback() || Dt<=0) return;
    auto& Score=P.State->Score;
    if(!Score)
    {
        if(P.Volume<=0 || P.Music<=0) return;
        Score=MakeShared<FPlayer>();
    }
    Score->Step(P,Scene(Run,P.Screen,P.Kit.HP<=0),Dt);
}

void Stop(AVMState& S)
{
    if(!S.Score) return;
    for(auto& V:S.Score->Slots) V.Stop();
    S.Score.Reset();
}

#if !UE_BUILD_SHIPPING
ETrack Current(const AVMPilot& P)
{
    const FPlayer::FVoice* Loudest=nullptr;
    if(P.State && P.State->Score)
        for(const auto& V:P.State->Score->Slots)
            if(V.Audio.IsValid() && (!Loudest || V.Fade>Loudest->Fade)) Loudest=&V;
    return Loudest?Loudest->Track:ETrack::Count;
}

int32 Voices(const AVMPilot& P)
{
    int32 Count=0;
    if(P.State && P.State->Score)
        for(const auto& V:P.State->Score->Slots) Count+=int(V.Audio.IsValid() && V.Audio->IsPlaying());
    return Count;
}

bool Verify()
{
    for(int I=0;I<int(ETrack::Count);++I)
    {
        auto* Wave=Cast<USoundWave>(Path(I).TryLoad());
        if(!Wave || !Wave->bLooping || Wave->NumChannels!=2 || Wave->Duration<48.f || Wave->Duration>68.f)
        {
            UE_LOG(LogTemp,Error,TEXT("VM SCORE FAIL asset %s"),Names[I]);
            return false;
        }
    }
    FVMRun Run;
    int32 Count=0;
    for(int32 Seed:{0,481537,100004})
    {
        Run.VisitVersion=Seed?7:0;
        Run.Itinerary=Seed?VMTravel::Roll(Seed):0;
        for(Run.World=0;Run.World<VMTravel::Stops;++Run.World)
        {
            for(Run.Leg=1;Run.Leg<=Run.RoomCount();++Run.Leg)
            {
                ++Count;
                const auto Planet=RegionalTrack(Run.Destination());
                Run.Stage=VM::Fight; Run.WaveBand=0; Run.Countdown=0;
                const auto Wait=Scene(Run,VM::None,false);
                Run.WaveBand=1;
                const auto Live=Scene(Run,VM::None,false);
                const auto Map=Scene(Run,VM::RouteMap,false);
                const auto Down=Scene(Run,VM::None,true);
                const auto Expected=Run.FinalBoss()?ETrack::Finale:Run.Boss()?ETrack::Guardian:Planet;
                if(Wait.Track!=Planet || Live.Track!=Expected || Wait.Gain>=Live.Gain ||
                    Map.Track!=Expected || Map.Gain>=Live.Gain || Down.Gain>=Live.Gain) return false;
                for(int Stage:{VM::Gate,VM::Reward,VM::Lost})
                {
                    Run.Stage=Stage;
                    if(Scene(Run,VM::None,false).Track!=Planet) return false;
                }
                Run.Stage=VM::Extracted;
                if(Scene(Run,VM::None,false).Track!=ETrack::Hangar) return false;
            }
        }
    }
    UE_LOG(LogTemp,Display,TEXT("VM SCORE assets=%d scenes=%d"),int(ETrack::Count),Count);
    return true;
}
#endif
}
