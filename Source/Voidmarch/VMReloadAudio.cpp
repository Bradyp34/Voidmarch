#include "VMReloadAudio.h"
#include "VMGame.h"
#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"

namespace VMArmory::ReloadAudio
{
constexpr int32 SampleRate=24000;
constexpr float BodyHz[]={315,260,227,445,204,131};
constexpr float BeatGain[]={.63f,.77f,1.f,.89f};

// Layer short contacts, friction and ringing metal directly at the beat.
// Times are milliseconds from contact. Each layer ends at zero.
TArray<int16> Render(int32 Family,int32 Beat)
{
    FRandomStream Random(173+Family*4+Beat);
    TArray<float> Mix;
    Mix.Reserve(SampleRate/4);
    auto Layer=[&](int32 Start,int32 Length)
    {
        const int32 Offset=Start*(SampleRate/1000),Count=Length*(SampleRate/1000);
        if(Offset+Count>Mix.Num()) Mix.SetNumZeroed(Offset+Count);
        return MakeArrayView(Mix.GetData()+Offset,Count);
    };
    auto Ring=[&](int32 Start,int32 Length,float Hz,float EndHz,float Level)
    {
        auto Out=Layer(Start,Length);
        for(int32 I=0;I<Out.Num();++I)
        {
            const float Age=float(I)/(Out.Num()-1);
            const float Phase=UE_TWO_PI*(float(I)/SampleRate)*(Hz+.5f*(EndHz-Hz)*Age);
            Out[I]+=Level*FMath::Sin(Phase)*FMath::Min(1.f,I/9.f)*FMath::Square(1.f-Age);
        }
    };
    auto Slide=[&](int32 Start,int32 Length,float Level,float Brightness)
    {
        auto Out=Layer(Start,Length);
        float Fast=0,Slow=0;
        for(int32 I=0;I<Out.Num();++I)
        {
            const float Noise=Random.FRandRange(-1.f,1.f);
            Fast+=Brightness*(Noise-Fast);
            Slow+=.08f*(Noise-Slow);
            const float Age=float(I)/(Out.Num()-1);
            Out[I]+=Level*(Fast-Slow)*FMath::Min(1.f,I/14.f)*(1.f-Age);
        }
    };
    auto Knock=[&](int32 At,float Hz,float Level)
    {
        Ring(At,63,Hz*1.16f,Hz,.57f*Level);
        Ring(At,32,Hz*2.71f,Hz*2.63f,.29f*Level);
        Ring(At,15,Hz*5.42f,Hz*5.42f,.17f*Level);
        Slide(At,24,.86f*Level,.82f);
    };

    const float Body=BodyHz[Family];
    constexpr float Tune[]={1.88f,1.19f,.91f,1.43f};
    Knock(0,Body*Tune[Beat],Beat==1?.61f:1.f);
    switch(Family)
    {
        case 0: // Curved magazine scraping the well, spring-driven bolt.
            if(Beat==0) Knock(13,784,.55f);
            if(Beat==1) {Slide(2,104,.57f,.43f); Knock(56,452,.47f);}
            if(Beat==2) {Knock(17,579,.74f); Ring(21,74,1640,1510,.11f);}
            if(Beat==3) {Slide(4,86,.55f,.62f); Knock(58,304,.92f); Knock(72,688,.44f);}
            break;
        case 1: // Two brass shells strike the sled slightly out of step.
            if(Beat==1 || Beat==3) Slide(5,114,.63f,.52f);
            for(int32 Shell=0;Shell<2;++Shell)
            {
                const int32 At=(Beat==3?48:7)+Shell*(Beat==1?38:22);
                const float Hz=Shell?1338.f:1192.f;
                Knock(At,Hz*.38f,.53f);
                Ring(At,105,Hz,Hz,.18f);
                Ring(At,69,Hz*2.36f,Hz*2.36f,.07f);
            }
            break;
        case 2: // A lateral carrier and the rail's collapsing or rising field.
            if(Beat==0) Ring(5,73,1460,921,.16f);
            if(Beat==1) {Slide(4,122,.54f,.56f); Ring(10,138,748,193,.19f);}
            if(Beat==2) {Knock(19,558,.78f); Ring(25,108,362,807,.17f);}
            if(Beat==3) {Ring(4,187,551,1780,.23f); Ring(5,141,1090,3140,.09f); Knock(92,393,.51f);}
            break;
        case 3: // Glass ampoules with a short pressure release at the seal.
            Slide(1,Beat==1?175:69,Beat==1?.45f:.24f,.93f);
            for(int32 Tube=0;Tube<3;++Tube)
            {
                const int32 At=5+Tube*(Beat==1?23:13);
                const float Hz=1702.f+Tube*185.f;
                Ring(At,93,Hz,Hz,.13f);
                Ring(At,39,Hz*2.18f,Hz*2.18f,.06f);
            }
            if(Beat==2) Knock(44,348,.66f);
            if(Beat==3) Ring(29,77,713,360,.23f);
            break;
        case 4: // Ratcheted bayonet lock and a pulsing, detuned coil.
            for(int32 Tooth=1;Tooth<=3;++Tooth)
                Knock(Tooth*(Beat==1?22:14),613-51*Tooth,.35f);
            if(Beat==1) Ring(10,132,321,112,.27f);
            if(Beat>=2)
            {
                const float Hz=Beat==2?196:294;
                Ring(7,186,Hz,Hz*1.25f,.28f);
                Ring(7,186,Hz+13,Hz*1.25f+8,.22f);
            }
            break;
        case 5: // Heavy drum, indexing teeth, then a deep locking impact.
            Ring(0,133,157,70,.35f);
            if(Beat==0) Knock(25,354,.62f);
            if(Beat==1) {Slide(3,155,.89f,.32f); Knock(39,255,.51f); Knock(96,201,.65f);}
            if(Beat==2) {Knock(24,128,.95f); Knock(49,231,.41f);}
            if(Beat==3) {Knock(33,331,.65f); Knock(56,248,.58f); Knock(91,127,.88f);}
            break;
    }

    TArray<int16> PCM;
    PCM.Reserve(Mix.Num());
    for(float Sample:Mix) PCM.Add(int16(25800.f*FMath::Tanh(Sample*BeatGain[Beat])));
    return PCM;
}
}

