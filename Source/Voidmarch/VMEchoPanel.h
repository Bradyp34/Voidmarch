#pragma once
#include "VMGame.h"
#include "VMEcho.h"
#include "VMEchoLayout.h"
#include <initializer_list>

namespace VMEchoPanel
{
inline FString Trigger(int Id)
{
    constexpr const TCHAR* When[]={TEXT("When you dash"),TEXT("When you shoot an enemy in the eye"),
        TEXT("When you land a melee hit"),TEXT("When you reload an empty gun"),
        TEXT("When you use a grenade or spell"),TEXT("When you use your active ability")};
    static_assert(UE_ARRAY_COUNT(When)*3==VMEchoPower::Count);
    return FString::Printf(TEXT("%s    /    %.1f s cooldown"),When[Id/3],VMEchoPower::Cooldown(Id));
}

inline FString ClockRule(const VMEcho::FInstructions& List,const FVMKit& K)
{
    using namespace VMEchoPower;
    switch(List.Steps[0].Action)
    {
    case Dash: return TEXT("The timer starts when you dash.");
    case Weak: return TEXT("The first eye shot starts the timer and counts.");
    case Melee: return TEXT("The first melee hit starts the timer and counts.");
    case Empty: return TEXT("The timer starts when the reload finishes.");
    case Ordnance: return VM::IsGrenade(K.Power)?
        TEXT("The timer starts on the throw. No grenade hit needed."):
        TEXT("The timer starts when you cast. No spell hit needed.");
    default: return TEXT("The timer starts when you use your ability.");
    }
}

inline int Total(int Mask)
{
    int N=0;
    for(int I=0;I<VMEchoPower::Count;++I) if(Mask&(1<<I)) ++N;
    return N;
}

// Single-stroke illustrations share a dial, with three possible marks per trigger.
// An unknown archive entry never draws its own art, color or family mark.
template<class TLine>
void Glyph(int Id,float X,float Y,float Scale,float Time,uint32 Tint,TLine& Line)
{
    using namespace VM;
    auto Pen=[&](float A,float B,float C,float D,uint32 Color,float Weight,float Alpha=1)
    {
        Line(X+Scale*A,Y+Scale*B,X+Scale*C,Y+Scale*D,Color,Scale*Weight,Alpha);
    };
    auto Path=[&](std::initializer_list<int> Points,uint32 Color,float Weight=4)
    {
        const int* V=Points.begin();
        for(int J=2;J<int(Points.size());J+=2)
            Pen(V[J-2],V[J-1],V[J],V[J+1],Color,Weight);
    };
    auto Arc=[&](float Radius,float Start,float Sweep,int Pieces,float Weight,float Alpha)
    {
        float A=Start;
        for(int I=1;I<=Pieces;++I)
        {
            const float B=Start+Sweep*I/Pieces;
            Pen(Radius*FMath::Cos(A),Radius*FMath::Sin(A),Radius*FMath::Cos(B),
                Radius*FMath::Sin(B),Tint,Weight,Alpha);
            A=B;
        }
    };
    const float Pulse=.5f+.5f*FMath::Sin(Time*2);
    Arc(51,0,2*PI,32,16,.065f);
    Arc(56,0,2*PI,40,1.5f,.58f);
    for(int I=0;I<3;++I)
    {
        const float Start=I*(2*PI/3)+Time*.13f;
        Arc(63,Start,1.48f,12,Id>=0 && Id%3==I?4:2,.75f);
    }
    for(int Sign:{-1,1})
    {
        Pen(71*Sign,0,133*Sign,0,Tint,1,.45f);
        Pen(78*Sign,-5,78*Sign,5,Paper,3);
        Pen(87*Sign,-3,87*Sign,3,Tint,2);
        for(int I=0;I<4;++I)
        {
            const float A=Sign*(92+I*19),B=Sign*(I%2?1:-1)*(30+(I*17)%27);
            const float S=I==0?4+Pulse*2:2;
            Pen(A-S,B,A+S,B,Tint,1.8f);
            Pen(A,B-S*1.5f,A,B+S*1.5f,Tint,2);
        }
    }
    switch(Id)
    {
    case 0: // Trailblaze
        Path({-36,17,-11,11,-24,0,5,3,-5,-17,35,-7,14,16,-1,24,-28,26},Tint);
        Path({-36,-13,-20,-13},Paper); Path({-8,15,16,4},Paper); break;
    case 1: // Ghost Step
        Path({-31,23,-21,-12,-12,-25,3,-29,17,-24,24,-8,22,20,10,13,-2,25,-10,17,-31,23},Tint);
        Path({-4,-12,-6,-2},Paper,5); Path({10,-13,8,-3},Paper,5);
        Path({-36,0,-26,0},Tint,3); break;
    case 2: // Clip Shift
        Path({-14,-27,15,-21,9,6,12,28,-16,25,-20,5,-14,-27},Tint);
        Path({-9,-15,-13,5,-10,16},Paper); Path({20,-10,30,0,20,10},Paper);
        Path({-35,-8,-24,-8},Tint,3); Path({-37,3,-27,3},Tint,3); break;
    case 3: // Pinpoint
        Arc(22,0,2*PI,24,4,1);
        for(int D:{-1,1}) {Pen(D*34,0,D*14,0,Paper,4);Pen(0,D*34,0,D*14,Paper,4);}
        Path({-4,0,4,0},Tint,8); break;
    case 4: // Cryo Relay
        for(int I=0;I<6;++I)
        {
            const float C=FMath::Cos(PI*I/3),S=FMath::Sin(PI*I/3);
            Pen(6*C,6*S,32*C,32*S,I%2?Tint:Paper,4);
            for(int D:{-1,1}) Pen(17*C,17*S,25*C+D*9*S,25*S-D*9*C,Tint,3);
        }
        break;
    case 5: // Clock Thief
        Arc(25,-2.45f,5.6f,30,4,1);
        Path({-12,-29,-19,-17,-5,-15},Tint);
        Path({0,-15,0,2,14,9},Paper); Path({-35,0,-17,0},Tint,3);
        Path({-28,11,-14,11},Tint,3); break;
    case 6: // Siphon Edge
        Path({-22,14,14,-22,32,-30,25,-10,-9,24},Tint);
        Path({-27,6,-5,28},Paper); Path({-16,17,-29,30},Paper);
        Path({-25,-18,-19,-29,-12,-18,-14,-12,-22,-12,-25,-18},Paper,3); break;
    case 7: // Glass Hammer
        Path({-29,-15,-13,-29,19,-1,4,15,-29,-15},Tint);
        Path({-6,5,-27,30},Paper,7); Path({2,-15,-10,-13,-7,0},Paper,3);
        Path({21,-11,32,-21},Paper); Path({17,-18,20,-30},Tint); Path({23,9,34,13},Tint); break;
    case 8: // Fault Line
        Path({-35,4,-18,-8,-6,-5,-10,-16,1,-31},Tint);
        Path({35,-4,18,8,6,5,10,16,-1,31},Tint);
        Path({14,-26,-5,2,6,-2,-14,26},Paper); break;
    case 9: // Redline
        Arc(29,2.48f,4.45f,24,5,.94f);
        Arc(20,2.48f,2.4f,12,3,.6f);
        Path({-6,7,24,-17,2,10,-6,7},Paper);
        Path({-16,22,16,22},Tint,4); break;
    case 10: // Black Magnet
        Path({-29,-21,-29,7,-21,21,-8,28,8,28,21,21,29,7,29,-21},Tint,8);
        Path({-15,-21,-15,6,-7,14,7,14,15,6,15,-21},Tint);
        for(int D:{-1,1}) Pen(12*D,-18,33*D,-18,Paper,7);
        Path({0,-33,0,2},Paper,3);Path({-7,-7,0,2,7,-7},Paper,3);break;
    case 11: // Split Second
        for(int D:{-1,1})
        {
            Pen(-22,27*D,22,27*D,Tint,5);
            Pen(-17,25*D,-3,4*D,Tint,4); Pen(17,25*D,3,4*D,Tint,4);
        }
        Path({-9,-16,9,-16,0,-6,-9,-16},Paper,3);
        Path({-8,19,0,12,8,19},Paper);break;
    case 12: // Thorn Cage
        for(int D:{-1,1})
        {
            Pen(D*13,-29,D*27,-3,Tint,4); Pen(D*27,-3,D*18,18,Tint,4);
            Pen(D*18,18,0,30,Tint,4); Pen(D*27,-3,D*33,-15,Tint,4);
            Pen(D*18,18,D*31,16,Tint,4);
        }
        Path({0,-21,-9,1,0,14,9,1,0,-21},Paper);break;
    case 13: // Static Field
        Path({0,-30,27,-20,23,8,15,20,0,31,-15,20,-23,8,-27,-20,0,-30},Tint);
        Path({6,-17,-8,1,6,-2,-4,16},Paper);break;
    case 14: // Backblast
        for(int D:{-1,1})
        {
            Pen(D*11,-18,D*23,0,Tint,5); Pen(D*23,0,D*11,18,Tint,5);
            Pen(D*25,-13,D*34,0,Paper,3); Pen(D*34,0,D*25,13,Paper,3);
        }
        Path({0,-33,-4,-5,4,5,0,33},Paper);break;
    case 15: // Aurora
        for(int I=-1;I<=1;++I)
        {
            const int B=I*13;
            Path({-31,B+10,-13,B-9,1,B+1,18,B-9,32,B-4},I==0?Paper:Tint,4);
        }
        break;
    case 16: // Flashover
        Path({0,-37,7,-8,34,0,7,8,0,37,-7,8,-34,0,-7,-8,0,-37},Paper);
        for(int D:{-1,1}) for(int S:{-1,1}) Pen(D*13,S*13,D*25,S*25,Tint,6);
        break;
    case 17: // Double Down
        for(int B:{-15,5}) Path({-25,B-8,0,B+9,25,B-8,25,B+2,0,B+20,-25,B+2,-25,B-8},B==5?Paper:Tint);
        break;
    default:
        Path({-15,-12,-12,-21,-3,-26,9,-25,16,-17,15,-6,0,6,0,11},Tint,6);
        Path({-4,23,4,23},Tint,8); break;
    }
}

// Split long effect sentences near the midpoint to preserve text size at high HUD scales.
template<class TLabel>
void Effect(const FString& Body,float X,float Y,float Span,TLabel& Label)
{
    int Split=0;
    if(Body.Len()>48)
    {
        for(int I=1;I<Body.Len()-1;++I)
        {
            if(Body[I]!=' ' || FChar::IsDigit(Body[I-1])) continue;
            if(Body[I-1]=='.' && I>=Body.Len()/3 && I<=Body.Len()*2/3){Split=I;break;}
            if(FMath::Abs(Body.Len()-2*I)<FMath::Abs(Body.Len()-2*Split)) Split=I;
        }
    }
    if(!Split) Label(Body,X,Y+14,21,VM::Paper,.5f,Span);
    else
    {
        Label(Body.Left(Split),X,Y,21,VM::Paper,.5f,Span);
        Label(Body.Mid(Split+1),X,Y+29,21,VM::Paper,.5f,Span);
    }
}

template<class TRect,class TLine,class TLabel,class TMark>
void Vault(const AVMPilot& P,float Width,float Height,float Time,TRect& Rect,TLine& Line,TLabel& Label,TMark& Mark)
{
    using namespace VM;
    const auto& R=P.State->Run;
    const auto& K=P.Kit;
    const int Active=Total(K.Echoes);
    const bool Pending=K.EchoTrial!=INDEX_NONE;
    const float X=(Width-1440)*.5f,Y=(Height-810)*.5f;
    auto Box=[&](float A,float B,float W,float H,uint32 Color,float Alpha=1)
    {
        Rect(X+A,Y+B,W,H,Color,Alpha);
    };
    auto Text=[&](const FString& S,float A,float B,float Size,uint32 Color=Paper,float Align=0,float Max=0)
    {
        Label(S,X+A,Y+B,Size,Color,Align,Max);
    };
    Rect(0,0,Width,Height,Ink,.92f);
    Mark(X+70,Y+38,.8f);
    Text(TEXT("V O I D M A R C H     /     ECHO VAULT"),103,27,17,Ice);
    Text(Pending?TEXT("Trial accepted"):TEXT("Choose a trial"),50,51,50);
    Text(TEXT("In the next fight, do these steps in order. Clear the room to get your reward."),54,113,21,Paper,0,812);
    Text(FString::Printf(TEXT("%d / 3   EQUIPPED"),Active),1386,33,18,Ice,1);
    for(int I=0;I<3;++I)
    {
        Box(1211+61*I,70,53,6,I<Active?Ice:0x38566B);
    }
    Text(Active<3?TEXT("New powers equip automatically."):TEXT("Slots full. Swap in Inventory at a gate."),1386,113,19,Muted,1,490);

    for(int I=0;I<2;++I)
    {
        const int Id=VMEcho::Offer(R,K,I);
        const auto& Card=VMEchoLayout::Cards[I];
        const float L=Card.X,T=Card.Y,Mid=L+Card.W*.5f;
        if(Id<0 || Id>=VMEchoPower::Count)
        {
            Box(L,T,Card.W,Card.H,0x102131);
            Glyph(INDEX_NONE,X+Mid,Y+T+178,1.3f,0,Muted,Line);
            Text(TEXT("No trial available"),Mid,T+293,30,Muted,.5f);
            continue;
        }
        const auto& Power=VMEchoPower::Info(Id);
        const bool Focus=Pending?Id==K.EchoTrial:I==P.Selected;
        const bool Seen=(P.Progress().SeenEchoes&(1<<Id))!=0;
        const bool Repeat=(K.EchoBank&(1<<Id))!=0;
        const uint32 Tint=Power.Color;
        const uint32 Accent=Focus?Tint:Muted;
        Box(L,T,Card.W,Card.H,0x0D1C2C);
        Box(L,T,Card.W,Card.H,Tint,Focus?.08f:.025f);
        Box(L,T,Card.W,Focus?5:2,Focus?Tint:0x415A70);
        Box(L,T+Card.H-2,Card.W,2,Focus?Tint:0x415A70);
        if(Focus)
        {
            Box(L,T,3,Card.H,Tint);
            Box(L+Card.W-3,T,3,Card.H,Tint);
        }
        Text(FString::Printf(TEXT("TRIAL   0%d"),I+1),L+30,T+21,18,Accent,0,220);
        Text(Focus?(Pending?TEXT("ACCEPTED"):TEXT("SELECTED")):(Pending?TEXT("NOT CHOSEN"):TEXT("AVAILABLE")),L+Card.W-26,T+20,17,Accent,1);
        if(Focus)
        {
            Line(X+L+Card.W-167,Y+T+30,X+L+Card.W-161,Y+T+36,Tint,3);
            Line(X+L+Card.W-161,Y+T+36,X+L+Card.W-151,Y+T+24,Tint,3);
        }

        const auto List=VMEcho::Instructions(R,Id);
        Text(FString::Printf(TEXT("Finish the steps in %d seconds"),List.Seconds),L+30,T+54,34,Paper,0,Card.W-60);
        Text(ClockRule(List,K),L+31,T+100,19,Gold,0,Card.W-62);
        for(int J=0;J<List.Count;++J)
        {
            const auto& Step=List.Steps[J];
            const float Row=T+134+J*52;
            Box(L+26,Row,Card.W-52,47,Ink,.78f);
            Box(L+36,Row+8,33,33,Tint,.17f);
            Text(FString::FromInt(J+1),L+52,Row+10,22,Tint,.5f);
            Text(Step.Text(K),L+84,Row+9,23,Paper,0,Card.W-235);
            Box(L+Card.W-137,Row+8,100,32,0x294155);
            Text(Step.Key(P),L+Card.W-87,Row+11,19,Paper,.5f,92);
        }
        for(int J=0;J<List.Count;++J)
        {
            if(List.Steps[J].Hits<2) continue;
            const bool Swing=List.Steps[J].Action==VMEchoPower::Melee;
            Text(Swing?TEXT("Same or different enemies. One hit per swing. No kills needed."):
                TEXT("Same or different enemies. One hit per shot. No kills needed."),L+32,T+135+List.Count*52,19,Muted,0,Card.W-64);
            break;
        }
        if(List.Count<3)
            Text(TEXT("Misses and extra moves don't reset your progress."),L+32,T+163+List.Count*52,19,Muted,0,Card.W-64);
        Box(L+26,T+322,Card.W-52,1,Tint,.54f);
        Text(Repeat?TEXT("REWARD    /    +2 INSIGHT"):Seen?TEXT("REWARD    /    ECHO"):TEXT("REWARD    /    NEW ECHO"),L+31,T+341,16,Mint,0,320);
        Text(Power.Name,L+30,T+365,30,Paper,0,365);
        Glyph(Id,X+L+Card.W-119,Y+T+382,.55f,Focus && P.Shake>0?Time:0,Tint,Line);
        if(Repeat)
        {
            Text(TEXT("You already own this Echo."),L+31,T+423,20,Muted,0,540);
            Text(TEXT("Earn 2 insight to spend on your upgrade trees."),L+31,T+458,20,Paper,0,Card.W-62);
        }
        else
        {
            Text(Trigger(Id),L+31,T+416,18,Tint,0,Card.W-62);
            Effect(Power.Effect,X+Mid,Y+T+448,Card.W-66,Label);
        }
        if(Pending && !Focus) Box(L,T,Card.W,Card.H,Ink,.5f);
    }

    const auto& Exit=VMEchoLayout::Back;
    const auto& Confirm=VMEchoLayout::Accept;
    Box(Exit.X,Exit.Y,Exit.W,Exit.H,0x213B50);
    Text(P.PadActive?TEXT("B     Back"):TEXT("RMB     Back"),Exit.X+Exit.W*.5f,Exit.Y+16,21,Paper,.5f,Exit.W-22);
    if(Pending) Text(TEXT("Time ran out? Start again at step 1 in the same room."),615,724,20,Muted,.5f,660);
    else
    {
        Text(P.PadActive?TEXT("Choose with the D-pad."):TEXT("Choose with 1 or 2, or click a card."),615,711,18,Muted,.5f,640);
        Text(TEXT("Out of time? Start again at step 1 in the same room."),615,737,19,Paper,.5f,640);
    }
    Box(Confirm.X,Confirm.Y,Confirm.W,Confirm.H,0x153E50);
    Box(Confirm.X,Confirm.Y,5,Confirm.H,Ice);
    Text(FString(P.PadActive?TEXT("A     "):TEXT("ENTER     "))+(Pending?TEXT("Return to gate"):TEXT("Accept trial")),
        Confirm.X+Confirm.W*.5f,Confirm.Y+15,24,Ice,.5f,Confirm.W-36);
}

template<class TRect,class TLine,class TLabel>
void Details(const AVMPilot& P,float Width,int Id,bool IsArchive,TRect& Rect,TLine& Line,TLabel& Label)
{
    using namespace VM;
    const auto& R=P.State->Run;
    const auto& K=P.Kit;
    const int Mask=IsArchive?P.Progress().SeenEchoes:K.EchoBank;
    const int Active=Total(K.Echoes);
    const bool Known=Id>=0 && Id<VMEchoPower::Count && (Mask&(1<<Id))!=0;
    const bool Live=Known && (K.Echoes&(1<<Id))!=0;
    const bool AtGate=R.Stage==Gate;
    const float Left=Width-689,Mid=Left+310;
    const auto List=VMEcho::Instructions(R,IsArchive?INDEX_NONE:K.EchoTrial);
    const bool Tracking=List.Count && R.Stage==Fight;
    const auto* Power=Known?&VMEchoPower::Info(Id):Tracking?&VMEchoPower::Info(K.EchoTrial):nullptr;
    const uint32 Tint=Power?Power->Color:Muted;
    Rect(Left,53,620,655,Ink,.97f);
    Rect(Left,53,620,3,Tint);
    Label(IsArchive?TEXT("ECHO ARCHIVE"):Tracking && !Known?TEXT("TRIAL REWARD"):TEXT("THIS EXPEDITION"),Left+30,78,17,Ice);
    Label(FString::Printf(TEXT("%02d / %02d    %s"),Total(Mask),VMEchoPower::Count,
        IsArchive?TEXT("DISCOVERED"):TEXT("EARNED")),Left+590,78,17,Paper,1,300);
    Glyph(Known?Id:Tracking?K.EchoTrial:INDEX_NONE,Mid,185,1.15f,0,Tint,Line);
    if(Power)
    {
        Label(Power->Name,Mid,270,34,Paper,.5f,555);
        Label(Trigger(Known?Id:K.EchoTrial),Mid,319,20,Tint,.5f,555);
        Effect(Power->Effect,Mid,358,556,Label);
    }
    else if(IsArchive)
    {
        Label(TEXT("Undiscovered echo"),Mid,270,34,Paper,.5f,555);
        Label(TEXT("Earn this power during an expedition"),Mid,335,21,Muted,.5f,555);
        Label(TEXT("to reveal its name and effect here."),Mid,366,21,Muted,.5f,555);
    }
    else
    {
        Label(TEXT("No echoes yet"),Mid,270,34,Paper,.5f,555);
        Label(TEXT("Find an Echo vault near the exit of rooms 1, 4 and 7."),Mid,326,20,Gold,.5f,555);
        Label(TEXT("Choose a trial and complete it in the next room."),Mid,361,20,Paper,.5f,555);
        Label(TEXT("Its power lasts for the rest of the expedition."),Mid,390,20,Paper,.5f,555);
    }
    Line(Left+30,433,Left+590,433,Muted,1,.5f);
    if(IsArchive)
    {
        Label(TEXT("DISCOVERIES BY TRIGGER"),Left+30,451,17,Ice);
        for(int Group=0;Group<6;++Group)
        {
            const float X=Left+30+190*(Group%3),Y=489+62*(Group/3);
            const bool Highlight=Known && Id/3==Group;
            Label(VMEchoPower::Info(Group*3).Trigger,X,Y,18,Highlight?Tint:Paper,0,166);
            for(int J=0;J<3;++J)
            {
                const int Key=3*Group+J;
                const bool Seen=(Mask&(1<<Key))!=0;
                Rect(X+56*J,Y+32,50,6,Seen?VMEchoPower::Info(Key).Color:0x2C4256);
                if(Known && Id==Key) Rect(X+56*J,Y+41,50,2,Paper);
            }
        }
        Label(TEXT("Visit the Echo vault by the exit of rooms 1, 4 and 7."),Left+30,618,19,Gold,0,560);
        Label(TEXT("Discoveries stay here. Powers reset each expedition."),Left+30,652,19,Muted,0,560);
        return;
    }

    // Keep all steps visible here even after the first Echo is earned.
    // At a gate, leave these rows available for equipping and swapping.
    if(Tracking)
    {
        const int At=List.Current(K.EchoProgress);
        const bool Done=At==List.Count;
        Label(FString(TEXT("TRIAL    /    "))+VMEchoPower::Info(K.EchoTrial).Name,Left+30,451,18,Ice,0,365);
        const FString Clock=Done?FString(TEXT("COMPLETE")):K.EchoProgress?
            FString::Printf(TEXT("%d s left"),K.EchoSeconds):FString::Printf(TEXT("%d s total"),List.Seconds);
        Label(Clock,Left+590,451,18,Done?Mint:K.EchoProgress?Gold:Muted,1,165);
        for(int I=0;I<List.Count;++I)
        {
            const auto& Step=List.Steps[I];
            const float Top=487+42*I;
            const uint32 Color=I<At?Mint:I==At?Paper:Muted;
            Rect(Left+30,Top,560,37,I==At?0x19374C:0x102131);
            Rect(Left+30,Top,4,37,I<At?Mint:I==At?Ice:Muted);
            Label(FString::FromInt(I+1),Left+52,Top+6,17,Color,.5f);
            Label(I==At?Step.NextMove(K):Step.Text(K),Left+78,Top+6,18,Color,0,375);
            Label(I<At?FString(TEXT("Done")):Step.Key(P),Left+575,Top+6,17,Color,1,109);
        }
        const FString Tip=Done?FString(TEXT("Clear the room to claim your reward.")):
            !R.WaveBand || R.Countdown>0?FString(TEXT("Wait for combat before starting step 1.")):
            K.EchoProgress?FString(TEXT("Keep going. Misses don't erase your progress.")):ClockRule(List,K);
        Label(Tip,Left+30,627,18,Done?Mint:Paper,0,560);
        if(!Done) Label(TEXT("Out of time? Repeat step 1 before the room ends."),Left+30,657,17,Muted,0,560);
        return;
    }

    Label(FString::Printf(TEXT("EQUIPPED    %d / 3"),Active),Left+30,451,17,Ice);
    Label(AtGate?TEXT("Free swaps at this gate"):TEXT("Swap at an exit gate"),Left+590,451,17,Muted,1);
    int Key=0;
    for(int Slot=0;Slot<3;++Slot)
    {
        while(Key<VMEchoPower::Count && !(K.Echoes&(1<<Key))) ++Key;
        const auto* Equipped=Key<VMEchoPower::Count?&VMEchoPower::Info(Key):nullptr;
        const float Top=487+42*Slot;
        Rect(Left+30,Top,560,37,Key==Id && Equipped?0x19374C:0x102131);
        Rect(Left+30,Top,4,37,Equipped?Equipped->Color:0x38566B);
        Label(FString::FromInt(Slot+1),Left+52,Top+6,17,Muted,.5f);
        Label(Equipped?Equipped->Name:TEXT("Empty slot"),Left+82,Top+5,19,Equipped?Paper:Muted,0,293);
        if(Equipped) Label(Equipped->Trigger,Left+574,Top+6,17,Equipped->Color,1,176);
        ++Key;
    }
    const bool CanChange=Known && AtGate && (Live || Active<3);
    const auto& B=VMEchoLayout::Button(Width);
    Rect(B.X,B.Y,B.W,B.H,CanChange?0x153E50:0x102131);
    if(CanChange) Rect(B.X,B.Y,5,B.H,Ice);
    FString Action;
    if(!Known) Action=K.EchoTrial!=INDEX_NONE?VMEcho::Tracker(R,K):FString(TEXT("Clear a trial to earn your first echo."));
    else if(!AtGate) Action=Live?TEXT("Equipped until you swap at a gate"):TEXT("Visit a gate to equip this echo");
    else if(!Live && Active>=3) Action=TEXT("Unequip an echo to free a slot");
    else Action=FString(P.PadActive?TEXT("A     "):TEXT("ENTER     "))+(Live?TEXT("Unequip echo"):TEXT("Equip echo"));
    Label(Action,Mid,B.Y+14,21,CanChange?Ice:Muted,.5f,534);
}
}
