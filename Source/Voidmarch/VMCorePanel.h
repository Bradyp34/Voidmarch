#pragma once
#include "VMCore.h"
#include "VMBladePanel.h"
#include "VMComparePanel.h"
#include "VMGame.h"
#include "VMWeaponTrait.h"
#include "Camera/CameraComponent.h"

namespace VMCorePanel
{
inline FString CoreName(const VMCore::FInfo& Info)
{
    return FString(Info.Name)+TEXT(" core");
}

// Shift the lower panels only when both two-line bonuses are present.
inline float BagOffset(const FVMKit& K)
{
    return K.PowerRoll.Level>0 && K.BladeRoll.Level>0?44.f:0.f;
}

// Leave the same room for the class path and records beneath the inventory
// regardless of which slots have picked up their unique effects.
template<class R,class S,class T>
void Equipment(const FVMKit& K,float L,float Top,const VMUI::FBrush& UI,
    const R& Rect,const S& Line,const T& Label)
{
    using namespace VM;
    using VMReward::EKind;
    const bool HasTrait=K.GunRoll.Level>0,HasCrystal=K.PowerRoll.Level>0,HasArt=K.BladeRoll.Level>0;
    const float Height=HasCrystal || HasArt?134+BagOffset(K):111;
    const int Extra=int(HasTrait)+2*int(HasArt)+2*int(HasCrystal);
    const float Detail=19.f;
    const float Row=(Height-6-Detail*Extra)/3.f;
    float Y=Top-Height-8;

    // Without a roll, show useful base numbers in place of the bonus chips.
    auto Item=[&](EKind Slot,uint32 Accent,int Lines)
    {
        const auto Part=VMComparePanel::Read(K,Slot);
        const float Center=Y+.5f*Row;
        const float H=Row+Lines*Detail;
        UI.Plate(L,Y,610,H,UI.Contrast?0:VMUI::Slate,UI.Contrast?0:VMUI::Deep,7);
        Line(L,Y+7,L+7,Y,Accent,2);
        Line(L+7,Y,L+36,Y,Accent,2);
        if(Slot==EKind::Gun || Slot==EKind::Melee)
            VMComparePanel::Glyph(Slot,L+22,Center,Accent,Line);
        else VMFieldPanel::Glyph(VMAbility::PowerId(K.Power),L+22,Center,Accent,Line);
        Label(Part.Name,L+44,Center-11,Row>=28?20:18,Paper,0,204);

        const FString Level=Part.Level?FString::Printf(TEXT("Lv %d"),Part.Level):FString(TEXT("Base"));
        Rect(L+254,Center-10,51,20,Accent,.16f);
        Label(Level,L+279.5f,Center-10,16,Accent,.5f,47);
        const float Chip=FMath::Min(26.f,Row-2);
        if(Part.Roll.Level)
            VMComparePanel::Bonuses(Part.Roll,Part.Roll,false,L+315,Center-.5f*Chip,283,Chip,Rect,Line,Label);
        else for(int I=0;I<2;++I)
        {
            const auto& Value=Part.Values[I];
            const float Left=L+315+144*I;
            Rect(Left,Center-.5f*Chip,139,Chip,Paper,.06f);
            Label(Value.Name(),Left+8,Center-10,16,Muted,0,71);
            Label(Value.Value(),Left+131,Center-10,16,Paper,1,49);
        }
        Y+=Row;
    };
    auto Bonus=[&](uint32 Tint,const FString& Name,const TCHAR* Trigger,const TCHAR* Effect=nullptr)
    {
        const float Center=Y+Detail*.5f;
        Line(L+22,Y,L+22,Center,Tint,1.4f,.6f);
        UI.Gem(L+22,Center,4,Tint,true);
        Label(Name,L+44,Y-1,16,Tint,0,Effect?150:131);
        Label(Trigger,L+597,Y-1,16,Effect?Muted:Paper,1,Effect?397:413);
        Y+=Detail;
        if(Effect)
        {
            Label(Effect,L+44,Y-1,16,Paper,0,553);
            Y+=Detail;
        }
    };

    Item(EKind::Gun,Ice,int(HasTrait));
    if(HasTrait)
    {
        const auto& Trait=VMWeaponTrait::Info(K.Gun);
        Bonus(Trait.Color,Trait.Name,Trait.Rule);
    }
    Y+=3;
    Item(EKind::Melee,0xC0A5FF,2*int(HasArt));
    if(HasArt)
    {
        const auto& Art=VMBlade::Info(K.Blade);
        Bonus(Art.Color,Art.Name,VMBladePanel::Rule,Art.Effect);
    }
    Y+=3;
    Item(IsGrenade(K.Power)?EKind::Grenade:EKind::Spell,Gold,2*int(HasCrystal));
    if(HasCrystal)
    {
        const auto& Core=VMCore::Info(K.Power);
        Bonus(Core.Color,CoreName(Core),TEXT("Anyone can shoot it once within 6 s of impact."),Core.Effect);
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
