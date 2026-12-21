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

    // Exact solution of the coupled rise and decay. Sampling at different
    // frame rates yields the same pitch at a given time after the shot.
    inline void AdvanceRecoil(float& Pitch,float& Impulse,float Dt)
    {
        constexpr float Rise=46.f,Return=10.f;
        const float A=FMath::Exp(-Rise*Dt),B=FMath::Exp(-Return*Dt);
        Pitch=Pitch*A+Impulse*(Rise/(Rise-Return))*(B-A);
        Impulse*=B;
    }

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
