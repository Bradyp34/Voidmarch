#pragma once
#include "VMCore.h"
#include "VMBladePanel.h"
#include "VMGame.h"
#include "VMWeaponTrait.h"
#include "Camera/CameraComponent.h"

namespace VMCorePanel
{
inline constexpr const TCHAR* Rule=TEXT("Anyone can shoot the floating core within 6 s of impact.");

inline FString CoreName(const VMCore::FInfo& Info)
{
    return FString(Info.Name)+TEXT(" core");
}

template<class R,class T>
void Offer(const AVMPilot& P,const FVMDrop& Drop,float X,float Y,const R& Rect,const T& Label)
{
    using namespace VM;
    const auto& Info=VMCore::Info(Drop.Power);
    const float L=X-258;
    Rect(L,Y,516,134,Ink,.96f);
    Rect(L,Y,4,134,Info.Color);
    Label(TEXT("[ ")+P.Button(UseKey)+TEXT(" ]    ")+Drop.Label(),L+18,Y+5,21,Gold,0,302);
    Label(CoreName(Info),X+240,Y+8,17,Info.Color,1,169);
    Label(Drop.Roll.Summary(),L+18,Y+33,18,Mint,0,480);
    Label(Rule,L+18,Y+57,17,Info.Color,0,480);
    Label(Info.Effect,L+18,Y+80,18,Paper,0,480);
    Label(FString::Printf(TEXT("Equipped    /    %s    /    %s"),Powers[P.Kit.Power],*P.Kit.PowerRoll.Summary()),
        L+18,Y+106,16,Muted,0,480);
}

template<class R,class T>
void Stock(const VMCore::FInfo& Info,float L,float Top,float Span,const R& Rect,const T& Label)
{
    Rect(L,Top-104,Span,97,VM::Ink,.96f);
    Rect(L,Top-104,4,97,Info.Color);
    Label(CoreName(Info),L+23,Top-97,22,Info.Color,0,Span-46);
    Label(Rule,L+23,Top-66,18,VM::Muted,0,Span-46);
    Label(Info.Effect,L+23,Top-40,19,VM::Paper,0,Span-46);
}

// Shift the lower panels only when both two-line bonuses are present.
inline float BagOffset(const FVMKit& K)
{
    return K.PowerRoll.Level>0 && K.BladeRoll.Level>0?44.f:0.f;
}

// Show each bonus directly under the item that grants it.
template<class R,class T>
void Equipment(const FVMKit& K,float L,float Top,const R& Rect,const T& Label)
{
    using namespace VM;
    const bool HasTrait=K.GunRoll.Level>0,HasCrystal=K.PowerRoll.Level>0,HasArt=K.BladeRoll.Level>0;
    const int Rows=3+int(HasTrait)+2*int(HasCrystal)+2*int(HasArt);
    const float Height=HasCrystal || HasArt?134+BagOffset(K):111;
    const float Start=Top-Height-8;
    const float Step=(Height-6)/Rows;
    Rect(L,Start,610,Height,Ink,.96f);
    Rect(L,Start,4,Height,Ice);
    float Y=Start+3+(Step-19)*.5f;
    auto Item=[&](const TCHAR* Name,const FVMRoll& Roll){
        Label(Name,L+18,Y,17,Paper,0,185);
        Label(Roll.Summary(),L+588,Y,17,Roll.Level?Mint:Muted,1,375);
        Y+=Step;
    };
    Item(K.Arm().Name,K.GunRoll);
    if(HasTrait)
    {
        const auto& Trait=VMWeaponTrait::Info(K.Gun);
        Rect(L+4,Y-(Step-19)*.5f,606,Step,Trait.Color,.09f);
        Label(Trait.Name,L+18,Y,16,Trait.Color,0,137);
        Label(Trait.Rule,L+588,Y,16,Paper,1,421);
        Y+=Step;
    }
    Item(Blades[K.Blade],K.BladeRoll);
    if(HasArt)
    {
        const auto& Art=VMBlade::Info(K.Blade);
        Rect(L+4,Y-(Step-19)*.5f,606,Step*2,Art.Color,.09f);
        Label(Art.Name,L+18,Y,16,Art.Color,0,125);
        Label(VMBladePanel::Rule,L+588,Y,16,Paper,1,430);
        Label(Art.Effect,L+18,Y+Step,16,Paper,0,561);
        Y+=Step*2;
    }
    Item(Powers[K.Power],K.PowerRoll);
    if(HasCrystal)
    {
        const auto& Info=VMCore::Info(K.Power);
        Rect(L+4,Y-(Step-19)*.5f,606,Step*2,Info.Color,.09f);
        Label(CoreName(Info),L+18,Y,16,Info.Color,0,159);
        Label(TEXT("Anyone can shoot it once within 6 s of impact."),L+588,Y,16,Paper,1,392);
        Label(Info.Effect,L+18,Y+Step,16,Paper,0,561);
    }
}

// The crosshair has priority over nearby markers. The same center ray and
// cover test used by the shot decide which crystal will actually trigger.
template<class Project,class R,class T,class D,class Markers>
void Hint(const AVMPilot& P,const TArray<AVMPilot*>& Team,float W,float H,
    const Project& Point,const R& Rect,const T& Label,const D& Diamond,Markers& Labels)
{
    using namespace VM;
    if(!Team.ContainsByPredicate([](const AVMPilot* Q){return VMCore::Live(*Q);})) return;
    const float X=W*.5f,Y=H*.5f;
    const FVector Start=P.Origin();
    const auto* Aimed=VMCore::Aim(P,Start,P.Eye->GetForwardVector(),10000.f);
    if(!Aimed && P.Aim>.45f) return;
    const AVMPilot* Owner=Aimed;
    FVector2D At=FVector2D::ZeroVector;
    if(Aimed)
    {
        if(!Point(Aimed->OrdnanceCore.Point,At)) return;
    }
    else
    {
        double Near=FMath::Square(H*.36f);
        for(const auto* Pilot:Team)
        {
            if(!VMCore::Live(*Pilot)) continue;
            const FVector Target=Pilot->OrdnanceCore.Point;
            FVector2D Q;
            if(FVector::DistSquared(Target,Start)>3500.*3500. || !Point(Target,Q)) continue;
            const double Delta=(Q-FVector2D(X,Y)).SizeSquared();
            if(Delta>=Near || !P.State->Clear(Start,Target)) continue;
            Near=Delta;
            Owner=Pilot;
            At=Q;
        }
        if(!Owner) return;
    }
    const auto& Core=Owner->OrdnanceCore;
    const auto& Info=VMCore::Info(Core.Id);
    const uint32 Tint=Info.Color;
    const float Time=FMath::Clamp(Core.Life,0.f,VMCore::Lifetime);
    const FString Seconds=FString::Printf(TEXT("%.1f s"),FMath::Max(.1f,Time));
    const auto Free=[&](float Center,float Top,float Half,float Height){
        if(Top<161 || Top+Height>H-119 || Center-Half<315 || Center+Half>W-365) return false;
        if(Top<420 && Center-Half<453) return false;
        for(const auto& Old:Labels)
            if(FMath::Abs(Old.X-Center)<Half+104 && Old.Y+39>Top && Old.Y-9<Top+Height) return false;
        return true;
    };
    if(Aimed)
    {
        const float Half=FMath::Min(226.f,X-455);
        for(float Top:{Y+118,Y-174})
        {
            if(!Free(X,Top,Half,54)) continue;
            Rect(X-Half,Top,Half*2,54,Ink,.93f);
            Diamond(X-Half+16,Top+15,6,Tint);
            Label(CoreName(Info),X-Half+30,Top+4,18,Tint,0,Half-52);
            const FString Action=P.Casting()?FString(TEXT("Aim at the core")):P.Reload>0?FString(TEXT("Reloading")):!P.Kit.Ammo?FString(TEXT("Reload to shoot")):
                Team.Num()>1?FString(TEXT("Anyone can shoot")):P.Button(FireKey)+TEXT("   Shoot core");
            Label(Action,X+Half-72,Top+5,17,Paper,1,Half-59);
            Label(Seconds,X+Half-12,Top+5,17,Tint,1,55);
            Label(Info.Effect,X,Top+27,17,Paper,.5f,Half*2-22);
            Rect(X-Half,Top+52,Half*2*Time/VMCore::Lifetime,2,Tint);
            for(float Shift:{-Half+72,0.f,Half-72}) Labels.Add(FVector2D(X+Shift,Top+10));
            return;
        }
    }
    // Keep a single small tag beside a visible crystal. Avoid covering the
    // reticle, the conversion prompt, and the red incoming-attack crescents.
    const float A=float(At.X);
    for(float Top:{float(At.Y)-78,float(At.Y)+48})
    {
        if(FMath::Abs(A-X)<125 && Top<Y+84 && Top+30>Y-57) continue;
        if(!Free(A,Top,93,30)) continue;
        Rect(A-93,Top,186,30,Ink,.92f);
        Diamond(A-78,Top+14,6,Tint);
        Label(Owner==&P?TEXT("Shoot core"):TEXT("Shoot ally core"),A-64,Top+4,17,Paper,0,99);
        Label(Seconds,A+84,Top+4,17,Tint,1,47);
        Rect(A-93,Top+28,186*Time/VMCore::Lifetime,2,Tint);
        Labels.Add(FVector2D(A,Top));
        return;
    }
}
}
