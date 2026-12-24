#pragma once
#include "VMCrown.h"
#include "VMGame.h"
#include "Engine/World.h"

namespace VMCrownPanel
{
template<class L>
void Mark(float X,float Y,float Size,uint32 C,const L& Line)
{
    const float T=FMath::Max(1.45f,.16f*Size);
    for(float D:{-1.f,1.f})
    {
        Line(X,Y-.7f*Size,X+D*Size*.43f,Y+.01f*Size,C,T);
        Line(X+D*Size*.43f,Y+.01f*Size,X+D*Size,Y-.48f*Size,C,T);
        Line(X+D*Size,Y-.48f*Size,X+D*Size*.76f,Y+.44f*Size,C,T);
        Line(X,Y+.44f*Size,X+D*Size*.76f,Y+.44f*Size,C,T);
        if(Size>7) Line(X,Y+.76f*Size,X+D*Size*.68f,Y+.76f*Size,C,T*.72f);
    }
}

inline FString Action(const AVMPilot& P,int Id)
{
    switch(Id)
    {
    case VMCrown::Ember: return TEXT("Kill an enemy near a group");
    case VMCrown::Storm: return TEXT("Shoot an enemy in the eye");
    case VMCrown::Rime:
        if(P.PadActive && !P.PadBinds[VM::DashKey].IsValid() && P.Modes.DoubleTapDash && P.PadBinds[VM::CrouchKey].IsValid())
            return TEXT("[")+P.Button(VM::CrouchKey)+TEXT(" twice] Dash near enemies");
        return TEXT("[")+P.Button(VM::DashKey)+TEXT("] Dash near enemies");
    case VMCrown::Briar: return TEXT("[")+P.Button(VM::MeleeKey)+TEXT("] Land a melee hit");
    case VMCrown::Eclipse: return TEXT("[")+P.Button(VM::CastKey)+TEXT("] Use a grenade or spell");
    default: return TEXT("[")+P.Button(VM::ReloadKey)+TEXT("] Finish a reload");
    }
}

template<class R,class L,class T>
void Notice(const AVMPilot& P,float W,float H,bool Large,bool Aim,const R& Rect,const L& Line,const T& Label)
{
    using namespace VM;
    const AVMState& S=*P.State;
    const auto& Run=S.Run;
    const int Earned=VMCrown::Active(S);
    const int Id=Earned>=0?Earned:VMCrown::Offer(Run,Run.Leg,Run.Route);
    if(Id<0 || Run.Stage<VM::Fight || Run.Stage>VM::Gate) return;
    const auto& Item=VMCrown::Info(Id);
    const FVMFoe* Elite=Earned<0?S.Foes.FindByPredicate([&](const FVMFoe& F){return F.Crown==Id && F.HP>0;}):nullptr;
    const float Charging=Elite?Elite->CrownCast:0;
    const float Left=FMath::Max(0.f,P.CrownUntil-VMCrown::Now(S));
    const float Flash=P.CrownSerial==Run.Serial && P.CrownReceipt==Id?P.CrownFlash-S.GetWorld()->GetTimeSeconds():0;
    if(Earned<0 && !Elite && !VMCrown::Practice(S)) return;
    if(Aim && !Large && Charging<=0 && Flash<=0) return;
    const uint32 C=Item.Tint;
    const bool Detailed=Large || (Earned>=0 && Flash>1.45f);
    // Keep the details in the right margin of the full map. Use two
    // short lines so the effect stays readable at the largest HUD scale.
    const float Width=Large?FMath::Min(332.f,W*.5f-441.f):Detailed?342:288;
    const float X=W-Width-(Large?14:25),Y=Large?H*.5f-100.f:Aim?111.f:313.f;
    const float Height=Large?(Earned<0?139:200):Detailed?100:68;
    Rect(X,Y,Width,Height,Ink,.95f);
    Rect(X,Y,3,Height,C);
    Mark(X+23,Y+18,11,C,Line);
    Label(Large?FString(Item.Name).ToUpper():FString(Item.Name)+TEXT(" crown"),X+43,Y+6,19,C,0,Width-122);
    FString Status=Earned<0?(Charging>0?TEXT("CASTING"):TEXT("HUNT")):
        Flash>1.45f?TEXT("CLAIMED"):Flash>0?TEXT("TRIGGERED"):Left>0?
        FString::Printf(TEXT("%.1f s"),Left):FString(TEXT("READY"));
    Label(Status,X+Width-12,Y+8,15,Charging>0?Gold:Earned<0?Paper:Mint,1,Large?65:83);
    if(Large)
    {
        if(Earned<0)
        {
            Label(TEXT("Kill the elite to steal its power."),X+14,Y+37,17,Gold,0,Width-27);
            Label(Item.Danger,X+14,Y+69,17,C,0,Width-27);
            Label(TEXT("Interrupt with an eye shot or melee hit."),X+14,Y+99,16,Paper,0,Width-27);
            return;
        }
        Label(TEXT("SQUAD POWER"),X+14,Y+37,17,Paper,0,Width-27);
        Label(Action(P,Id),X+14,Y+65,17,C,0,Width-27);
        const FString Body=Item.Power;
        int Split=0;
        for(int I=1;I<Body.Len();++I)
            if(Body[I]==' ' && !FChar::IsDigit(Body[I-1]) &&
                FMath::Abs(Body.Len()-2*I)<FMath::Abs(Body.Len()-2*Split)) Split=I;
        Label(Body.Left(Split),X+14,Y+91,17,Paper,0,Width-27);
        Label(Body.Mid(Split+1),X+14,Y+113,17,Paper,0,Width-27);
        Label(FString::Printf(TEXT("%.0f s cooldown per player"),Item.Cooldown),X+14,Y+143,16,Muted,0,Width-27);
        Label(Run.ShortVisit()?TEXT("Ends on departure."):TEXT("Ends at the depot exit."),X+14,Y+167,16,Gold,0,Width-27);
        return;
    }
    const FString Next=Earned>=0?Action(P,Id):Charging>0?FString(TEXT("Interrupt with an eye shot or melee hit")):
        Elite?FString(Item.Danger):Run.WaveBand>0?FString(TEXT("Hunt the enemy wearing a crown.")):
        FString(TEXT("Leave the pad to begin the hunt."));
    Label(Next,X+14,Y+34,17,Paper,0,Width-26);
    if(Detailed) Label(Item.Power,X+14,Y+58,17,Mint,0,Width-26);
    const float Fill=Earned<0?Charging:1-FMath::Clamp(Left/Item.Cooldown,0.f,1.f);
    Rect(X+3,Y+Height-3,(Width-3)*Fill,3,C);
}
}
