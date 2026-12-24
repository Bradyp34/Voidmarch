#pragma once

#include "VMExtras.h"

namespace VMControls
{
enum EGameplay { MouseRate, StickSpeed, ADSSpeed, Invert, SprintMode, CrouchMode, AimMode, DoubleTap, Bindings, GameplayRows };
enum EDisplay { FieldOfView, Sound, MusicVolume, Motion, Graphics, FrameCap, HudSize, Contrast, DisplayRows };

inline bool IsVolume(int32 Row){return Row==Sound || Row==MusicVolume;}
constexpr float TrackLeft=334.f,TrackRight=550.f;
inline float TrackValue(float X)
{
    const float Position=FMath::Clamp((X-TrackLeft)/(TrackRight-TrackLeft),0.f,1.f);
    return FMath::RoundToInt(Position*100)/100.f;
}

// Land on the next five-point mark even for legacy values such as 72%.
// Directional adjustments stop at the endpoints. Select cycles through mute.
inline float VolumeStep(float Value,int32 Direction,bool Cycle=false)
{
    const int32 Percent=FMath::RoundToInt(Value*100);
    if(Cycle && Percent==100) return 0.f;
    const int32 Next=Direction<0?((Percent+4)/5-1)*5:(Percent/5+1)*5;
    return FMath::Clamp(Next,0,100)/100.f;
}
#if !UE_BUILD_SHIPPING
bool CheckLegacyLayout();
#endif

inline const TMap<FKey,FString>& PadButtons()
{
    static const TMap<FKey,FString> Buttons={
        {EKeys::Gamepad_FaceButton_Bottom,TEXT("A")},{EKeys::Gamepad_FaceButton_Right,TEXT("B")},
        {EKeys::Gamepad_FaceButton_Left,TEXT("X")},{EKeys::Gamepad_FaceButton_Top,TEXT("Y")},
        {EKeys::Gamepad_LeftThumbstick,TEXT("LS")},{EKeys::Gamepad_RightThumbstick,TEXT("RS")},
        {EKeys::Gamepad_LeftTrigger,TEXT("LT")},{EKeys::Gamepad_RightTrigger,TEXT("RT")},
        {EKeys::Gamepad_LeftShoulder,TEXT("LB")},{EKeys::Gamepad_RightShoulder,TEXT("RB")},
        {EKeys::Gamepad_DPad_Up,TEXT("D-Up")},{EKeys::Gamepad_DPad_Down,TEXT("D-Down")},
        {EKeys::Gamepad_DPad_Left,TEXT("D-Left")},{EKeys::Gamepad_DPad_Right,TEXT("D-Right")},
        {EKeys::Gamepad_Special_Left,TEXT("View")}
    };
    return Buttons;
}

inline const FString& PadName(FKey Key)
{
    static const FString Empty;
    const auto* Name=PadButtons().Find(Key);
    return Name?*Name:Empty;
}

inline bool Digital(FKey K)
{
    return K.IsValid() && K!=EKeys::AnyKey && !K.IsTouch() && !K.IsAxis1D() && !K.IsAxis2D() && !K.IsAxis3D();
}

inline bool Allowed(FKey Key,bool Pad)
{
    if(Pad) return !PadName(Key).IsEmpty();
    return Digital(Key) && !Key.IsGamepadKey() && Key!=EKeys::Escape && Key!=EKeys::P &&
        Key!=EKeys::Enter && Key!=EKeys::Tilde && Key!=EKeys::MouseScrollUp && Key!=EKeys::MouseScrollDown;
}

inline int32 DebriefHit(float OffsetX,float OffsetY)
{
    if(OffsetY<140 || OffsetY>194 || FMath::Abs(OffsetX)<8 || FMath::Abs(OffsetX)>298) return INDEX_NONE;
    return OffsetX<0?0:1;
}
}
