#pragma once
#include "CoreMinimal.h"

namespace VMHandling
{
    // Keep the longest barrel plus its 17 cm flash inside a 34 cm capsule.
    // This is a render transform only. Both optic and shot stay in camera space.
    inline constexpr float DepthScale=.21f;

    struct FSight
    {
        float RaiseSeconds, LowerSeconds, TargetFOV;
    };
    inline constexpr FSight Sights[]={
        {.160f,.125f,69.f}, // pulse
        {.195f,.148f,74.f}, // splitbarrel
        {.225f,.160f,53.f}, // rail
        {.145f,.115f,72.f}, // needler
        {.175f,.135f,66.f}, // beam
        {.210f,.155f,70.f}  // cinder
    };

    inline float Blend(float Aim) {return Aim*Aim*(3.f-2.f*Aim);}

    // Accumulate once per trigger. The server advances this for ballistics,
    // and a guest advances its own copy for a responsive local sight.
    struct FSpread
    {
        int32 Gun=INDEX_NONE,Room=INDEX_NONE;
        float Bloom=0;

        void Advance(float Dt)
        {
            Bloom=FMath::Max(0.f,Bloom-2.f*Dt);
        }
        float Read(int32 Id,int32 Serial) const
        {
            return Gun==Id && Room==Serial?Bloom:0.f;
        }
        void Fire(int32 Id,int32 Serial)
        {
            Bloom=FMath::Min(1.f,Read(Id,Serial)+.37f);
            Gun=Id;
            Room=Serial;
        }
    };

    struct FRecoil
    {
        float Pitch=0,Yaw=0,Lift=0,Drift=0,Active=0;
        int32 Gun=INDEX_NONE,Index=0;

        void Fire(int32 Id,int32 Family,float Force,float AimBlend,float Stability,bool Crouched)
        {
            if(AimBlend<=0) return;
            if(Id!=Gun) *this={};
            Gun=Id;
            // Pulse, splitbarrel, rail, needler, beam, cinder. Predictable
            // lateral pulls let a player learn a burst and steer against it.
            constexpr float Gain[]={.55f,.235f,.24f,.5f,.68f,.22f};
            static_assert(UE_ARRAY_COUNT(Gain)==UE_ARRAY_COUNT(Sights));
            constexpr float Pattern[]={.12f,.22f,.28f,.07f,-.23f,-.36f,-.21f,.05f,.29f,.18f,-.28f,-.18f};
            const float Rise=Force*Gain[Family]*AimBlend*(Crouched?.82f:1.f)/
                             FMath::Sqrt(FMath::Max(1.f,Stability));
            Lift=FMath::Min(.88f,Lift+Rise);
            const float Side=(Id%2?-1.f:1.f)*(Family==2?.23f:.5f);
            Drift=FMath::Clamp(Drift+Rise*Pattern[Index]*Side,-.12f,.12f);
            Index=(Index+1)%UE_ARRAY_COUNT(Pattern);
            Active=.13f;
        }

        void Advance(float Dt)
        {
            if(Gun==INDEX_NONE || Dt<=0) return;
            // Exact spring response on either side of the end of a burst.
            // Splitting there keeps the same recovery at 30, 60 and 120 Hz.
            auto Step=[&](float Delta,float Decay)
            {
                if(Delta<=0) return;
                // A single shot peaks about 115 ms after firing. Even the
                // heaviest launcher stays under 0.36 degrees on a tap.
                constexpr float Rise=14.f;
                const float A=FMath::Exp(-Rise*Delta),B=FMath::Exp(-Decay*Delta);
                const float K=Rise/(Rise-Decay)*(B-A);
                Pitch=Pitch*A+Lift*K;
                Yaw=Yaw*A+Drift*K;
                Lift*=B;
                Drift*=B;
            };
            const float Burst=FMath::Min(Active,Dt);
            Active-=Burst;
            if(Active<=0) Index=0;
            Step(Burst,5.f);
            Step(Dt-Burst,9.f);
            if(Active<=0 && Pitch+Lift+FMath::Abs(Yaw)+FMath::Abs(Drift)<.0001f) *this={};
        }

        // Spend opposite input on the weapon first. Returning the camera
        // after a compensated burst must not pull it below the target.
        void Counter(float& YawDelta,float& PitchDelta)
        {
            auto Consume=[](float& Input,float& Offset,float& Load)
            {
                if(Input*Offset>=0) return;
                const float Applied=FMath::Clamp(-Input,FMath::Min(0.f,Offset),FMath::Max(0.f,Offset));
                Input+=Applied;
                Offset-=Applied;
                Load-=FMath::Clamp(Applied,FMath::Min(0.f,Load),FMath::Max(0.f,Load));
            };
            Consume(YawDelta,Yaw,Drift);
            Consume(PitchDelta,Pitch,Lift);
        }
    };

    // Match pixels of travel near the reticle as the projection narrows.
    inline float LookScale(float HipFOV,float CurrentFOV)
    {
        return FMath::Tan(FMath::DegreesToRadians(CurrentFOV*.5f))/
               FMath::Tan(FMath::DegreesToRadians(HipFOV*.5f));
    }

    // Carry the fractional frame of an automatic burst, never time spent idle.
    inline float AfterShot(float Remaining,float Period,bool Continuous)
    {
        // A guest RPC can arrive early within the server's jitter allowance.
        // Charge that time to the next shot rather than shortening the period.
        if(Remaining>0) return Period+Remaining;
        return Period+(Continuous?FMath::Max(Remaining,-FMath::Min(Period*.9f,1.f/30.f)):0.f);
    }
}
