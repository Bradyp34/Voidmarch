#pragma once
#include "VMChoiceUI.h"
#include "VMGame.h"
#include "VMEcho.h"
#include "VMEchoLayout.h"
#include "VMGate.h"
#include <initializer_list>

namespace VMEchoPanel
{
inline const TCHAR* Trigger(int Id)
{
    constexpr const TCHAR* When[]={TEXT("When you dash"),TEXT("When you shoot an enemy in the eye"),
        TEXT("When you land a melee hit"),TEXT("When you reload an empty gun"),
        TEXT("When you use a grenade or spell"),TEXT("When you use your active ability")};
    static_assert(UE_ARRAY_COUNT(When)*3==VMEchoPower::Count);
    return When[Id/3];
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
    Arc(51,0,2*PI,44,1.5f,.55f);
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
    const VMChoiceUI::TPaint UI(Rect,Line,Label,P.Shake>0?Time:0.f);
    Rect(0,0,Width,Height,Ink,.965f);
    Mark(X+70,Y+36,.8f);
    const auto Ballot=VMGate::View(P);
    const bool Skipping=!Pending && P.Selected==2;
    const int Route=R.Path(FMath::Clamp(P.GatePick,0,2));
    const int Rank=Route<3?Route:R.Danger();
    const FString Banner=FString(Route>=3?TEXT("DIFFICULTY LOCKED     "):Ballot.Total>1?TEXT("YOUR VOTE     "):TEXT("YOUR ROUTE     "))+
        FString(Paths[Rank]).ToUpper();
    UI.Header(Banner,Pending?TEXT("Trial accepted"):TEXT("Pick a trial or skip"),
        TEXT("Complete your trial in the next fight and clear the room to earn its reward."),X+52,Y);
    if(Ballot.Total>1)
    {
        UI.Tile(X+914,Y+23,242,70,VMChoiceUI::Panel,10);
        Text(FString::Printf(TEXT("%d of %d ready"),Ballot.Ready,Ballot.Total),1035,29,19,Paper,.5f,220);
        const FString Status=Ballot.Seconds>0?FString::Printf(TEXT("Leaving in %d s"),Ballot.Seconds):
            FString::Printf(TEXT("Timer starts at %d ready"),Ballot.Needed);
        Text(Status,1035,56,19,Ballot.Seconds>0?(Ballot.Seconds<=3?Red:Gold):Muted,.5f,220);
    }
    Text(FString::Printf(TEXT("%d of 3 equipped"),Active),1386,31,23,Paper,1,260);
    int Current=0;
    for(int I=0;I<VMEchoPower::Count;++I)
        if(K.Echoes&(1<<I))
        {
            const uint32 Tone=VMEchoPower::Info(I).Color;
            UI.Tile(X+1204+Current*63,Y+72,56,8,Tone,3);
            ++Current;
        }
    for(int I=Active;I<3;++I) UI.Tile(X+1204+I*63,Y+72,56,8,VMChoiceUI::Edge,3);
    if(Ballot.Seconds>0 && !Pending)
        Text(TEXT("Ready up before departure to take a trial."),1386,110,19,Gold,1,478);
    else Text(Active<3?TEXT("New powers equip automatically."):TEXT("Slots full. Swap in Inventory at a gate."),1386,110,19,Muted,1,478);

    for(int I=0;I<2;++I)
    {
        const int Id=VMEcho::Offer(R,K,I);
        const auto& Card=VMEchoLayout::Cards[I];
        const float L=Card.X,T=Card.Y,Mid=L+Card.W*.5f;
        if(Id<0 || Id>=VMEchoPower::Count)
        {
            Box(L,T,Card.W,Card.H,VMChoiceUI::Panel);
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
        const float Left=X+L,Top=Y+T;
        UI.Frame(Left,Top,Card.W,Card.H,Tint,Focus);
        if(!P.PadActive && !Pending) UI.Cap(FString::FromInt(I+1),Left+25,Top+17,32,Tint,Focus);
        Text(Repeat?TEXT("OWNED ECHO"):Seen?TEXT("ECHO"):TEXT("NEW ECHO"),L+(!P.PadActive && !Pending?69:27),
            T+22,17,Accent,0,198);
        if(Focus)
        {
            UI.Tile(Left+Card.W-153,Top+17,128,30,Tint,7);
            Line(Left+Card.W-139,Top+32,Left+Card.W-134,Top+37,Ink,3);
            Line(Left+Card.W-134,Top+37,Left+Card.W-124,Top+26,Ink,3);
            Text(Pending?TEXT("ACCEPTED"):TEXT("SELECTED"),L+Card.W-77,T+22,16,Ink,.5f,85);
        }
        // A succession of soft bands frames the power without crossing the
        // text below. The crest itself stays still when motion is reduced.
        for(int J=0;J<8;++J)
        {
            const float Half=Card.W*.5f-23-J*27;
            Box(Mid-Half,T+84+J*3,Half*2,72-J*6,Tint,.019f);
        }
        UI.Sun(X+Mid,Top+119,88,Tint,Focus);
        for(int Side:{-1,1})
        {
            UI.Spark(X+Mid+Side*228,Top+119,10,Tint);
            UI.Spark(X+Mid+Side*253,Top+119,4,Muted);
        }

        // One sentence, with a natural break at the final clause. Leave
        // the timing attached to the action it describes.
        const FString Trial=VMEcho::Description(R,K,Id);
        int Split=Trial.Find(TEXT(" and "));
        if(Split==INDEX_NONE && Trial.Len()>45) Split=Trial.Find(TEXT(" of "));
        Glyph(Id,X+Mid,Y+T+119,1.17f,Focus && P.Shake>0?Time:0,Tint,Line);
        Text(Power.Name,Mid,T+210,35,Focus?Tint:Paper,.5f,Card.W-80);
        if(Split>0)
        {
            Text(Trial.Left(Split),Mid,T+267,25,Paper,.5f,Card.W-66);
            Text(Trial.Mid(Split+1),Mid,T+301,25,Paper,.5f,Card.W-66);
        }
        else Text(Trial,Mid,T+282,25,Paper,.5f,Card.W-66);

        UI.Tile(Left+23,Top+353,Card.W-46,Card.H-375,VMChoiceUI::Deep,9,.92f);
        const FString Pay=Repeat?TEXT("2 INSIGHT"):TEXT("REWARD");
        Text(Pay,L+43,T+366,17,Repeat?Mint:Gold,0,209);
        if(Repeat)
        {
            Text(TEXT("You already own this Echo."),Mid,T+404,21,Paper,.5f,Card.W-76);
            Text(TEXT("Spend Insight on your upgrade trees."),Mid,T+442,20,Muted,.5f,Card.W-76);
        }
        else
        {
            const float Right=Left+Card.W-43;
            const float CY=Top+376;
            for(int J=0;J<16;++J)
            {
                const float A=J*UE_TWO_PI/16,B=A+UE_TWO_PI/16;
                Line(Right-146+9*FMath::Cos(A),CY+9*FMath::Sin(A),Right-146+9*FMath::Cos(B),CY+9*FMath::Sin(B),Muted,1.6f);
            }
            Line(Right-146,CY-5,Right-146,CY,Muted,1.6f);
            Line(Right-146,CY,Right-142,CY+2,Muted,1.6f);
            Text(FString::Printf(TEXT("%.1f s cooldown"),VMEchoPower::Cooldown(Id)),L+Card.W-43,T+366,17,Muted,1,126);
            Text(Trigger(Id),Mid,T+395,20,Tint,.5f,Card.W-76);
            Effect(Power.Effect,X+Mid,Y+T+428,Card.W-86,Label);
        }
        if(Pending && !Focus) Box(L,T,Card.W,Card.H,Ink,.5f);
    }

    const auto& Exit=VMEchoLayout::Back;
    const auto& Confirm=VMEchoLayout::Accept;
    UI.Button(P.PadActive?TEXT("B"):TEXT("ESC"),TEXT("Back"),X+Exit.X,Y+Exit.Y,Exit.W,Exit.H,Ice,false);
    if(!Pending)
    {
        Text(P.PadActive?TEXT("Select with the D-pad."):TEXT("Choose with 1 or 2, or click a card."),474,710,18,Muted,.5f,378);
        Text(TEXT("Skipping costs nothing."),474,737,19,Paper,.5f,378);
        const auto& Skip=VMEchoLayout::Skip;
        if(P.PadActive)
        {
            UI.Tile(X+Skip.X,Y+Skip.Y,Skip.W,Skip.H,Skipping?Mint:VMChoiceUI::Well,10);
            Text(TEXT("Skip trial"),Skip.X+Skip.W*.5f,Skip.Y+16,24,Skipping?Ink:Paper,.5f,Skip.W-36);
        }
        else UI.Button(TEXT("3"),TEXT("Skip trial"),X+Skip.X,Y+Skip.Y,Skip.W,Skip.H,Mint,Skipping);
    }
    else Text(TEXT("You can retry until the fight ends."),615,724,19,Paper,.5f,650);
    const TCHAR* Action=Pending?TEXT("Return to gate"):Skipping?TEXT("Skip and ready up"):TEXT("Accept and ready up");
    UI.Button(P.PadActive?TEXT("A"):TEXT("ENTER"),Action,
        X+Confirm.X,Y+Confirm.Y,Confirm.W,Confirm.H,Skipping?Mint:Gold,true);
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
    const bool Tracking=!IsArchive && R.Stage==Fight && uint32(K.EchoTrial)<VMEchoPower::Count;
    const auto* Power=Known?&VMEchoPower::Info(Id):Tracking?&VMEchoPower::Info(K.EchoTrial):nullptr;
    const uint32 Tint=Power?Power->Color:Muted;
    const VMChoiceUI::TPaint UI(Rect,Line,Label,0.f);
    UI.Tile(Left,53,620,655,Ink,13,.97f);
    Rect(Left,53,605,3,Tint);
    UI.Sun(Mid,185,86,Tint,Known);
    Label(IsArchive?TEXT("ECHO ARCHIVE"):Tracking && !Known?TEXT("TRIAL REWARD"):TEXT("THIS EXPEDITION"),Left+30,78,17,Ice);
    Label(FString::Printf(TEXT("%d of %d %s"),Total(Mask),VMEchoPower::Count,
        IsArchive?TEXT("DISCOVERED"):TEXT("EARNED")),Left+590,78,17,Paper,1,300);
    Glyph(Known?Id:Tracking?K.EchoTrial:INDEX_NONE,Mid,185,1.15f,0,Tint,Line);
    if(Power)
    {
        Label(Power->Name,Mid,270,34,Paper,.5f,555);
        Label(Trigger(Known?Id:K.EchoTrial),Left+30,319,19,Tint,0,388);
        Label(FString::Printf(TEXT("%.1f s cooldown"),VMEchoPower::Cooldown(Known?Id:K.EchoTrial)),Left+590,319,18,Muted,1,158);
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
        Label(R.ShortVisit()?TEXT("Choose a trial at the gate after rooms 1 and 5."):TEXT("Choose a trial at the gate after rooms 1, 5 and 9."),Mid,326,20,Gold,.5f,555);
        Label(TEXT("Complete it in the next room to earn an Echo."),Mid,361,20,Paper,.5f,555);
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
        Label(TEXT("Choose a trial as you ready up after rooms 1 and 5."),Left+30,618,19,Gold,0,560);
        Label(TEXT("Discoveries stay here. Powers reset each expedition."),Left+30,652,19,Muted,0,560);
        return;
    }

    if(Tracking)
    {
        const bool Done=VMEcho::Complete(R,K);
        const auto& Trial=VMEchoPower::Info(K.EchoTrial);
        const uint32 Status=Done?Mint:Muted;
        Label(TEXT("CURRENT TRIAL"),Left+30,453,17,Ice);
        Rect(Left+30,492,560,63,VMChoiceUI::Panel);
        Rect(Left+30,492,4,63,Done?Mint:Trial.Color);
        Label(Trial.Name,Left+51,509,24,Paper,0,332);
        Label(VMEcho::Tracker(R,K),Left+571,509,23,Status,1,167);
        return;
    }

    Label(FString::Printf(TEXT("EQUIPPED    %d of 3"),Active),Left+30,451,17,Ice);
    Label(AtGate?TEXT("Free swaps at this gate"):TEXT("Swap at an exit gate"),Left+590,451,17,Muted,1);
    int Key=0;
    for(int Slot=0;Slot<3;++Slot)
    {
        while(Key<VMEchoPower::Count && !(K.Echoes&(1<<Key))) ++Key;
        const auto* Equipped=Key<VMEchoPower::Count?&VMEchoPower::Info(Key):nullptr;
        const float Top=487+42*Slot;
        Rect(Left+30,Top,560,37,Key==Id && Equipped?VMChoiceUI::Well:VMChoiceUI::Panel);
        Rect(Left+30,Top,4,37,Equipped?Equipped->Color:VMChoiceUI::Edge);
        Label(FString::FromInt(Slot+1),Left+52,Top+6,17,Muted,.5f);
        Label(Equipped?Equipped->Name:TEXT("Empty slot"),Left+82,Top+5,19,Equipped?Paper:Muted,0,293);
        if(Equipped) Label(Equipped->Trigger,Left+574,Top+6,17,Equipped->Color,1,176);
        ++Key;
    }
    const bool CanChange=Known && AtGate && (Live || Active<3);
    const auto& B=VMEchoLayout::Button(Width);
    if(CanChange)
    {
        UI.Button(P.PadActive?TEXT("A"):TEXT("ENTER"),Live?TEXT("Unequip echo"):TEXT("Equip echo"),
            B.X,B.Y,B.W,B.H,Tint,true);
        return;
    }
    UI.Tile(B.X,B.Y,B.W,B.H,VMChoiceUI::Panel);
    FString Action;
    if(!Known) Action=K.EchoTrial!=INDEX_NONE?TEXT("Trial accepted"):TEXT("Clear a trial to earn your first echo.");
    else if(!AtGate) Action=Live?TEXT("Equipped until you swap at a gate"):TEXT("Visit a gate to equip this echo");
    else if(!Live && Active>=3) Action=TEXT("Unequip an echo to free a slot");
    Label(Action,Mid,B.Y+14,21,Muted,.5f,534);
}
}
