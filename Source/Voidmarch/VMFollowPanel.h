#pragma once
#include "VMFollow.h"
#include "VMGame.h"
#include "VMTalents.h"
#include "Engine/World.h"

namespace VMFollowPanel
{
// Keep class feedback in its own lane above the weapon. A Surge, Echo
// and reaction can all activate on the same frame.
template<class R,class T>
void Notice(const AVMPilot& P,float W,float H,const R& Rect,const T& Label)
{
    const float Time=VMFollow::Remaining(P);
    const float Receipt=P.FollowFlash-P.GetWorld()->GetTimeSeconds();
    const bool Done=P.FollowRoom==P.State->Run.Serial && Receipt>0;
    const int Id=Done?P.FollowReceipt:Time>0?P.Follow.Id:INDEX_NONE;
    if(Id<0 || Id>=VMFollow::Count) return;
    const auto& Move=VMFollow::Info(Id);
    const float X=W-339,Y=H-287;
    const uint32 C=Done?VM::Mint:Move.Color;
    const float Amount=FMath::Clamp(Done?Receipt/1.6f:Time/VMFollow::Window,0.f,1.f);
    Rect(X,Y,307,65,VM::Ink,.94f);
    Rect(X,Y,4,65,C);
    Label(VMTalents::Name(Id/2,Id%2),X+16,Y+5,19,C,0,162);
    Label(Done?FString(TEXT("TRIGGERED")):FString::Printf(TEXT("%.1f s"),FMath::Max(.1f,Time)),X+293,Y+6,16,C,1,118);
    Rect(X+4,Y+62,303*Amount,3,C);
    if(Done)
    {
        // Balance the two lines, preferring a sentence break and keeping units with numbers.
        const FString Effect(Move.Effect);
        int Split=Effect.Len(),Best=MAX_int32;
        for(int I=1;I<Effect.Len()-1;++I)
        {
            if(Effect[I]!=' ' || FChar::IsDigit(Effect[I-1])) continue;
            int Cost=FMath::Abs(Effect.Len()-1-2*I);
            if(Effect[I-1]=='.' || Effect[I-1]==',') Cost-=15;
            else if(FCString::Strncmp(*Effect+I,TEXT(" and "),5)==0) Cost-=10;
            if(Cost<Best){Best=Cost; Split=I;}
        }
        Label(Effect.Left(Split),X+16,Y+25,16,VM::Paper,0,279);
        if(Split<Effect.Len()) Label(Effect.Mid(Split+1),X+16,Y+42,16,VM::Paper,0,279);
        return;
    }

    FString Hint,Step=VMFollow::Step(P,Id);
    // Casting blocks melee, ordnance and reload. Shots and dashes can still start.
    const float Hands=FMath::Max3(P.TacticalTime,P.ThrowTime,P.Swing);
    float Wait=0;
    switch(Move.Action)
    {
    case VMFollow::Dash:
        Wait=P.DashCooldown;
        if(Wait<=0 && !P.CanDash() && P.Screen==VM::None) Hint=TEXT("Land first");
        break;
    case VMFollow::Melee: Wait=Hands; break;
    case VMFollow::Ordnance: Wait=FMath::Max(Hands,P.Grenade); break;
    case VMFollow::Reload:
        if(P.Reload>0)
            Step=FString::Printf(TEXT("Reloading    %.1f s left"),FMath::Max(.1f,P.Reload));
        else
        {
            Wait=Hands;
            if(P.Kit.Ammo>=P.Kit.MaxAmmo())
            {
                if(Wait>0) Step=FString::Printf(TEXT("[%s] Shoot once, then [%s] reload"),*P.Button(VM::FireKey),*P.Button(VM::ReloadKey));
                else Hint=FString::Printf(TEXT("[%s] Shoot once first"),*P.Button(VM::FireKey));
            }
        }
        break;
    case VMFollow::Shot:
    case VMFollow::Eye:
        Wait=FMath::Max(P.Swing,P.Reload);
        if(P.Kit.Ammo<=0 && P.Reload<=0)
        {
            Hint=Hands>0?FString::Printf(TEXT("[%s] Reload in %.1f s"),*P.Button(VM::ReloadKey),FMath::Max(.1f,Hands)):
                FString::Printf(TEXT("[%s] Reload first"),*P.Button(VM::ReloadKey));
        }
        break;
    }
    if(Wait>0 && Hint.IsEmpty()) Hint=FString::Printf(TEXT("Ready in %.1f s"),FMath::Max(.1f,Wait));
    if(Hint.IsEmpty()) Label(Step,X+16,Y+30,19,VM::Paper,0,279);
    else
    {
        Label(Hint,X+16,Y+24,17,VM::Gold,0,279);
        Label(Step,X+16,Y+42,16,VM::Paper,0,279);
    }
}

template<class R,class T>
void Reward(const AVMPilot& P,int Path,int Rank,float X,float Y,const R& Rect,const T& Label)
{
    const int Id=2*P.Kit.Op+Path;
    const auto& Move=VMFollow::Info(Id);
    const uint32 C=Move.Color;
    Label(Rank==1?TEXT("NEW FOLLOW-UP"):TEXT("FOLLOW-UP"),X+22,Y+13,18,C);
    Label(TEXT("Finish within 6 seconds"),X+600,Y+12,18,VM::Gold,1,305);
    for(int I=0;I<2;++I)
    {
        const float Top=Y+44+I*42;
        Rect(X+22,Top,580,38,VM::Ink,.84f);
        Rect(X+22,Top,38,38,C,.15f);
        Label(FString::FromInt(I+1),X+41,Top+6,21,C,.5f);
        Label(I?VMFollow::Step(P,Id):VMFollow::Start(P),X+79,Top+5,21,VM::Paper,0,510);
    }
    Label(Move.Effect,X+23,Y+136,20,C,0,577);
    Label(Rank==1?TEXT("Choose one path for this run. Later bosses offer higher ranks."):
        TEXT("Raises the passive bonus. Your follow-up stays the same."),X+23,Y+165,16,VM::Muted,0,577);
}
}
