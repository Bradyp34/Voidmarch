#include "VMWeaponPose.h"

namespace VMArmory
{
namespace
{
    // Catch, break contact with the socket, seat, finish. Audio, hand IK
    // targets and the action use these times even with faster reload perks.
    struct FFeed
    {
        float Beat[4];
        FVector Socket, Hold, Pickup;
        FRotator Grasp;
        FVector Raise;
        FRotator Tilt;
        float Travel;
    };
    const FFeed Feeds[]={
        {{.19f,.31f,.66f,.81f},{10,0,-19.5},{25.8,-.44,-11.5},{0,0,-2.35},{78,0,0},{4,1.85,7.7},{3,-9,58},3.6f},
        {{.17f,.29f,.61f,.87f},{11,0,-17.2},{24.4,-.95,-12.2},{0,-.83,-1.4},{0,0,0},{3.4,2.2,8.9},{6,-15,53},4.8f},
        {{.23f,.35f,.70f,.85f},{10,-4.5,-10.5},{28,-.35,-11.3},{0,-.86,-1.55},{0,0,-18},{1.6,2,2.8},{2,-17,14},5.f},
        {{.155f,.25f,.585f,.73f},{11,-3.8,-13},{26.2,-1.18,-11.4},{0,-.55,-1.6},{54,0,-6},{4,.6,3.3},{5,-10,28},1.9f},
        {{.16f,.32f,.635f,.80f},{10,0,-17.6},{25.4,-1.64,-11.98},{0,-.42,-1.75},{82,0,0},{3,1.7,7.4},{3,-12,64},1.3f},
        {{.21f,.365f,.71f,.865f},{11,0,-20},{25,-1.59,-13.85},{0,-1.65,-2.8},{16,0,-4},{3,3.3,9.1},{8,-12,59},4.2f}
    };

