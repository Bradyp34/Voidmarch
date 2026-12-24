#pragma once
#include "VMGame.h"
#include "VMWeaponTrait.h"

namespace VMWeaponTraitPanel
{
inline const TCHAR* Condition(VMWeaponTrait::ETrigger Trigger)
{
    using VMWeaponTrait::ETrigger;
    switch(Trigger)
    {
        case ETrigger::Eye: return TEXT("Eye shots");
        case ETrigger::Close: return TEXT("Within 9 m");
        case ETrigger::Far: return TEXT("10 m or more");
        case ETrigger::Aimed: return TEXT("Aimed hits");
        case ETrigger::Hip: return TEXT("Hip fire");
        case ETrigger::Focus: return TEXT("Same enemy");
        case ETrigger::Switch: return TEXT("Switch targets");
        case ETrigger::Moving: return TEXT("While moving");
        case ETrigger::Air: return TEXT("While airborne");
        default: return TEXT("Any hit");
    }
}

// Use the same space above the magazine as conversions. This keeps both
// effects below reactions and class prompts even at maximum HUD scale.
template<class R,class T>
void Charge(const AVMPilot& P,float X,float Y,float Width,const R& Rect,const T& Label)
{
    using namespace VM;
    const auto& Trait=VMWeaponTrait::Info(P.Kit.Gun);
    const int Count=VMWeaponTrait::Hits(P);
    const float Flash=VMWeaponTrait::Flash(P);
    // A fast gun can land its next shot before the flash fades.
    const bool Fired=Flash>0 && Count==0;
    const bool Narrow=Width<220;
    const uint32 Accent=Fired?Mint:Trait.Color;
    const bool ShowCondition=!Narrow && !Fired;
    Rect(X,Y,Width,28,Ink,.92f);
    if(Fired) Rect(X,Y,Width,28,Mint,P.Shake>0?.19f*Flash:.12f);
    Label(Trait.Name,X+10,Y+2,17,Accent,0,Narrow?103:125);
    if(ShowCondition) Label(Condition(Trait.Trigger),X+Width-68,Y+3,16,Muted,1,100);
    const FString Status=Fired?FString(TEXT("Triggered")):
        FString::Printf(TEXT("%d / %d"),Count,Trait.Need);
    Label(Status,X+Width-8,Y+3,16,Fired?Mint:Paper,1,ShowCondition?52:Narrow?56:100);
    // Show every confirmed trigger pull, regardless of pellet count.
    const float Step=Width/FMath::Max(1,Trait.Need);
    for(int I=0;I<Trait.Need;++I)
        Rect(X+I*Step,Y+25,Step-1.5f,3,Fired || I<Count?Accent:0x40536A);
}

template<class R,class T>
void Offer(const AVMPilot& P,const FVMDrop& Drop,float X,float Y,const R& Rect,const T& Label)
{
    using namespace VM;
    const auto& K=P.Kit;
    const auto& Trait=VMWeaponTrait::Info(Drop.Gun);
    const float Left=X-258;
    Rect(Left,Y,516,111,Ink,.96f);
    Rect(Left,Y,4,111,Trait.Color);
    Label(TEXT("[ ")+P.Button(UseKey)+TEXT(" ]    ")+Drop.Label(),Left+18,Y+5,21,Gold,0,318);
    Label(Trait.Name,X+240,Y+8,17,Trait.Color,1,153);
    Label(Drop.Roll.Summary(),Left+18,Y+33,18,Mint,0,480);
    Label(Trait.Rule,Left+18,Y+57,18,Paper,0,480);
    Label(FString::Printf(TEXT("Equipped    /    %s    /    %s"),K.Arm().Name,*K.GunRoll.Summary()),
        Left+18,Y+84,16,Muted,0,480);
}
}
