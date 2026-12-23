#pragma once
#include "CoreMinimal.h"

struct FVMInputModes
{
    // Only these preferences are persisted. Each pilot owns its own latches.
    bool InvertY=false, SprintToggle=true, CrouchToggle=true, AimToggle=false, DoubleTapDash=true;

    struct FButton { bool Down=false, Pressed=false; };
    struct FIntent { bool Sprint, Crouch, Aim, Dash; };

    // SceneViewport negates Gamepad_RightY before the controller sees it.
    // Pitch increases upward. Leave the mouse and movement axes untouched.
    float Pitch(float StickY) const { return InvertY?StickY:-StickY; }

    static int32 MenuStep(float StickY,bool Up,bool Down,float Dt,int32& Previous,float& Repeat)
    {
        // Use one repeat clock. The D-pad takes priority over stick deflection.
        const int32 Direction=(Up || Down)?int32(Down)-int32(Up):StickY<-.55f?1:StickY>.55f?-1:0;
        if(!Direction) { Previous=0; Repeat=0; return 0; }
        Repeat-=Dt;
        if(Direction==Previous && Repeat>0) return 0;
        Repeat=Direction==Previous?.13f:.38f;
        Previous=Direction;
        return Direction;
    }

    void CancelSprint() { Running=BeforeRun=false; }
    void Reset(bool LeavingMenu=false)
    {
        CancelSprint();
        Low=Aiming=BeforeLow=false;
        // Back and confirm may be bound to gameplay actions. Consume the
        // trailing edge of that menu press until release or a fresh press.
        BlockCrouch=BlockAim=BlockSprint=LeavingMenu;
        TapTime=0;
    }

