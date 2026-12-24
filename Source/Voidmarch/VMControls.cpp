#include "VMControls.h"
#include "VMGame.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "Misc/ConfigCacheIni.h"

namespace VMControls
{
#if !UE_BUILD_SHIPPING
static FString TestFile()
{
    // The verifier can round-trip settings without touching a real profile.
    return FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("VMControlsVerify.ini"));
}
#endif

static FString Field(int32 Index,bool Pad)
{
    return FString::Printf(TEXT("%sKey%d"),Pad?TEXT("Pad"):TEXT(""),Index);
}

static TArray<FKey> LoadLayout(const FConfigFile* Config,bool Pad)
{
    auto Defaults=Pad?VM::PadDefaults():VM::Defaults();
    auto Loaded=Defaults;
    for(int32 I=Pad?int32(VM::JumpKey):0;I<VM::BindCount;++I)
    {
        FString Value;
        if(!Config->GetString(TEXT("Voidmarch"),*Field(I,Pad),Value))
        {
            // Keep the player's old layout if a newly added default is taken.
            if(I==VM::DashKey || (!Pad && I==VM::PackKey))
            {
                if(Loaded.IndexOfByKey(Defaults[I])<I) Loaded[I]=FKey();
                continue;
            }
            return Defaults;
        }
        const FKey Key{FName(*Value)};
        if(Value==TEXT("Unbound")) Loaded[I]=FKey();
        else
        {
            if(!Allowed(Key,Pad)) return Defaults;
            for(int32 Earlier=0;Earlier<I;++Earlier) if(Loaded[Earlier]==Key) return Defaults;
            Loaded[I]=Key;
        }
    }
    return Loaded;
}

#if !UE_BUILD_SHIPPING
bool CheckLegacyLayout()
{
    for(bool Pad:{false,true})
    {
        FConfigFile Old;
        auto Expected=Pad?VM::PadDefaults():VM::Defaults();
        Swap(Expected[VM::CrouchKey],Expected[VM::JumpKey]);
        for(int32 I=Pad?int32(VM::JumpKey):0;I<VM::DashKey;++I)
            Old.SetString(TEXT("Voidmarch"),*Field(I,Pad),*Expected[I].ToString());
        if(LoadLayout(&Old,Pad)!=Expected) return false;
        Expected[VM::MeleeKey]=Expected[VM::DashKey];
        Expected[VM::DashKey]=FKey();
        Old.SetString(TEXT("Voidmarch"),*Field(VM::MeleeKey,Pad),*Expected[VM::MeleeKey].ToString());
        if(LoadLayout(&Old,Pad)!=Expected) return false;
    }
    return true;
}
#endif
}