void VMArmory::PlayReloadCue(AVMState* State,int32 Family,int32 Beat,float Gain)
{
    using namespace ReloadAudio;
    if(!IsValid(State) || State->GetNetMode()==NM_DedicatedServer || !GEngine || !GEngine->UseSound()) return;
    if(Family<0 || Family>=UE_ARRAY_COUNT(BodyHz) || Beat<0 || Beat>=UE_ARRAY_COUNT(BeatGain)) return;
    const auto* Pilot=Cast<AVMPilot>(UGameplayStatics::GetPlayerPawn(State,0));
    const float Volume=Gain*(Pilot?Pilot->Volume:.7f);
    if(Volume<=0) return;

    // Only immutable PCM is shared. Each play needs its own consumable queue.
    static TArray<int16> Clips[UE_ARRAY_COUNT(BodyHz)][UE_ARRAY_COUNT(BeatGain)];
    auto& PCM=Clips[Family][Beat];
    if(PCM.IsEmpty()) PCM=Render(Family,Beat);
    auto* Wave=NewObject<USoundWaveProcedural>();
    Wave->SetSampleRate(SampleRate);
    Wave->NumChannels=1;
    Wave->Duration=float(PCM.Num())/SampleRate;
    Wave->bLooping=false;
    Wave->QueueAudio(reinterpret_cast<const uint8*>(PCM.GetData()),PCM.Num()*int32(sizeof(int16)));

    // Procedural queues emit silence on underflow. Explicitly stop the
    // auto-destroying voice after its tail, with 50 ms for mixer buffering.
    if(auto* Voice=UGameplayStatics::SpawnSound2D(State,Wave,Volume))
        Voice->StopDelayed(Wave->Duration+.05f);
}