    FIntent Read(float Dt,float Forward,FButton Sprint,FButton Crouch,FButton Aim,bool PadCrouchPressed,
        bool Grounded=true,bool Reloading=false)
    {
        // A press in midair must not prime the next double tap or queue a
        // crouch on landing. Consume a held button until release.
        if(!Grounded)
        {
            TapTime=0;
            Low=BeforeLow=PadCrouchPressed=Crouch.Pressed=false;
            BlockCrouch=Crouch.Down;
        }
        TapTime=FMath::Max(0.f,TapTime-Dt);
        if(!DoubleTapDash || (Crouch.Pressed && !PadCrouchPressed) || Sprint.Pressed) TapTime=0;
        if(!Crouch.Down || Crouch.Pressed) BlockCrouch=false;
        if(!Aim.Down || Aim.Pressed) BlockAim=false;
        if(!Sprint.Down || Sprint.Pressed) BlockSprint=false;
        const bool Tap=DoubleTapDash && PadCrouchPressed;
        const bool Dash=Tap && TapTime>0;
        if(Dash)
        {
            // A single tap responds immediately. Restore the previous stance
            // on the second tap, even if the server denies a dash on cooldown.
            TapTime=0;
            Low=BeforeLow;
            Running=BeforeRun;
            BlockCrouch=true;
        }
        else
        {
            if(Tap) { TapTime=.28f; BeforeLow=Low; BeforeRun=Running; }
            if(Crouch.Pressed) Low=CrouchToggle && !Low;
        }
        if(Aim.Pressed) Aiming=AimToggle && !Aiming;
        if(Sprint.Pressed) Running=SprintToggle && !Running;

        // Pressing sprint while moving can exit a latched stance, but never
        // overrides a physically held aim or crouch control.
        if(Sprint.Pressed && Forward>.1f && !Aim.Pressed && !Crouch.Pressed)
        {
            if(AimToggle) Aiming=false;
            if(CrouchToggle) Low=false;
        }
        // A held trigger can ready the sight for the new magazine without
        // suppressing a sprint while the weapon is still being reloaded.
        const bool Scoped=!Reloading && (AimToggle?Aiming:Aim.Down && !BlockAim);
        const bool Crouched=CrouchToggle?Low:Crouch.Down && !BlockCrouch;
        const bool Fast=SprintToggle?Running:Sprint.Down && !BlockSprint;
        if(Forward<=.1f || Scoped) CancelSprint();
        if(Crouched) Running=false;
        return {Fast && Forward>.1f && !Scoped && !Crouched,Crouched,Scoped,Dash};
    }

#if !UE_BUILD_SHIPPING
    static bool Test()
    {
        FVMInputModes M;
        if(M.Pitch(-1)!=1 || M.Pitch(1)!=-1) return false;
        M.InvertY=true;
        if(M.Pitch(-1)!=-1 || M.Pitch(1)!=1) return false;
        for(bool DPad:{true,false})
        {
            int32 Prev=0;
            float Timer=0;
            auto Step=[&](int Direction,float Dt)
            {
                return MenuStep(DPad?0.f:-float(Direction),DPad && Direction<0,DPad && Direction>0,Dt,Prev,Timer);
            };
            if(Step(1,.01f)!=1 || Step(1,.36f) || Step(1,.03f)!=1 || Step(1,.12f) || Step(1,.02f)!=1 ||
                Step(-1,.01f)!=-1 || Step(-1,.4f)!=-1 || Step(0,.01f) || Step(-1,.01f)!=-1) return false;
        }
        constexpr FButton Press{true,true}, Held{true,false};
        for(bool Toggle:{true,false})
        {
            FVMInputModes Reload;
            Reload.SprintToggle=Toggle;
            const auto Start=Reload.Read(.01f,1,Press,{},Held,false,true,true);
            const auto During=Reload.Read(.01f,1,Toggle?FButton{}:Held,{},Held,false,true,true);
            const auto Finish=Reload.Read(.01f,1,Held,{},Held,false,true,false);
            if(!Start.Sprint || !During.Sprint || During.Aim || Finish.Sprint || !Finish.Aim) return false;
            FVMInputModes Runner;
            Runner.CrouchToggle=Toggle;
            if(!Runner.Read(.01f,1,{},Press,{},true).Crouch) return false;
            const auto Mid=Runner.Read(.01f,1,{},Press,{},true,false);
            if(Mid.Crouch || Mid.Dash || Runner.Read(.01f,1,{},Held,{},false).Crouch) return false;
            Runner.Read(.01f,1,{},{},{},false);
            const auto After=Runner.Read(.01f,1,{},Press,{},true);
            if(After.Dash || !After.Crouch) return false;
        }
        auto Idle=[&](float Dt=.01f){return M.Read(Dt,1,{},{},{},false);};
        auto Tap=[&](){return M.Read(.01f,1,{},Press,{},true);};
        if(!M.Read(.01f,1,Press,{},{},false).Sprint || !Idle().Sprint || !Tap().Crouch) return false;
        Idle(.18f);
        const auto Resume=Tap();
        if(!Resume.Dash || Resume.Crouch || !Resume.Sprint || !Idle().Sprint) return false;
        M.Read(.01f,0,{},{},{},false);
        if(Idle().Sprint || !Tap().Crouch || !Idle(.31f).Crouch || Tap().Dash || !Tap().Crouch) return false;
        M.Reset();
        if(!M.Read(.01f,1,{},{},Press,false).Aim || Idle().Aim) return false;
        M.SprintToggle=M.CrouchToggle=false;
        M.Reset(true);
        const auto Back=M.Read(.01f,1,Held,Held,Held,false);
        if(Back.Sprint || Back.Crouch || Back.Aim || Back.Dash) return false;
        M.AimToggle=true;
        if(!M.Read(.01f,1,Press,{},{},false).Sprint || Idle().Sprint) return false;
        if(!M.Read(.01f,1,{},{},Press,false).Aim || !Idle().Aim || M.Read(.01f,1,{},{},Press,false).Aim) return false;
        if(!Tap().Crouch || Idle().Crouch) return false;
        const auto Dodge=Tap();
        if(!Dodge.Dash || Dodge.Crouch || M.Read(.01f,1,{},Held,{},false).Crouch) return false;
        M.DoubleTapDash=false;
        M.Reset();
        return Tap().Crouch && !Idle().Crouch && !Tap().Dash;
    }
#endif

private:
    bool Running=false, Low=false, Aiming=false;
    bool BeforeRun=false, BeforeLow=false;
    bool BlockCrouch=false, BlockAim=false, BlockSprint=false;
    float TapTime=0;
};