void AVMPilot::LoadControls()
{
    if(!State->Test)
    {
        // Process the transition at the next input frame before any selection.
        IPlatformInputDeviceMapper::Get().GetOnInputDeviceConnectionChange().AddWeakLambda(this,
            [this](EInputDeviceConnectionState Change,FPlatformUserId User,FInputDeviceId Device)
            {
                // Windows XInput reports unplug using the unpaired platform
                // user, after releasing buttons on the former owner's behalf.
                if(Change==EInputDeviceConnectionState::Disconnected)
                {
                    PadChange=-1;
                    return;
                }
                if(Change!=EInputDeviceConnectionState::Connected) return;
                int32 Index=INDEX_NONE;
                if(IPlatformInputDeviceMapper::Get().RemapUserAndDeviceToControllerId(User,Index,Device) && Index!=0) return;
                PadChange=1;
            });
    }
#if UE_BUILD_SHIPPING
    const auto* Config=GConfig->Find(GGameUserSettingsIni);
#else
    FConfigFile Scratch;
    if(State->Test) Scratch.Read(VMControls::TestFile());
    const auto* Config=State->Test?&Scratch:GConfig->Find(GGameUserSettingsIni);
#endif
    if(!Config) return;
    Binds=VMControls::LoadLayout(Config,false);
    PadBinds=VMControls::LoadLayout(Config,true);
    auto Number=[&](const TCHAR* Name,float& Out,float Low,float High)
    {
        float Value=0;
        if(Config->GetFloat(TEXT("Voidmarch"),Name,Value) && FMath::IsFinite(Value))
            Out=FMath::Clamp(Value,Low,High);
    };
    Number(TEXT("Sensitivity"),Sens,.035f,.21f);
    Number(TEXT("ADSSensitivity"),ADSSens,.40f,1.60f);
    Number(TEXT("Sound"),Volume,0,1);
    Number(TEXT("MusicVolume"),Music,0,1);
    Number(TEXT("FieldOfView"),FOV,80,110);
    Number(TEXT("Motion"),Shake,0,1);
    Number(TEXT("HudScale"),HudScale,.85f,1.15f);
    Number(TEXT("StickRate"),StickRate,90,360);
    Config->GetBool(TEXT("Voidmarch"),TEXT("HighContrast"),HighContrast);
    Modes=FVMInputModes();
    Config->GetBool(TEXT("Voidmarch"),TEXT("InvertControllerY"),Modes.InvertY);
    Config->GetBool(TEXT("Voidmarch"),TEXT("ToggleSprint"),Modes.SprintToggle);
    Config->GetBool(TEXT("Voidmarch"),TEXT("ToggleCrouch"),Modes.CrouchToggle);
    Config->GetBool(TEXT("Voidmarch"),TEXT("ToggleAim"),Modes.AimToggle);
    Config->GetBool(TEXT("Voidmarch"),TEXT("DoubleTapDash"),Modes.DoubleTapDash);
}

void AVMPilot::SaveKeys()
{
#if UE_BUILD_SHIPPING
    auto* Config=GConfig->Find(GGameUserSettingsIni);
#else
    FConfigFile Scratch;
    auto* Config=State->Test?&Scratch:GConfig->Find(GGameUserSettingsIni);
#endif
    if(!Config) return;
    for(bool Pad:{false,true})
    {
        const auto& Layout=Pad?PadBinds:Binds;
        for(int32 I=Pad?int32(VM::JumpKey):0;I<Layout.Num();++I)
            Config->SetString(TEXT("Voidmarch"),*VMControls::Field(I,Pad),
                Layout[I].IsValid()?*Layout[I].ToString():TEXT("Unbound"));
    }
    Config->SetFloat(TEXT("Voidmarch"),TEXT("Sensitivity"),Sens);
    Config->SetFloat(TEXT("Voidmarch"),TEXT("ADSSensitivity"),ADSSens);
    Config->SetFloat(TEXT("Voidmarch"),TEXT("Sound"),Volume);
    Config->SetFloat(TEXT("Voidmarch"),TEXT("MusicVolume"),Music);
    Config->SetFloat(TEXT("Voidmarch"),TEXT("FieldOfView"),FOV);
    Config->SetFloat(TEXT("Voidmarch"),TEXT("Motion"),Shake);
    Config->SetFloat(TEXT("Voidmarch"),TEXT("HudScale"),HudScale);
    Config->SetFloat(TEXT("Voidmarch"),TEXT("StickRate"),StickRate);
    Config->SetBool(TEXT("Voidmarch"),TEXT("HighContrast"),HighContrast);
    Config->SetBool(TEXT("Voidmarch"),TEXT("InvertControllerY"),Modes.InvertY);
    Config->SetBool(TEXT("Voidmarch"),TEXT("ToggleSprint"),Modes.SprintToggle);
    Config->SetBool(TEXT("Voidmarch"),TEXT("ToggleCrouch"),Modes.CrouchToggle);
    Config->SetBool(TEXT("Voidmarch"),TEXT("ToggleAim"),Modes.AimToggle);
    Config->SetBool(TEXT("Voidmarch"),TEXT("DoubleTapDash"),Modes.DoubleTapDash);
#if !UE_BUILD_SHIPPING
    if(State->Test) {Scratch.Write(VMControls::TestFile(),false);return;}
#endif
    GConfig->Flush(false,GGameUserSettingsIni);
}

