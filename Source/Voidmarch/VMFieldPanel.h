#pragma once
#include "VMGame.h"
#include "VMDash.h"
#include "VMEvade.h"
#include "VMTactics.h"
#include "VMPressure.h"
#include "VMInterface.h"
#include <initializer_list>

namespace VMFieldPanel
{
// Keep the outer edge of each bank brighter so the ink fades inward.
// A sixteenth of the action tint over the dark base keeps labels legible.
struct FPlates
{
    const VMUI::FBrush& Brush;
    void Plate(float L,float T,float W,float H,uint32 Tone,float Cut=10,bool Right=false) const
    {
        const uint32 Edge=Brush.Contrast?0:0x191C30+((Tone>>4)&0x0F0F0F);
        const uint32 Deep=Brush.Contrast?0:VMUI::Deep;
        Brush.Plate(L,T,W,H,Right?Deep:Edge,Right?Edge:Deep,Cut);
    }
};

template<class R,class T>
void Key(const FString& Button,float L,float Y,float Width,uint32 Tint,const R& Rect,const T& Label)
{
    Rect(L,Y,Width,21,VM::Ink);
    Rect(L,Y,Width,20,Tint,.18f);
    Rect(L+2,Y+20,Width-4,1.5f,Tint,.86f);
    Label(Button,L+.5f*Width,Y+1,15,Tint,.5f,Width-4);
}

// Glyphs use the same visual IDs as their in-world effects. The alternate
// tactical therefore follows the equipped action instead of the species.
template<class L>
void Glyph(int Id,float X,float Y,uint32 Tint,const L& Line)
{
    auto Draw=[&](std::initializer_list<int> Points,float Size=2.2f)
    {
        const int* V=Points.begin();
        for(int I=2;I<int(Points.size());I+=2)
            Line(X+V[I-2],Y+V[I-1],X+V[I],Y+V[I+1],Tint,Size);
    };
    auto Gem=[&](int A,int B,int Radius)
    {
        Draw({A,B-Radius,A+Radius,B,A,B+Radius,A-Radius,B,A,B-Radius});
    };
    switch(Id)
    {
        case INDEX_NONE: // Dash
            Draw({-7,-7,0,0,-7,7},3);
            Draw({0,-7,7,0,0,7},3);
            break;
        case 0: // Shatter
            Draw({-5,-9,3,-9,9,-5}); Gem(0,2,8); Gem(0,2,3); break;
        case 1: // Arc
            Draw({-7,-6,-9,1,-6,6}); Draw({7,6,9,-1,6,-6});
            Draw({3,-10,-4,1,3,-1,-3,10},2.5f); break;
        case 2: case 11: case 25: // Flame
            Draw({-1,-10,6,-4,8,2,5,8,-4,8,-8,3,-6,-4,-3,0,-1,-10});
            Draw({-1,7,1,1,3,5});
            if(Id==25) Draw({-11,8,-8,9,9,9,11,8});
            break;
        case 3: // Cryo prism
            Draw({0,-10,8,-2,4,7,0,10,-4,7,-8,-2,0,-10});
            Draw({-8,-2,0,1,8,-2}); Draw({0,1,0,9}); break;
        case 4: case 18: // Bloom and spores
            Gem(0,-6,4); Gem(-6,0,4); Gem(6,0,4); Gem(0,6,4);
            if(Id==18) Gem(0,0,3);
            break;
        case 5: case 12: case 16: case 23: // Gravity
            Draw({-9,1,-5,-7,4,-8,9,-2,7,6,-2,9,-6,4,-3,-2,2,-3,4,1,1,3});
            if(Id==12) Draw({-9,6,-10,9,-6,10});
            if(Id==23) Draw({-11,3,-1,0,11,-3});
            break;
        case 6: // Rift
            Gem(0,0,5); Draw({-4,-9,-9,0,-4,9}); Draw({4,-9,9,0,4,9}); break;
        case 7: case 9: // Aegis and Barrier pulse
            Draw({0,-9,8,-6,7,3,0,10,-7,3,-8,-6,0,-9});
            if(Id==7) Gem(0,-1,3);
            else Draw({-5,1,-2,1,0,-4,2,1,5,1});
            break;
        case 8: // Breach
            Draw({-6,-8,-10,0,-6,8}); Draw({6,-8,10,0,6,8});
            Draw({-2,-6,3,0,-2,6,-2,-6}); break;
        case 10: // Quick cycle
            Draw({-9,-1,-5,-7,3,-7,8,-2,3,-2}); Draw({9,1,5,7,-3,7,-8,2,-3,2}); break;
        case 13: case 21: // Shield
            Draw({0,-9,8,-6,7,3,0,10,-7,3,-8,-6,0,-9}); Draw({0,-5,0,4},3);
            if(Id==21) Draw({-4,0,4,0}); break;
        case 14: case 24: // Storm
            Draw({2,-10,-6,1,0,1,-2,10,7,-2,1,-2,2,-10});
            if(Id==14){Draw({-5,-8,-9,-2});Draw({5,8,9,2});}
            break;
        case 15: case 20: case 22: // Ice
            Draw({0,-10,0,10}); Draw({-9,-5,9,5}); Draw({-9,5,9,-5});
            Draw({-4,-8,0,-5,4,-8}); Draw({-4,8,0,5,4,8});
            break;
        case 17: // Surge
            Draw({-10,-6,-5,0,-10,6}); Draw({-4,-6,1,0,-4,6}); Draw({2,-6,7,0,2,6}); break;
        case 19: // Focus
            Gem(0,0,7); Draw({-11,0,-5,0}); Draw({5,0,11,0}); Draw({0,-3,0,3},3); break;
        default: Gem(0,0,8); break;
    }
}

// The dash chevrons gain a spark when the player actually dodges an attack.
// Use the same mark in the field, roster and pause menu.
template<class L>
void CounterMark(const VMUI::FBrush& UI,float X,float Y,uint32 Tint,const L& Line)
{
    Glyph(INDEX_NONE,X-3,Y+1,Tint,Line);
    UI.Gem(X+7,Y-6,5.5f,VM::Paper,true);
}

template<class R>
void Recharge(float X,float Y,float Remaining,float Total,uint32 Tint,const R& Rect)
{
    if(Remaining<=0 || Total<=0) return;
    Rect(X+7,Y+33,271,3,0x383951);
    Rect(X+7,Y+33,271*FMath::Clamp(1-Remaining/Total,0.f,1.f),3,Tint);
}

// Borrow the dash row instead of stacking another notice over the relics.
// The remaining cooldown stays visible even when the player aims immediately.
template<class R,class L,class T>
bool CounterNotice(const AVMPilot& P,float H,const FPlates& Surface,const R& Rect,const L& Line,const T& Label)
{
    using namespace VM;
    if(P.EvadeFlash<=0 || P.Kit.HP<=0 || P.State->Run.Stage!=Fight || P.EvadeId!=P.Kit.Op) return false;
    const auto& Gift=VMEvade::Info(P.EvadeId);
    const auto& UI=Surface.Brush;
    const uint32 C=UI.Contrast?Paper:Gift.Tint;
    const float A=32,Y=H-232;
    Surface.Plate(A,Y,278,36,C,6);
    CounterMark(UI,A+18,Y+18,C,Line);
    UI.Plate(A+36,Y+6,69,23,C,C,4);
    Label(TEXT("PERFECT"),A+70,Y+8,15,VMUI::Deep,.5f,62);
    Label(Gift.Name,A+112,Y+7,18,Paper,0,103);
    const bool Ready=P.CanDash();
    const FString Status=Ready?FString(TEXT("Ready")):P.DashCooldown>0?
        FString::Printf(TEXT("%.1f s"),FMath::Max(.1f,P.DashCooldown)):FString(TEXT("In air"));
    Label(Status,A+267,Y+7,16,Ready?C:Paper,1,47);
    Recharge(A,Y,P.DashCooldown,VMDash::Period(P.Kit.DashRate),C,Rect);
    return true;
}

template<class R,class L,class T>
void Vitals(const AVMPilot& P,float H,bool BaseNow,const FPlates& Surface,const R& Rect,const L& Line,const T& Label)
{
    using namespace VM;
    const auto& K=P.Kit;
    const float A=32,Top=H-113;
    const float HP=FMath::Clamp(K.HP/K.MaxHP(),0.f,1.f);
    const uint32 Health=K.HP<40.f?Red:Mint;
    Surface.Plate(A,Top,278,81,Health,13);
    Line(A+13,Top,A+78,Top,Health,2.5f);
    Rect(A+16,Top+16,6,19,Health);
    Rect(A+10,Top+22,18,6,Health);
    Label(FString::FromInt(FMath::CeilToInt(K.HP)),A+104,Top+1,36,K.HP<40.f?Red:Paper,1,70);
    Label(FString::Printf(TEXT("of %.0f"),K.MaxHP()),A+113,Top+18,16,Muted,0,51);
    // Major divisions are 25 HP, with a limit for high-vitality builds.
    constexpr float Span=248.f;
    if(K.Barrier>0)
    {
        Glyph(7,A+181,Top+23,Ice,Line);
        Label(FString::FromInt(FMath::CeilToInt(K.Barrier)),A+216,Top+8,23,Ice,1,24);
        Label(FString::Printf(TEXT("%ds"),K.BarrierSeconds),A+261,Top+13,18,Paper,1,37);
        Rect(A+15,Top+39,Span,4,0x264661);
        Rect(A+15,Top+39,Span*K.Barrier/FVMKit::BarrierCap,4,Ice);
    }
    else Label(Ops[K.Op].Name,A+261,Top+13,21,Paper,1,94);
    Rect(A+15,Top+46,Span,12,0x3B354D);
    Rect(A+15,Top+46,Span*HP,12,Health);
    Rect(A+15,Top+46,Span*HP,2,Paper,.42f);
    for(int I=1;I<=12 && I*25<K.MaxHP();++I)
        Rect(A+14+Span*I*25/K.MaxHP(),Top+46,2,12,Ink,.81f);
    Line(A+21,Top+61,A+16,Top+67,Ice,2);
    Line(A+16,Top+67,A+22,Top+67,Ice,2);
    Line(A+22,Top+67,A+17,Top+73,Ice,2);
    Rect(A+30,Top+65,233,5,0x383951);
    Rect(A+30,Top+65,233*FMath::Clamp(P.Energy,0.f,1.f),5,Ice);

    const bool Shortcut=P.PadActive && P.Modes.DoubleTapDash && P.PadBinds[CrouchKey].IsValid();
    const bool Bound=(P.PadActive?P.PadBinds:P.Binds)[DashKey].IsValid();
    const bool DashReady=P.CanDash() && (Bound || Shortcut);
    auto Row=[&](float Y,int Id,int Bind,const TCHAR* Name,float Left,float Total)
    {
        const bool Dash=Bind==DashKey;
        const bool Ready=Dash?DashReady:Left<=0;
        const uint32 Accent=Dash?Ice:VMAbility::Color(Id);
        const uint32 Tone=Ready?Accent:Muted;
        const bool Dual=Dash && Bound && Shortcut;
        FString Input=Dash && !Bound?FString():P.Button(Bind);
        if(Dash && Shortcut)
        {
            if(Bound) Input+=TEXT("  or  ");
            Input+=P.Button(CrouchKey)+TEXT(" x2");
        }
        Surface.Plate(A,Y,278,36,Ready?Tone:0x45445F,6);
        Rect(A+4,Y+3,30,30,Accent,Ready?.15f:.05f);
        Glyph(Id,A+19,Y+18,Tone,Line);
        const float KeyWidth=Dual?88:Input.Len()<=3?36:53;
        if(!Input.IsEmpty()) Key(Input,A+41,Y+7,KeyWidth,Tone,Rect,Label);
        const float Start=Input.IsEmpty()?A+42:A+50+KeyWidth;
        const bool Free=Dash && !Bound && !Shortcut;
        Label(Name,Start,Y+7,17,Ready?Paper:Muted,0,A+(Free?190:206)-Start);
        const FString Status=Free?FString(TEXT("Unbound")):Ready?FString(TEXT("Ready")):
            Left>0?FString::Printf(TEXT("%.1f s"),FMath::Max(.1f,Left)):
            P.State->Run.Countdown>0?FString(TEXT("Wait")):FString(TEXT("In air"));
        Label(Status,A+264,Y+7,16,Ready?Tone:Paper,1,Free?69:54);
        Recharge(A,Y,Left,Total,Accent,Rect);
    };
    if(K.HP>0 && !CounterNotice(P,H,Surface,Rect,Line,Label))
        Row(H-(BaseNow?154:232),INDEX_NONE,DashKey,TEXT("Dash"),P.DashCooldown,VMDash::Period(K.DashRate));
    if(BaseNow) return;
    const int Power=VMAbility::PowerId(K.Power);
    const int Tactical=VMAbility::TacticalBase+(K.Alt?VMTactics::Visual(K.Op):K.Op);
    Row(H-193,Power,CastKey,VMAbility::Name(Power),P.Grenade,(P.CastPower==7?18.f:9.f)*K.PowerRoll.Recharge());
    Row(H-154,Tactical,SkillKey,K.Alt?VMTactics::Name(K.Op):VMAbility::Name(Tactical),P.Skill,K.TacticalCooldown());
    if(P.Buff>0 || P.Guard>1.6f)
    {
        const TCHAR* Effect=P.Buff<=0?TEXT("Guarded"):K.Op!=11?TEXT("Overdrive"):
            K.Arm().Family==5?TEXT("Overdrive"):P.Scoped?TEXT("Piercing"):TEXT("Aim to pierce");
        Rect(A,H-258,172,23,Ink,.92f);
        Label(Effect,A+9,H-256,16,Gold,0,101);
        Label(FString::Printf(TEXT("%.1f s"),P.Buff>0?P.Buff:P.Guard),A+162,H-256,16,Paper,1,50);
    }
}

template<class R,class L,class T>
void Weapon(const AVMPilot& P,float W,float H,const FPlates& Surface,const R& Rect,const L& Line,const T& Label)
{
    using namespace VM;
    const auto& K=P.Kit;
    const float X=W-318,Y=H-113;
    const int Capacity=FMath::Max(1,K.MaxAmmo());
    const uint32 Tint=Tints[K.Arm().Element];
    const uint32 Tone=K.Ammo<=0?Red:K.Ammo<=FMath::Max(1,Capacity/5)?Gold:Paper;
    Surface.Plate(X,Y,286,81,Tint,13,true);
    Line(X+208,Y,X+286,Y,Tint,2.5f);
    Label(K.Arm().Name,X+16,Y+7,22,Paper,0,K.Tier?135:181);
    if(K.Tier)
    {
        Rect(X+154,Y+10,44,20,Tint,.20f);
        Label(FString::Printf(TEXT("Lv %d"),K.Tier),X+176,Y+11,15,Tint,.5f,39);
    }
    if(P.Reload>0)
    {
        Label(TEXT("Reloading"),X+16,Y+36,17,Gold);
        Label(FString::Printf(TEXT("%.1f s"),FMath::Max(P.Reload,.1f)),X+196,Y+36,16,Paper,1,74);
    }
    else
    {
        const int Icons[]={0,1,2,15,4,5};
        Glyph(Icons[K.Arm().Element],X+25,Y+47,Tint,Line);
        Label(Elements[K.Arm().Element],X+40,Y+36,17,Tint,0,78);
        Label(K.Mod?Prefix[K.Mod]:Families[K.Arm().Family],X+198,Y+37,16,Muted,1,78);
    }
    Rect(X+205,Y+10,1,48,Muted,.28f);
    Label(FString::FromInt(K.Ammo),X+244,Y-2,36,Tone,.5f,62);
    Label(FString::Printf(TEXT("of %d"),Capacity),X+244,Y+38,16,Muted,.5f,60);
    // Each mark is a round for short magazines and one of up to 24
    // proportional sections for automatics. Reload has a continuous fill.
    const int Count=P.Reload>0?1:FMath::Min(24,Capacity);
    const float Span=255.f/Count;
    const float Fraction=P.Reload>0?1-P.Reload/K.ReloadTime():float(K.Ammo)/Capacity;
    for(int I=0;I<Count;++I)
    {
        const float Fill=FMath::Clamp(Fraction*Count-I,0.f,1.f);
        const float A=X+16+Span*I,B=Span-(Count>1?2.f:0.f);
        Rect(A,Y+65,B,7,0x3C405B);
        if(Fill>0) Rect(A,Y+65,B*Fill,7,P.Reload>0?Gold:Tone==Paper?Tint:Tone);
    }
}

template<class L>
void Orbit(float X,float Y,int Planet,uint32 Tint,const L& Line)
{
    // Terrain cuts are fixed by planet. The same orbit carries each one.
    auto Arc=[&](int First,int End,float A,float B,uint32 C,float Thickness)
    {
        auto At=[&](float Angle)
        {
            const float U=A*FMath::Cos(Angle),V=B*FMath::Sin(Angle);
            return FVector2D(X+.8988f*U+.4384f*V,Y-.4384f*U+.8988f*V);
        };
        auto Last=At(First*UE_PI/12.f);
        for(int I=First+1;I<=End;++I)
        {
            const auto To=At(I*UE_PI/12.f);
            Line(Last.X,Last.Y,To.X,To.Y,C,Thickness);
            Last=To;
        }
    };
    Arc(0,24,15,15,Tint,2.8f);
    Arc(-5,2,21,6,Tint,2.f);
    Arc(2,12,21,6,VM::Paper,2.f);
    Arc(12,15,21,6,Tint,2.f);
    switch(Planet)
    {
        case 0:
            Line(X-11,Y-2,X-4,Y-6,Tint,4);
            Line(X-5,Y-6,X-1,Y-13,Tint,5);
            Line(X+11,Y+1,X+5,Y+9,Tint,4);
            break;
        case 1: Arc(12,23,9,7,Tint,2); break;
        case 2: Line(X-10,Y-4,X+3,Y-8,Tint,3);Line(X-4,Y+9,X+9,Y+3,Tint,3);break;
        case 3: Line(X-9,Y-8,X-2,Y-2,Tint,2);Line(X-2,Y-2,X+4,Y-11,Tint,2);break;
        case 4: Arc(0,24,9,9,Tint,2);break;
        case 6: Line(X+3,Y-13,X-4,Y,Tint,3);Line(X-4,Y,X+4,Y+10,Tint,3);break;
        case 7: Line(X-5,Y+8,X,Y-7,Tint,3);Line(X,Y-7,X+9,Y+4,Tint,3);break;
        case 8: Arc(12,22,11,4,Tint,3);break;
        case 9: Line(X-12,Y-4,X+9,Y-9,Tint,3);Line(X-8,Y+7,X+11,Y+3,Tint,3);break;
        default: Line(X-6,Y-9,X+5,Y-2,Tint,2);Line(X-6,Y-9,X-8,Y+4,Tint,2);break;
    }
    Line(X+15,Y-17,X+21,Y-17,VM::Gold,2);
    Line(X+18,Y-21,X+18,Y-13,VM::Gold,2);
}

template<class R,class L,class T,class M>
void Location(const FVMRun& Run,bool AtBase,const FPlates& Surface,const R& Rect,const L& Line,const T& Label,const M& Mark)
{
    using namespace VM;
    constexpr uint32 Planets[]={0x7DF7BD,0xBAC6FF,0xFFA27D,0x83E7FF,0xFFC580,0xD393FF};
    static_assert(UE_ARRAY_COUNT(Planets)==UE_ARRAY_COUNT(Worlds));
    const uint32 Tone=AtBase?Ice:Run.Branched()?VMTravel::Place(Run.Destination()).Tint:Planets[Run.World];
    Surface.Plate(32,27,AtBase?258:334,74,Tone,11);
    Line(43,27,93,27,Tone,2.5f);
    if(AtBase)
    {
        Mark(67,65,.91f);
        Label(TEXT("VOIDMARCH"),103,34,24);
        Label(TEXT("Orbital base  01"),103,67,18,Tone);
        return;
    }
    Orbit(66,65,Run.Destination(),Tone,Line);
    const int Choice=VMPressure::Difficulty(Run);
    const uint32 Difficulty=Choice==2?Red:Choice==1?Gold:Ice;
    Label(Run.PlaceName(),102,33,25,Paper,0,144);
    Label(FString::Printf(TEXT("%s %02d"),Run.Cache()?TEXT("Depot"):Run.Boss()?TEXT("Boss"):TEXT("Room"),Run.ShortVisit()?Run.Leg:Run.Depth()),
        102,67,17,Tone,0,78);
    Label(Paths[Choice],189,67,17,Difficulty,0,65);
    Rect(261,41,1,47,Muted,.22f);
    Label(FString::Printf(TEXT("Threat %d"),Run.Threat()),313,41,17,Run.Threat()?Gold:Muted,.5f,77);
    for(int I=0;I<8;++I)
        Rect(278+I*9,74,6,9,I<Run.Threat()?(I>=5?Red:Gold):0x4B4963);
}

template<class R,class L,class T>
void Readout(const AVMPilot& P,const FVMRun& Run,float W,bool AtBase,const FPlates& Surface,const R& Rect,const L& Line,const T& Label)
{
    using namespace VM;
    const float A=W-253;
    Surface.Plate(A,27,228,73,Gold,10,true);
    if(AtBase) Label(TEXT("Mission launch ahead"),A+114,34,21,Paper,.5f,206);
    else
    {
        const int Time=Run.PriorSeconds+Run.Elapsed;
        // Clock hands and the diamond salvage token can be recognized at a glance.
        for(int I=0;I<12;++I)
        {
            const float T0=I*UE_PI/6.f,T1=(I+1)*UE_PI/6.f;
            Line(A+20+10*FMath::Cos(T0),51+10*FMath::Sin(T0),A+20+10*FMath::Cos(T1),51+10*FMath::Sin(T1),Ice,2);
        }
        Line(A+20,45,A+20,51,Ice,2);Line(A+20,51,A+25,53,Ice,2);
        Label(FString::Printf(TEXT("%02d:%02d"),Time/60,Time%60),A+36,37,22,Paper,0,69);
        Rect(A+109,37,1,26,Muted,.26f);
        for(int Side:{-1,1})
        {
            Line(A+127,40,A+127+Side*8,49,Gold,2.5f);
            Line(A+127+Side*8,49,A+127,58,Gold,2.5f);
        }
        Line(A+127,46,A+127,52,Gold,3);
        Label(FString::FromInt(P.Kit.Money),A+143,31,22,Gold,0,74);
        Label(TEXT("Salvage"),A+143,53,14,Muted,0,74);
    }
    auto Hint=[&](float X,const FString& Input,const TCHAR* Caption,float Width,float Space)
    {
        Key(Input,X,71,Width,Paper,Rect,Label);
        Label(Caption,X+Width+5,72,15,Muted,0,Space);
    };
    Hint(A+9,P.Button(AtBase?UseKey:MapKey),AtBase?TEXT("Use"):TEXT("Map"),30,31);
    Hint(A+79,P.Button(AtBase?MapKey:PackKey),AtBase?TEXT("Map"):TEXT("Bag"),30,31);
    Hint(A+149,P.PadActive?TEXT("Menu"):TEXT("P"),P.PadActive?TEXT("Pause"):TEXT("Menu"),P.PadActive?37:24,P.PadActive?31:43);
}
}
