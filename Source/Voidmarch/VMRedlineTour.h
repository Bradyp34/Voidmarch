#pragma once
#include "VMGame.h"
#include "VMObjective.h"
#include "VMChoiceUI.h"
#include "VMRedline.h"

namespace VMRedlineTour
{
inline bool Practice(const AVMState& S)
{
    static const bool Enabled=FParse::Param(FCommandLine::Get(),TEXT("VMRedlineTour"));
    return Enabled && VMObjective::Tour(&S);
}

// Unrolled gear keeps elemental links and weapon traits from obscuring the
// module. Preserve the operator and their chosen active and passive abilities.
struct FPreset
{
    int Gun,Blade,Power;
    VM::EBind Button;
    const TCHAR* Hint;
};
inline constexpr FPreset Presets[]={
    {13,0,0,VM::AimKey,TEXT("Aim at the glowing eye. A miss resets the streak.")},
    {14,2,1,VM::DashKey,TEXT("Dash on the ground, then shoot into a group.")},
    {1,1,5,VM::MeleeKey,TEXT("Swing the Grav hammer near a group of enemies.")},
    {5,0,2,VM::FireKey,TEXT("Fire three rounds. Hit an enemy with the fourth.")},
    {7,3,3,VM::CastKey,TEXT("Cast Cryo prism, then shoot into a group.")},
    {4,4,6,VM::SkillKey,TEXT("Use your active ability, then fire the Rift beam.")}
};
static_assert(UE_ARRAY_COUNT(Presets)==VMRedline::Count);

inline void Equip(FVMKit& K,int Slot)
{
    if(uint32(Slot)>=UE_ARRAY_COUNT(Presets)) return;
    const auto& Gear=Presets[Slot];
    K.Redline=Slot+1;
    K.RedlineActive=true;
    K.RedlineStop=Slot+1;
    K.RedlinePrior=K.RedlineRevision=0;
    K.Gun=Gear.Gun; K.Power=Gear.Power; K.Blade=Gear.Blade;
    K.GunRoll={}; K.PowerRoll={}; K.BladeRoll={};
    K.Tier=K.Mod=0;
    K.Mag=1;
    K.Ammo=K.MaxAmmo();
}

template<class R,class L,class T>
void Preview(const AVMPilot& P,int Slot,float W,float H,const R& Rect,const L& Line,const T& Label)
{
    using namespace VM;
    const int Id=Slot+1;
    const auto& Gear=Presets[Slot];
    const uint32 C=VMRedline::Color(Id);
    const float X=W-678,Y=H-486;
    const VMChoiceUI::TPaint UI(Rect,Line,Label,0.f);
    UI.Frame(X,Y,619,378,C,false);
    Label(TEXT("REDLINE ACTIVE"),X+30,Y+24,17,C,0,312);
    Label(Worlds[Slot],X+589,Y+24,18,Muted,1,205);
    Label(VMRedline::Name(Id),X+27,Y+55,42,Paper,0,560);
    Label(VMRedline::Trigger(Id),X+30,Y+116,22,C,0,559);
    Label(VMRedline::Benefit(Id),X+30,Y+151,19,Paper,0,559);
    Line(X+30,Y+194,X+589,Y+194,C,1,.44f);
    FString Key=P.Button(Gear.Button);
    if(Gear.Button==DashKey && P.PadActive && !P.PadBinds[DashKey].IsValid() &&
        P.Modes.DoubleTapDash && P.PadBinds[CrouchKey].IsValid())
        Key=P.Button(CrouchKey)+TEXT(" x2");
    UI.Key(Key,Gear.Hint,X+30,Y+215,91,559);
    Label(FString::Printf(TEXT("%s    ·    %s    ·    %s"),Guns[Gear.Gun].Name,Blades[Gear.Blade],Powers[Gear.Power]),
        X+30,Y+275,18,Muted,0,559);
    Label(TEXT("While active, you take 25% more damage and shields cap at 25."),
        X+30,Y+321,18,Gold,0,559);
}
}