    // Measured in the local exponential kick envelope. This also works when
    // an observer receives several shots in a single replication update.
    float Cycle(int32 Family,float Kick)
    {
        if(Kick<.0001f) return 0;
        struct FStroke {float Delay, Open, Dwell, Close;};
        constexpr FStroke Strokes[]={
            {0,     .013f,.025f,.078f}, // gas piston
            {.046f, .136f,.161f,.29f},  // manual pump
            {0,     .032f,.107f,.208f}, // rail carriage cooling
            {0,     .011f,.016f,.053f}, // injector
            {0,     .016f,.023f,.048f}, // beam aperture
            {.012f, .079f,.146f,.308f}  // launcher breech and drum ratchet
        };
        const FStroke& Stroke=Strokes[Family];
        const float Age=-FMath::Loge(Kick)/18.f;
        const float Slide=FMath::SmoothStep(Stroke.Delay,Stroke.Open,Age)
            *(1-FMath::SmoothStep(Stroke.Dwell,Stroke.Close,Age));
        if(Family!=5) return Slide;
        const float Index=FMath::SmoothStep(.308f,.339f,Age)*(1-FMath::SmoothStep(.339f,.396f,Age));
        return Slide+.34f*Index;
    }
}

float ReloadBeat(int32 Family,int32 Beat)
{
    return Feeds[Family].Beat[Beat];
}

FWeaponPose SampleWeapon(int32 Family,float Reload01,float Kick01)
{
    const FFeed& F=Feeds[Family];
    const float T=FMath::Clamp(Reload01,0.f,1.f);
    const float Catch=F.Beat[0], Free=F.Beat[1], Lock=F.Beat[2], Finish=F.Beat[3];
    auto Step=[T](float A,float B){return FMath::SmoothStep(A,B,T);};
    auto Tap=[&](float A,float B,float C){return Step(A,B)*(1-Step(B,C));};
    FWeaponPose Pose;
    Pose.Raise=Step(0,Catch+.045f)*(1-Step(Finish-.034f,1));
    Pose.Offset=F.Raise*Pose.Raise;
    Pose.Rotation=F.Tilt*Pose.Raise;

    // Slide out on the feed axis before turning. The free hand sweeps down
    // and back toward the vest, then leads the incoming round into the well.
    const float Clear=Step(Catch,Free)*(1-Step(Lock-.104f,Lock));
    const float Mid=(Free+Lock-.104f)*.5f;
    const float Away=Tap(Free,Mid,Lock-.104f);
    const float Turn=Tap(Free,(Free+Mid)*.5f,Mid)-Tap(Mid,(Mid+Lock-.104f)*.5f,Lock-.104f);
    const float Seat=Tap(Lock-.048f,Lock,Lock+.079f);
    const float Close=Tap(Lock+.038f,Finish-.056f,Finish);
    FVector Path=F.Socket;
    FRotator Twist=FRotator::ZeroRotator;
    float Action=Close;
    switch(Family)
    {
        case 0: // Straight pull, tip the magazine forward, tap the floor plate.
            Path+=FVector(-.6,0,-9)*Clear+FVector(-7,-5,-14)*Away+FVector(2,0,0)*Turn;
            Twist.Pitch=-22*Away+10*Turn;
            Pose.Rotation.Pitch-=2*Clear;
            break;
        case 1: // Break the twin carrier out sideways and cycle the pump.
            Path+=FVector(0,-3,-6)*Clear+FVector(-6,-9,-13)*Away;
            Twist.Yaw=-19*Clear-22*Turn;
            Twist.Roll=26*Away;
            Pose.Rotation.Pitch-=6*Clear;
            Action=Tap(Lock+.15f,Finish-.057f,Finish);
            break;
        case 2: // Longitudinal sabot in a left-hand drawer.
            Path+=FVector(-2,-9,0)*Clear+FVector(-11,-4,-15)*Away+FVector(4,0,0)*Turn;
            Twist.Pitch=31*Away-14*Turn;
            Pose.Rotation.Roll+=9*Clear;
            Action=FMath::Max(Clear,Tap(Lock+.005f,Finish-.05f,Finish));
            break;
        case 3: // Snap the needles diagonally out and palm the spring catch.
            Path+=FVector(2,-6,-4)*Clear+FVector(-8,-7,-12)*Away;
            Twist.Roll=32*Away;
            Twist.Pitch=-18*Turn;
            Pose.Rotation.Yaw+=5*Clear;
            Action=Tap(Catch,Free,Lock);
            break;
        case 4: // Counter-rotate the emitter against a bayonet fitting.
            Path+=FVector(0,0,-8)*Step(Catch+.074f,Free)*(1-Step(Lock-.09f,Lock));
            Path+=FVector(-5,-5,-11)*Away;
            Twist.Yaw=-42*Step(Catch,Free-.052f)*(1-Step(Lock,Finish));
            Twist.Pitch=17*Away;
            Pose.Rotation.Roll-=10*Step(Catch,Free)*(1-Step(Lock,Finish));
            break;
        case 5: // Rock the drum off its front lug and index the ratchet.
            Path+=FVector(-2,-1,-9)*Clear+FVector(-5,-2,-11)*Away;
            Twist.Pitch=-28*Clear-24*Away+12*Turn+9*Close;
            Pose.Offset.Z-=2.1*Clear;
            Pose.Rotation.Pitch-=5*Clear;
            Action=FMath::Max(Close,.53f*Tap(Lock,Lock+.042f,Lock+.085f));
            break;
    }
    Pose.Cell=FTransform(Twist,Path);
    Pose.Bolt.SetTranslation(FVector(-F.Travel*FMath::Max(Action,Cycle(Family,Kick01)),0,0));
    Pose.Offset+=FVector(.5,-.45,1.15)*Seat;
    Pose.Rotation+=FRotator(-2.4,.9,-3.3)*Seat;

    // Clamp to the feed throughout extraction and insertion, including its
    // rotation. Approach/release arcs clear the bottom edge of the fore-end.
    const float Release=Family==4 || Family==5?Finish:Lock+.02f;
    const float Return=Family==1?Lock+.15f:Family==4 || Family==5?.985f:Finish+.085f;
    const float Grip=Step(.012f,Catch)*(1-Step(Release,Return));
    FTransform Hand=FTransform(F.Grasp,F.Pickup)*Pose.Cell;
    FVector Hold=F.Hold;
    if(Family==1) Hold+=Pose.Bolt.GetTranslation();
    const FVector Arc=FVector(0,-4.7,-4.45)*(4*Grip*(1-Grip));
    Pose.Support.SetRotation(FQuat::Slerp(FQuat::Identity,Hand.GetRotation(),Grip));
    Pose.Support.SetTranslation(FMath::Lerp(Hold,Hand.GetTranslation(),double(Grip))+Arc);
    return Pose;
}
}