bool AVMPilot::ActionHeld(APlayerController* PC,int32 I) const
{
    return (Binds[I].IsValid() && PC->IsInputKeyDown(Binds[I])) ||
        (!WaitNeutral && PadBinds[I].IsValid() && PC->IsInputKeyDown(PadBinds[I]));
}

FString AVMPilot::KeyLabel(int32 I,bool Pad) const
{
    if(!Binds.IsValidIndex(I)) return TEXT("?");
    const FKey Key=Pad?PadBinds[I]:Binds[I];
    if(!Key.IsValid()) return TEXT("Unbound");
    if(Pad) return VMControls::PadName(Key);
    if(Key==EKeys::LeftMouseButton) return TEXT("LMB");
    if(Key==EKeys::RightMouseButton) return TEXT("RMB");
    if(Key==EKeys::LeftShift) return TEXT("Shift");
    if(Key==EKeys::LeftAlt) return TEXT("L Alt");
    if(Key==EKeys::SpaceBar) return TEXT("Space");
    return Key.GetDisplayName().ToString();
}

FString AVMPilot::Button(int I) const
{
    return KeyLabel(I,PadActive);
}

void AVMPilot::ClearBinding(int32 Action)
{
    if(Action<0 || Action>=VM::BindCount) return;
    (Panel?PadBinds:Binds)[Action]=FKey();
    Rebinding=SwapWith=-1;
    SaveKeys();
    Tell(FString(VM::BindLabels[Action])+TEXT(" unbound"),7);
}

bool AVMPilot::ReadBind(APlayerController* PC)
{
    if(Rebinding<0) return false;
    auto Press=[&](FKey K){return (!WaitNeutral || !K.IsGamepadKey()) && PC->WasInputKeyJustPressed(K);};
    if(Press(EKeys::Escape) || Press(EKeys::P) || Press(EKeys::Gamepad_Special_Right))
    {
        Rebinding=SwapWith=-1;
        return true;
    }
    const bool Pad=Panel==1;
    auto& Layout=Pad?PadBinds:Binds;
    if(SwapWith>=0)
    {
        if(Press(EKeys::Gamepad_FaceButton_Right) || Press(EKeys::RightMouseButton))
            Rebinding=SwapWith=-1;
        else if(Press(EKeys::Enter) || Press(EKeys::Gamepad_FaceButton_Bottom) || Press(EKeys::LeftMouseButton))
        {
            Swap(Layout[Rebinding],Layout[SwapWith]);
            Rebinding=SwapWith=-1;
            SaveKeys();
            Tell(TEXT("Bindings swapped"),7);
        }
        return true;
    }
    if(Press(EKeys::Delete)) { ClearBinding(Rebinding);return true; }
    TArray<FKey> Keys;
    EKeys::GetAllKeys(Keys);
    for(const auto& K:Keys)
    {
        if(!(K.IsGamepadKey()?VMControls::Allowed(K,true):VMControls::Digital(K)) || !Press(K)) continue;
        if(K.IsGamepadKey()!=Pad)
        {
            Tell(Pad?TEXT("Use a controller button or Esc to cancel"):TEXT("Use a key or mouse button or Menu to cancel"),6);
            break;
        }
        if(!VMControls::Allowed(K,Pad)) {Tell(TEXT("Reserved input. Choose another."),6);break;}
        const int32 Existing=Layout.IndexOfByKey(K);
        if(Existing>=0 && Existing!=Rebinding)
        {
            SwapWith=Existing;
            MessageTime=0;
            break;
        }
        Layout[Rebinding]=K;
        Rebinding=-1;
        SaveKeys();
        Tell(TEXT("Binding saved"),7);
        break;
    }
    return true;
}
