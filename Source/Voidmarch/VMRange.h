#pragma once
#include "VMGame.h"

namespace VMRange
{
bool Enabled(const AVMState& S);
bool Active(const AVMState& S);
void Start(AVMState& S);
void Tick(AVMState& S,float Dt);
bool Input(AVMPilot& P,APlayerController& PC);
bool Select(AVMPilot& P,int32 Gun);
#if !UE_BUILD_SHIPPING
void Test(AVMState& S,AVMPilot& P,APlayerController& PC,int Step,bool Snaps);
#endif

// The sight, weapon, health and ability panels are the same ones used in a run.
// Keep the central lanes clear and leave the regular minimap in the upper right.
template<class TRect,class TLine,class TLabel>
void Panel(const AVMPilot& P,float W,const TRect& Rect,const TLine& Line,const TLabel& Label)
{
    using namespace VM;
    const auto& K=P.Kit;
    const auto& Arm=K.Arm();
    const uint32 Tint=Tints[Arm.Element];
    const int Count=UE_ARRAY_COUNT(Guns);
    Rect(32,30,342,189,Ink,.94f);
    Rect(32,30,4,189,Tint);
    Label(TEXT("WEAPON RANGE"),51,41,17,Tint);
    Label(FString::Printf(TEXT("%02d  /  %02d"),K.Gun+1,Count),354,41,17,Paper,1);
    Label(Arm.Name,50,66,27,Paper,0,302);
    Label(FString::Printf(TEXT("%s    /    %d RPM    /    %.2f s reload"),
        Elements[Arm.Element],FMath::RoundToInt(60.f/K.Period()),K.ReloadTime()),51,104,17,Muted,0,303);
    for(int I=0;I<Count;++I)
        Rect(51+I*303.f/Count,136,303.f/Count-3,4,I==K.Gun?Tint:0x3D5266);
    const bool Pad=P.PadActive;
    Label(Pad?TEXT("D-pad left / right"):TEXT("Wheel or arrows"),51,151,17,Ice,0,166);
    Label(TEXT("Switch gun"),354,151,17,Paper,1);
    Label(P.Button(UseKey),51,181,17,Ice,0,131);
    Label(TEXT("Reset range"),354,181,17,Paper,1);
    Rect(W-247,24,222,71,Ink,.92f);
    Line(W-141,37,W-141,83,0x354A5F,1);
    Label(TEXT("SHOTS"),W-193,32,15,Muted,.5f);
    Label(TEXT("DAMAGE"),W-83,32,15,Muted,.5f);
    Label(FString::FromInt(K.Shots),W-193,52,25,Paper,.5f,91);
    Label(FString::FromInt(K.DamageDone),W-83,52,25,Mint,.5f,104);
}
}
