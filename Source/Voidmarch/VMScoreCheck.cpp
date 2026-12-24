#include "VMGame.h"
#if !UE_BUILD_SHIPPING
#include "VMScore.h"
#include "VMReloadAudio.h"
#include "Audio.h"
#include "AudioDevice.h"
#include "ISubmixBufferListener.h"
#include "Engine/World.h"
#include "Misc/FileHelper.h"

// Development-only master submix capture. The pilot stays in the base while
// the production music director receives a sequence of local encounter states.
namespace VMScore
{
namespace
{
enum class ECheckMix { Normal, NoMusic, EffectOnly, NoMaster };

struct FScene
{
    const TCHAR* Name;
    ETrack Track;
    int32 World,Leg;
    ECheckMix Mix=ECheckMix::Normal;
    int32 Screen=VM::None;
};

constexpr FScene Scenes[]={
    {TEXT("Hangar"),ETrack::Hangar,-1,0,ECheckMix::Normal,VM::Title},
    {TEXT("Earth"),ETrack::Earth,0,1},
    {TEXT("Settings"),ETrack::Earth,0,1,ECheckMix::Normal,VM::Settings},
    {TEXT("MusicMute"),ETrack::Earth,0,1,ECheckMix::NoMusic},
    {TEXT("EffectsOnly"),ETrack::Earth,0,1,ECheckMix::EffectOnly},
    {TEXT("Resume"),ETrack::Earth,0,1},
    {TEXT("MasterMute"),ETrack::Earth,0,1,ECheckMix::NoMaster},
    {TEXT("Guardian"),ETrack::Guardian,0,3},
    {TEXT("Luna"),ETrack::Luna,1,1},
    {TEXT("Mars"),ETrack::Mars,2,1},
    {TEXT("Europa"),ETrack::Europa,3,1},
    {TEXT("Belt"),ETrack::Belt,4,1},
    {TEXT("Ruins"),ETrack::Ruins,5,1},
    {TEXT("Deimos"),ETrack::Deimos,6,1},
    {TEXT("Io"),ETrack::Io,7,1},
    {TEXT("Titan"),ETrack::Titan,8,1},
    {TEXT("Neptune"),ETrack::Neptune,9,1},
    {TEXT("Finale"),ETrack::Finale,5,11},
    {TEXT("Return"),ETrack::Hangar,-1,0}
};

constexpr int32 SceneCount=UE_ARRAY_COUNT(Scenes);
constexpr double SecondsPerScene=3.25;

// UE normally skips rendering an inactive submix, which removes the silent
// intervals from recordings. Keep those frames for the two mute assertions.
struct FContinuousCapture final : ISubmixBufferListener
{
    virtual void OnNewSubmixBuffer(const USoundSubmix*,float*,int32,int32,int32,double) override {}
    virtual bool IsRenderingAudio() const override {return true;}
    virtual const FString& GetListenerName() const override
    {
        static const FString Name=TEXT("Voidmarch score verification");
        return Name;
    }
};

struct FCapture
{
    TSharedRef<FContinuousCapture,ESPMode::ThreadSafe> Listener=MakeShared<FContinuousCapture,ESPMode::ThreadSafe>();
    double Start=0;
    double Offset[SceneCount+1]={};
    int32 Index=INDEX_NONE;
    int32 MaxVoices=0;
    int32 Cue=0;
    bool PlayedEffect=false;
    bool Done=false;

    void Fail(const TCHAR* Why)
    {
        Done=true;
        UE_LOG(LogTemp,Error,TEXT("VM SCORE FAIL step=%d %s"),Index,Why);
        FPlatformMisc::RequestExitWithStatus(false,2);
    }

