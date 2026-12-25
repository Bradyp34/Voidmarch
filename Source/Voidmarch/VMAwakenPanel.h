#pragma once
#include "VMGame.h"
#include "VMAwaken.h"
#include "VMRelic.h"
#include "VMBuild.h"
#include "VMFieldPanel.h"

// Use the same silhouettes on the reward stand, the bag and the field HUD.
// A relic's color never appears on its undiscovered inventory row.
namespace VMAwakenPanel
{
template<class L>
void Glyph(int Id,float X,float Y,float Scale,uint32 Tint,const L& Line)
{
    const auto Path=[&](std::initializer_list<int> Points,float Width=2.f)
    {
        const int* V=Points.begin();
        for(int I=2;I<int(Points.size());I+=2)
            Line(X+Scale*V[I-2],Y+Scale*V[I-1],X+Scale*V[I],Y+Scale*V[I+1],Tint,Width*Scale);
    };
    switch(Id)
    {
    case 0: // Siphon
        Path({0,-11,7,-1,7,5,3,9,-3,9,-7,5,-7,-1,0,-11});
        Path({0,-2,0,6}); Path({-4,2,4,2}); break;
    case 1: // Arc web
        Path({2,-10,-5,1,4,-1,-2,10},2.5f);
        Path({-4,-8,-10,-4,-10,4,-5,7}); Path({5,-7,10,-4,10,4,4,8}); break;
    case 2: // Spare fuse
        Path({-6,-7,6,-7,6,8,-6,8,-6,-7});
        Path({-4,-11,4,-11}); Path({-9,-3,-6,-3,-1,4,2,-3,6,2,9,2}); break;
    case 3: // Flash frost
        Path({0,-11,0,11}); Path({-10,-5,10,5}); Path({-10,5,10,-5});
        for(int S:{-1,1}) Path({-4,9*S,0,5*S,4,9*S});
        break;
    case 4: // Starling
        Path({-10,-7,0,5,10,-7,6,4,0,10,-6,4,-10,-7});
        Path({-4,-10,0,-5,4,-10}); break;
    case 5: // Second heart
        Path({0,10,-10,0,-10,-5,-6,-9,0,-5,6,-9,10,-5,10,0,0,10});
        Path({-6,0,-3,0,-1,-3,2,3,4,0,6,0}); break;
    case 6: // Reactor
        Path({0,-6,5,-3,5,3,0,6,-5,3,-5,-3,0,-6});
        Path({-2,0,2,0});
        for(int S:{-1,1})
        {
            Path({-5,10*S,5,10*S}); Path({9*S,-6,9*S,6});
        }
        break;
    case 7: // Bounty
        Path({-10,-4,-6,-8,6,-8,10,-4,10,4,6,8,-6,8,-10,4,-10,-4});
        Path({0,-5,4,0,0,5,-4,0,0,-5}); break;
    case 8: // Carapace
        Path({0,-10,9,-6,7,5,0,10,-7,5,-9,-6,0,-10});
        Path({-8,-5,0,0,8,-5}); Path({0,0,0,10}); break;
    case 9: // Split core
        Path({-2,-9,-10,0,-2,9,-4,0,-2,-9});
        Path({2,-9,10,0,2,9,4,0,2,-9}); break;
    case 10: // Rewind
        Path({-8,2,-8,-5,-3,-9,4,-9,9,-4,9,4,4,9,-3,9});
        Path({-11,-3,-8,2,-3,-2}); Path({0,-5,0,1,5,3}); break;
    case 11: // Ion leech
        Path({-10,-6,-7,4,0,10,7,4,10,-6});
        Path({3,-10,-4,-1,3,-1,-2,5},2.5f); break;
    }
}

inline FString Cooldown(int Id)
{
    const float Delay=VMAwaken::Info(Id).Cooldown;
    if(Delay<=0) return TEXT("Single use");
    return FString::Printf(TEXT("%.1f s cooldown"),Delay);
}

template<class L,class T>
void Header(const FVMKit& K,bool Gate,const VMUI::FBrush& UI,const L& Line,const T& Label)
{
    using namespace VM;
    const int Active=VMAwaken::Active(K);
    if(Active>=0)
    {
        const auto& Relic=Artifacts[Active];
        Glyph(Active,331,97,1,Relic.Color,Line);
        Label(TEXT("AWAKENED"),354,88,16,Relic.Color,0,95);
        Label(Relic.Name,643,83,22,Paper,1,184);
    }
    else
    {
        UI.Gem(331,96,10,Gold,true);
        Label(Gate?TEXT("Awaken one relic for free"):TEXT("Awaken one relic at a gate"),354,83,22,Gold,0,289);
    }
    Label(Active>=0?TEXT("Switch for free at any gate. Keep all passives."):TEXT("All collected relics keep their passive effects."),
        643,115,17,Muted,1,328);
}

template<class L,class T>
void Row(const FVMKit& K,const FVMRun& Run,int Id,float Top,bool On,const VMUI::FBrush& UI,const L& Line,const T& Label)
{
    using namespace VM;
    const bool Held=K.Has(Id);
    const bool Known=Held || (Run.SeenRelics&(1<<Id));
    const auto& Relic=Artifacts[Id];
    const uint32 Tint=Known?Relic.Color:Muted;
    UI.Row(48,Top,595,46,On,Tint,Line);
    if(!Known)
    {
        UI.Symbol(7,77,Top+23,On?Gold:Muted,Line);
        Label(TEXT("Undiscovered relic"),109,Top+11,20,On?Paper:Muted);
        return;
    }
    const int Active=VMAwaken::Active(K);
    const bool Lit=Id==Active;
    const bool Can=Held && !Lit && Run.Stage==VM::Gate && K.HP>0;
    if(Lit)
    {
        UI.Plate(58,Top+5,38,36,0x352C46,VMUI::Deep,8);
        UI.Gem(92,Top+8,6,Gold,true);
    }
    Glyph(Id,77,Top+23,1.17f,Held || On?Tint:Muted,Line);
    Label(Relic.Name,109,Top+10,22,Held || On?Paper:Muted,0,157);
    Label(Relic.Benefit,275,Top+12,17,On?Paper:Muted,0,248);
    const uint32 Tone=Lit?Mint:Can?Gold:Muted;
    if(Lit || Can) UI.Plate(532,Top+10,99,26,Lit?0x1C4846:0x453843,VMUI::Deep,5);
    Label(Lit?TEXT("Awakened"):Can?(Active>=0?TEXT("Switch"):TEXT("Awaken")):
        Held?TEXT("Passive"):TEXT("Not held"),581,Top+13,16,Tone,.5f,89);
}

template<class R,class L,class T>
void Bag(const FVMKit& K,const FVMRun& Run,int Id,float X,float Y,const VMUI::FBrush& UI,
         const R& Rect,const L& Line,const T& Label)
{
    using namespace VM;
    // Keep both the loadout and all seven existing run stats visible even
    // when the weapon, blade and ordnance each have two bonus lines.
    UI.Panel(X,Y,172,202,Ice,Line);
    auto Stat=[&](int I,const TCHAR* Name,const FString& Value)
    {
        const float Top=Y+10+I*25+(I>=3?7:0);
        Label(Name,X+13,Top+1,16,I<3?Ice:Muted,0,80);
        Label(Value,X+157,Top,17,Paper,1,62);
    };
    Stat(0,TEXT("Movement"),FString::Printf(TEXT("%.0f%%"),VMBuild::MoveSpeed(K)*100));
    Stat(1,TEXT("Melee"),FString::Printf(TEXT("+%d%%"),K.EdgePower));
    Stat(2,TEXT("Armor"),FString::FromInt(K.Armor));
    Rect(X+13,Y+85,144,1,VMUI::Edge);
    Stat(3,TEXT("Kills"),FString::FromInt(K.Frags));
    Stat(4,TEXT("Weak hits"),FString::FromInt(K.WeakHits));
    Stat(5,TEXT("Dmg dealt"),FString::FromInt(K.DamageDone));
    Stat(6,TEXT("Dmg taken"),FString::FromInt(K.DamageTaken));

    X+=182;
    const bool Held=K.Has(Id);
    if(!Held && !(Run.SeenRelics&(1<<Id)))
    {
        UI.Panel(X,Y,428,202,Muted,Line);
        UI.Symbol(7,X+214,Y+41,Muted,Line);
        Label(TEXT("Undiscovered relic"),X+214,Y+67,26,Paper,.5f,380);
        Label(TEXT("Collect this relic to reveal its powers."),X+214,Y+112,18,Muted,.5f,384);
        Label(TEXT("Look in crates, caches and fabricators."),X+214,Y+144,18,Muted,.5f,384);
        return;
    }
    const int Active=VMAwaken::Active(K);
    const auto& Power=VMAwaken::Info(Id);
    const auto& Relic=Artifacts[Id];
    const uint32 C=Relic.Color;
    UI.Panel(X,Y,428,202,C,Line);
    Glyph(Id,X+32,Y+30,1.2f,C,Line);
    Label(Relic.Name,X+58,Y+13,26,Paper,0,199);
    Label(Id==Active?TEXT("AWAKENED"):Held?TEXT("PASSIVE"):TEXT("NOT HELD"),X+409,Y+21,16,Id==Active?Mint:C,1,135);
    Label(Relic.Benefit,X+19,Y+47,17,Muted,0,390);
    Rect(X+16,Y+74,396,1,VMUI::Edge);
    UI.Gem(X+26,Y+94,8,C,true);
    Label(Power.Name,X+43,Y+80,21,C,0,227);
    Label(Cooldown(Id),X+408,Y+85,16,Muted,1,131);
    Label(Power.Trigger,X+19,Y+108,18,Paper,0,390);
    Label(Power.Effect,X+19,Y+132,18,Paper,0,390);
    const bool Can=Held && Id!=Active && Run.Stage==VM::Gate && K.HP>0;
    const FString Action=!Held?FString(TEXT("Collect this relic again to awaken it.")):
        Id==Active?FString(TEXT("Both effects are active.")):
        !Can?FString(TEXT("Awaken this relic for free at the next gate.")):
        Active<0?FString(TEXT("Select this relic to awaken it for free.")):
        FString::Printf(TEXT("Switch from %s for free. Both passives stay."),Artifacts[Active].Name);
    Rect(X+15,Y+160,398,29,Id==Active?Mint:Can?Gold:Muted,.11f);
    Label(Action,X+214,Y+164,17,Id==Active?Mint:Can?Gold:Muted,.5f,381);
}

template<class R,class L,class T>
float Field(const AVMPilot& P,const FVMRun& Run,float H,const VMFieldPanel::FPlates& Surface,
            const R& Rect,const L& Line,const T& Label)
{
    using namespace VM;
    const int Active=VMAwaken::Active(P.Kit);
    const float Top=H-294;
    if(Run.Stage==VM::Gate)
    {
        if(VMRelic::Active(P.Kit)<(Active<0?1:2)) return 0;
        const uint32 Tone=Active<0?Gold:Artifacts[Active].Color;
        Surface.Plate(32,Top-6,313,36,Tone,8);
        VMFieldPanel::Key(P.Button(PackKey),43,Top+1,47,Tone,Rect,Label);
        if(Active<0)
            Label(TEXT("Bag    Awaken a relic for free"),101,Top+1,18,Gold,0,230);
        else
        {
            Glyph(Active,112,Top+12,.83f,Tone,Line);
            Label(Artifacts[Active].Name,132,Top+1,17,Paper,0,109);
            Label(TEXT("Switch relic"),332,Top+2,16,Tone,1,85);
        }
        return 40;
    }
    // A consumed relic can trigger on its last use. Let that receipt finish
    // even if the loadout update arrives first.
    const bool Flash=P.AwakeFlash>0 && uint32(P.AwakeLast)<VMRelic::Count;
    const int Id=Flash?P.AwakeLast:Active;
    if(Id<0) return 0;
    const auto& Relic=Artifacts[Id];
    const auto& Power=VMAwaken::Info(Id);
    const bool Waiting=Run.Countdown>0;
    const bool Ready=P.AwakeTime<=0 && !Waiting;
    const uint32 Tone=Relic.Color;
    Surface.Plate(32,Top,278,30,Tone,7);
    if(Flash) Rect(39,Top+1,263,27,Tone,.19f*FMath::Clamp(P.AwakeFlash/.35f,0.f,1.f));
    Glyph(Id,54,Top+15,.87f,Tone,Line);
    Label(Flash?Power.Name:Relic.Name,75,Top+4,17,Flash?Tone:Paper,0,138);
    const FString State=Flash?FString(TEXT("TRIGGERED")):Waiting?FString(TEXT("WAIT")):Ready?FString(TEXT("READY")):
        FString::Printf(TEXT("%.1f s"),FMath::Max(.1f,P.AwakeTime));
    Label(State,297,Top+5,15,Flash?Paper:Ready?Tone:Muted,1,77);
    const float Progress=1.f-FMath::Clamp(P.AwakeTime/FMath::Max(.01f,Power.Cooldown),0.f,1.f);
    Rect(36,Top+28,266*Progress,2,Tone);
    return 34;
}

template<class L,class T>
void Practice(int World,float W,float H,const VMUI::FBrush& UI,const L& Line,const T& Label)
{
    using namespace VM;
    const float X=(W+694)*.5f-304,Y=H*.5f-242;
    UI.Panel(X,Y,608,484,Gold,Line);
    Label(TEXT("RELIC PRACTICE"),X+24,Y+19,17,Gold);
    Label(VMTravel::PoolName(World),X+584,Y+14,22,Paper,1,252);
    Label(TEXT("You start with all 12 relics and their passive effects."),X+24,Y+54,19,Paper,0,552);
    for(int I=0;I<2;++I)
    {
        const int Id=2*World+I;
        const auto& Relic=Artifacts[Id];
        const auto& Power=VMAwaken::Info(Id);
        const float Top=Y+97+I*162;
        UI.Plate(X+20,Top,568,151,UI.Contrast?0:0x292D47,VMUI::Deep,11);
        Glyph(Id,X+66,Top+44,2.1f,Relic.Color,Line);
        Label(Relic.Name,X+112,Top+10,26,Paper,0,269);
        Label(I?TEXT("TRY NEXT"):TEXT("AWAKENED"),X+564,Top+17,16,I?Muted:Mint,1,159);
        Label(Power.Name,X+112,Top+51,21,Relic.Color,0,267);
        Label(Cooldown(Id),X+564,Top+55,16,Muted,1,157);
        Label(Power.Trigger,X+44,Top+84,19,Paper,0,520);
        Label(Power.Effect,X+44,Top+112,19,Paper,0,520);
    }
    UI.Gem(X+40,Y+443,9,Gold,true);
    Label(TEXT("Open your bag to switch before the fight."),X+65,Y+430,21,Gold,0,511);
}
}