    void Finish(FAudioDevice& Device)
    {
        Done=true;
        float Channels=0,Rate=0;
        const auto& Samples=Device.StopRecording(nullptr,Channels,Rate);
        Device.UnregisterSubmixBufferListener(Listener,Device.GetMainSubmixObject());
        const int32 Count=FMath::RoundToInt(Channels),Hz=FMath::RoundToInt(Rate);
        if(Count<1 || Hz<8000 || Samples.IsEmpty() || Samples.Num()%Count)
            return Fail(TEXT("Missing master output"));
        const int32 Frames=Samples.Num()/Count;
        UE_LOG(LogTemp,Display,TEXT("VM SCORE capture=%.4f clock=%.4f"),double(Frames)/Hz,Offset[SceneCount]);

        // Keep the complete stereo or surround recording for listening,
        // including the transitions outside the measurement windows.
        TArray<int16> PCM;
        PCM.Reserve(Samples.Num());
        float Peak=0;
        for(float Sample:Samples)
        {
            if(!FMath::IsFinite(Sample)) return Fail(TEXT("Non-finite sample"));
            Peak=FMath::Max(Peak,FMath::Abs(Sample));
            PCM.Add(int16(FMath::RoundToInt(32767.f*FMath::Clamp(Sample,-1.f,1.f))));
        }
        TArray<uint8> Wav;
        SerializeWaveFile(Wav,reinterpret_cast<const uint8*>(PCM.GetData()),PCM.Num()*int32(sizeof(int16)),Count,Hz);
        if(!FFileHelper::SaveArrayToFile(Wav,*(FPaths::ProjectSavedDir()/TEXT("ScoreMix.wav"))))
            return Fail(TEXT("Cannot write ScoreMix.wav"));
        if(FMath::Abs(double(Frames)/Hz-Offset[SceneCount])>.4)
            return Fail(TEXT("Mixer time and recorded duration disagree"));
        if(Peak>=1.f) return Fail(TEXT("Mix clipped"));
        if(MaxVoices!=2) return Fail(TEXT("No overlapping tracks during transitions"));

        double EarthRMS=0;
        for(int32 I=0;I<SceneCount;++I)
        {
            // Ignore the first 1.8 s of each transition and leave a margin for
            // mixer command latency at both ends. Measure every output channel.
            const int32 First=FMath::RoundToInt32((Offset[I]+1.8)*Hz)*Count;
            const int32 End=FMath::Min(Frames,FMath::RoundToInt32((Offset[I+1]-.2)*Hz))*Count;
            if(End<=First) return Fail(TEXT("Missing measurement interval"));
            double Energy=0;
            float High=0;
            for(int32 J=First;J<End;++J)
            {
                Energy+=FMath::Square(double(Samples[J]));
                High=FMath::Max(High,FMath::Abs(Samples[J]));
            }
            const double RMS=FMath::Sqrt(Energy/(End-First));
            const auto& Scene=Scenes[I];
            if(Scene.Track==ETrack::Earth && Scene.Screen==VM::None && Scene.Mix==ECheckMix::Normal)
                EarthRMS=RMS;
            if(Scene.Screen==VM::Settings && RMS>=EarthRMS)
                return Fail(TEXT("Settings did not soften the planet mix"));
            const bool Muted=Scene.Mix==ECheckMix::NoMusic || Scene.Mix==ECheckMix::NoMaster;
            UE_LOG(LogTemp,Display,TEXT("VM SCORE MIX scene=%s start=%.3f rms=%.7f peak=%.7f"),
                Scene.Name,Offset[I],RMS,High);
            if(Muted?High>.00006f:RMS<.0001)
            {
                Index=I;
                return Fail(Muted?TEXT("Mute leaked audio"):TEXT("Expected audible output"));
            }
        }
        UE_LOG(LogTemp,Display,TEXT("VM SCORE COMPLETE scenes=%d voices=%d rate=%d channels=%d seconds=%.3f peak=%.6f errors=0"),
            SceneCount,MaxVoices,Hz,Count,double(Frames)/Hz,Peak);
        FPlatformMisc::RequestExitWithStatus(false,0);
    }
};
}

void Check(AVMPilot& P,float Dt)
{
    static FCapture Capture;
    if(Capture.Done) return;
    if(P.GetNetMode()!=NM_Standalone || !P.IsLocallyControlled() || !P.State || P.State->Test || P.State->Run.Stage!=VM::Base)
        return Capture.Fail(TEXT("Use the isolated standalone base"));
    auto Device=P.GetWorld()->GetAudioDevice();
    if(!Device) return Capture.Fail(TEXT("Audio device unavailable"));
    const double Now=Device->GetAudioTime();
    if(Capture.Index==INDEX_NONE)
    {
        Capture.Start=Now;
        Capture.Index=0;
        Device->RegisterSubmixBufferListener(Capture.Listener,Device->GetMainSubmixObject());
        Device->StartRecording(nullptr,float(SecondsPerScene*SceneCount));
    }
    const double Time=Now-Capture.Start;
    if(Time-Capture.Offset[Capture.Index]>=SecondsPerScene)
    {
        Capture.Offset[++Capture.Index]=Time;
        Capture.PlayedEffect=false;
        if(Capture.Index==SceneCount) return Capture.Finish(*Device);
    }

    const auto& Scene=Scenes[Capture.Index];
    const double Elapsed=Time-Capture.Offset[Capture.Index];
    auto Input=P.State->Run;
    const bool Expanded=Scene.World>=6;
    Input.World=Expanded?Scene.World-5:Scene.World;
    Input.VisitVersion=Expanded?7:0;
    Input.Itinerary=Expanded?VMTravel::Roll(100004):0;
    Input.Leg=Scene.Leg;
    Input.Serial=100+(Scene.World+1)*16+Scene.Leg;
    Input.Stage=Scene.Leg?VM::Fight:VM::Base;
    Input.WaveBand=1;
    Input.Countdown=0;
    Input.Remaining=Scene.Leg?6:0;
    const bool NoMusic=Scene.Mix==ECheckMix::NoMusic || Scene.Mix==ECheckMix::EffectOnly;
    TGuardValue<float> Music(P.Music,NoMusic?0.f:.55f);
    TGuardValue<float> Master(P.Volume,Scene.Mix==ECheckMix::NoMaster?0.f:.72f);
    TGuardValue<int32> Screen(P.Screen,Scene.Screen);
    Tick(P,Input,Dt);
    // Rehearse the real shot, hit and reload sounds at gameplay levels over
    // the guardian loop. No weapon, currency or encounter state is touched.
    if(Scene.Track==ETrack::Guardian)
    {
        constexpr float At[]={1.36f,1.46f,1.56f,1.66f,1.76f,1.86f,2.08f,2.32f,2.64f,2.91f};
        while(Capture.Cue<int32(UE_ARRAY_COUNT(At)) && Elapsed>=At[Capture.Cue])
        {
            const int32 Beat=Capture.Cue++;
            if(Beat<6)
            {
                P.State->Sound(0,.54f);
                P.State->Sound(Beat==5?10:9,Beat==5?.51f:.22f,1.35f);
            }
            else VMArmory::PlayReloadCue(P.State,0,Beat-6,.54f);
        }
    }
    const int32 Live=Voices(P);
    Capture.MaxVoices=FMath::Max(Capture.MaxVoices,Live);
    if(Live>2) return Capture.Fail(TEXT("Too many music voices"));
    if(Elapsed>2.8 && Scene.Mix==ECheckMix::Normal && (Current(P)!=Scene.Track || Live!=1))
        return Capture.Fail(TEXT("Wrong track or unsettled crossfade"));
    if(Elapsed>2.25 && !Capture.PlayedEffect && (Scene.Mix==ECheckMix::EffectOnly || Scene.Mix==ECheckMix::NoMaster))
    {
        Capture.PlayedEffect=true;
        P.State->Sound(7,.75f); // The same confirmation must survive music mute and vanish under master mute.
    }
}
}
#endif
