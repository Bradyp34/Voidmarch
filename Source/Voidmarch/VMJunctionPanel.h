#pragma once
#include "VMChoiceUI.h"
#include "VMJunction.h"
#include "VMJunctionLayout.h"
#include <initializer_list>

namespace VMJunctionPanel
{
constexpr uint32 Shield=0x6CE6CC, Storm=0xFF9173, Wire=VM::Gold;
inline uint32 Tint(int Mode){return Mode==1?Shield:Mode==2?Storm:Wire;}
inline const TCHAR* Name(int Mode){return Mode==1?TEXT("Shelter"):Mode==2?TEXT("Overload"):TEXT("Power junction");}

// Both illustrations show the same patch of ground. The dome and the blast
// ring contrast the space the pilot needs to occupy or vacate.
template<class TRect,class TLine>
void Scene(bool Hot,float X,float Y,float Time,TRect& Rect,TLine& Line)
{
    const uint32 Beam=Hot?Storm:Shield;
    const uint32 Edge=Hot?0xC65D55:0x2B8A92, Back=Hot?0x361D38:0x162842;
    const uint32 Dark=VMChoiceUI::Deep;
    const float Pulse=.5f+.5f*FMath::Sin(Time*2);
    auto Box=[&](float A,float B,float W,float H,uint32 Color,float Alpha=1.f)
    {
        Rect(X+A,Y+B,W,H,Color,Alpha);
    };
    auto Pen=[&](float A,float B,float C,float D,uint32 Color,float Weight=2.f){
        Line(X+A,Y+B,X+C,Y+D,Color,Weight);
    };
    auto Path=[&](std::initializer_list<int> Points,uint32 Color,float Weight){
        const int* V=Points.begin();
        for(int I=2;I<int(Points.size());I+=2) Pen(V[I-2],V[I-1],V[I],V[I+1],Color,Weight);
    };
    auto Arc=[&](float A,float B,float W,float H,uint32 Color,float Weight,bool Half=false)
    {
        float LastX=A+W,LastY=B;
        for(int I=1;I<=(Half?32:64);++I)
        {
            const float Angle=I*.09817477f;
            const float U=A+FMath::Cos(Angle)*W,V=B-FMath::Sin(Angle)*H;
            Pen(LastX,LastY,U,V,Color,Weight);
            LastX=U; LastY=V;
        }
    };
    Box(-299,0,598,210,Back);
    for(int I=0;I<22;++I) Box(-299,6*I,598,6.1f,Edge,.018f*I);
    for(int I=-8;I<=8;++I) Box(34*I,0,1,210,VM::Paper,.048f);
    for(int I=1;I<=5;++I) Box(-299,I*34,598,1,VM::Paper,.048f);
    // Broken pylons, distant treeline and a foothold for the pilot.
    for(int Side:{-1,1})
    {
        for(int I=0;I<15;++I)
        {
            const int A=Side*(16+I*19),H=10+(I*23+(Side+1)*8)%47;
            Pen(A-10,132,A,132-H,Back,14);
            Pen(A+10,132,A,132-H,Back,14);
            Pen(A,131-H,A+Side*8,105-H,Back,3);
        }
        const float A=Side*247;
        Pen(A,52,A,139,Dark,15);
        for(int I=0;I<3;++I) Pen(A-17,56+I*9,A+17,56+I*9,Dark,4);
        Pen(A,54,A-29*Side,80,Dark,3);
        Pen(A-29*Side,80,A-63*Side,91,Dark,3);
        Pen(A-16*Side,56,A-18*Side,50,Beam,3);
        Pen(A+17*Side,56,Side*297,69,Dark,3);
        for(int I=0;I<7;++I)
        {
            const int B=Side*(113+I*24);
            const float C=24+(I*17)%84+6*FMath::Sin(Time+I);
            Box(B,C,3,3,Beam,.72f);
        }
    }
    Box(-299,132,598,78,Dark);
    for(int I=-4;I<=4;++I) Pen(42*I,133,73*I,208,Back,1);
    for(int I=0;I<5;++I) Box(-299,137+I*I*4,598,1,Back);
    Box(-299,132,598,2,Edge);

    if(!Hot)
    {
        // A cutaway shield with a thin inner shell and radial floor marks.
        for(int I=0;I<112;++I)
        {
            const float Half=127*FMath::Sqrt(1-FMath::Square(I/112.f));
            Box(-Half,158-I,2*Half,1.3f,Beam,.07f+.17f*I/112.f);
        }
        Arc(0,158,126,27,Edge,4);
        Arc(0,158,126,112,Beam,5,true);
        Arc(0,158,98,112,Beam,1.6f,true);
        Arc(0,158,45,112,Beam,1.6f,true);
        Arc(0,158,126,27,Beam,2);
        Arc(0,158,86,17,Beam,2);
        for(int I:{-1,1})
        {
            Pen(I*27,64,I*43,28,VM::Paper,3);
            Pen(I*49,44,I*58,36,VM::Paper,2);
            Pen(I*84,66,I*116,35,Beam,4);
            Pen(I*114,71,I*175,55,Beam,2);
        }
        Box(-125,79+Pulse*54,250,2,Beam,.44f);
        Path({0,84,24,93,21,113,15,126,0,137,-15,126,-21,113,-24,93,0,84},Dark,12);
        Path({0,84,24,93,21,113,15,126,0,137,-15,126,-21,113,-24,93,0,84},VM::Paper,5);
        Pen(0,99,0,119,VM::Paper,5);
        Pen(-10,109,10,109,VM::Paper,5);
    }
    else
    {
        // Repeating strike with a separate expanding warning ring.
        Arc(0,155,133,33,Beam,4);
        Arc(0,155,90+38*Pulse,21+9*Pulse,Edge,3);
        Arc(0,155,58,14,VM::Gold,3);
        for(int Side:{-1,1})
        {
            Pen(Side*43,126,Side*93,78,Beam,4);
            Pen(Side*46,136,Side*113,107,Beam,2);
            Pen(Side*26,137,Side*36,116,VM::Gold,5);
            Pen(Side*63,120,Side*73,120,VM::Gold,3);
        }
        Path({-12,67,-82,33,-109,53,-148,19},Beam,3);
        Path({32,84,85,50,82,34,115,17},Beam,3);
        Path({13,18,-31,81,17,78,-16,130,0,150},Edge,21);
        Path({13,18,-31,81,17,78,-16,130,0,150},Beam,13);
        Path({13,18,-31,81,17,78,-16,130,0,150},VM::Paper,4);
        Box(-16,149,32,6,VM::Gold);
    }
    const float A=Hot?180:74;
    Box(A-9,109,18,17,Dark);
    Box(A-9,108,18,3,Beam);
    Box(A-6,114,16,4,VM::Paper);
    Pen(A,126,A-4,145,Dark,18);
    Pen(A-5,128,A+8,137,Beam,5);
    Pen(A-4,141,A-15,161,Beam,6);
    Pen(A-4,141,A+7,160,Beam,6);
    Pen(A+8,137,A+22,128,VM::Paper,4);
    Pen(A+11,126,A+32,126,Dark,8);
    Pen(A+11,123,A+36,123,Beam,3);
    for(int Side:{-1,1})
    {
        Pen(Side*281,14,Side*263,14,Beam);
        Pen(Side*281,14,Side*281,29,Beam);
        Pen(Side*281,195,Side*263,195,Beam);
        Pen(Side*281,195,Side*281,180,Beam);
    }
}

template<class TRect,class TLine,class TLabel,class TMark>
void Draw(const AVMPilot& P,float Width,float Height,float Time,TRect& Rect,TLine& Line,TLabel& Label,TMark& Mark)
{
    using namespace VM;
    const auto& R=P.State->Run;
    const bool Set=R.Junction!=0;
    const auto Votes=VMJunction::CountVotes(*P.State);
    const int MyVote=VMJunction::Choice(P);
    const bool Party=Votes.Crew>1;
    const bool Live=R.Stage==Fight && Party;
    const bool CanChoose=!Set;
    const int Selected=Set?R.Junction-1:P.Selected;
    const float X=(Width-1440)*.5f,Y=(Height-810)*.5f;
    auto Box=[&](float A,float B,float W,float H,uint32 Color,float Alpha=1.f)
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
    UI.Header(TEXT("EARTH    POWER JUNCTION"),
        Set?TEXT("Charge routed"):Party?TEXT("Vote on a circuit"):TEXT("Route the charge"),
        Set?TEXT("The circuit is locked in for the next boss."):Party?
        TEXT("You can change your vote. Without a majority the boss fight stays unchanged."):
        TEXT("Choose a circuit for the next boss. You cannot undo it."),X+52,Y);
    if(Party && !Set)
    {
        Text(TEXT("SQUAD VOTE"),1386,27,17,Ice,1,455);
        Text(FString::Printf(TEXT("%d of %d votes needed"),Votes.Needed(),Votes.Crew),1386,51,25,Paper,1,455);
    }
    else Text(Set?TEXT("POWER LINKED"):TEXT("SOLO"),1386,33,19,Ice,1,455);
    Text(Live?TEXT("Combat continues while this screen is open"):
        CanChoose?(P.PadActive?TEXT("Choose with the D-pad."):TEXT("Press 1 or 2, or click a circuit.")):TEXT("First boss on Earth"),
        1386,110,19,Live?Red:Muted,1,466);
    for(int I=0;I<2;++I)
    {
        const auto& C=VMJunctionLayout::Cards[I];
        const float L=C.X,T=C.Y;
        const bool Hot=I==1,On=Selected==I;
        const uint32 Accent=Tint(I+1);
        UI.Frame(X+L,Y+T,C.W,C.H,Accent,On);
        if(CanChoose && !P.PadActive) UI.Cap(FString::FromInt(I+1),X+L+27,Y+T+20,33,Accent,On);
        else UI.Spark(X+L+42,Y+T+35,12,Accent);
        Text(Name(I+1),L+74,T+12,35,Paper,0,260);
        if(Party && !Set)
        {
            const int Count=Hot?Votes.Storm:Votes.Shield;
            Text(MyVote==I+1?TEXT("YOUR VOTE"):On?TEXT("SELECTED"):TEXT(""),L+C.W-167,T+25,16,Accent,1,120);
            for(int J=0;J<Votes.Crew;++J)
                UI.Tile(X+L+C.W-28-(Votes.Crew-J)*30,Y+T+28,23,13,J<Count?Accent:VMChoiceUI::Edge,5);
        }
        else
        {
            if(On) UI.Tile(X+L+C.W-159,Y+T+19,132,31,Accent,7);
            Text(Set?(On?TEXT("ROUTED"):TEXT("OFFLINE")):On?TEXT("SELECTED"):TEXT("AVAILABLE"),L+C.W-93,T+24,17,On?Ink:Muted,.5f,112);
        }
        Scene(Hot,X+L+C.W*.5f,Y+T+68,On && P.Shake>0?Time:0,Rect,Line);
        Text(Hot?TEXT("Dodge repeated strikes"):TEXT("Take half damage"),L+28,T+292,30,Accent,0,436);
        const uint32 Cost=Hot?Storm:Shield;
        UI.Tile(X+L+C.W-174,Y+T+298,147,32,Cost,7,.14f);
        Text(Hot?TEXT("HIGH RISK"):TEXT("DEFENSE"),L+C.W-101,T+303,17,Cost,.5f,124);
        Text(Hot?TEXT("Get everyone out of the red ring in 2.6 seconds."):TEXT("Fight inside the shield when the boss arrives."),L+29,T+337,21,Paper,0,593);
        Text(Hot?TEXT("A clean dodge stuns enemies caught inside."):TEXT("It has a 4.8 m radius and lasts 18 seconds."),L+29,T+367,21,Paper,0,593);
        UI.Tile(X+L+26,Y+T+411,C.W-52,84,VMChoiceUI::Deep,10,.92f);
        UI.Spark(X+L+49,Y+T+435,8,Gold);
        Text(TEXT("BOSS CACHE"),L+69,T+424,17,Gold,0,230);
        Text(TEXT("Pick one of three"),L+C.W-44,T+424,17,Muted,1,260);
        Text(Hot?TEXT("One reward becomes gear with 2 extra levels."):TEXT("Standard boss rewards."),L+45,T+453,21,Paper,0,557);
        if(Set && !On) Box(L,T,C.W,C.H,Ink,.54f);
    }
    const auto& Exit=VMJunctionLayout::Back;
    const auto& Accept=VMJunctionLayout::Accept;
    UI.Button(P.PadActive?TEXT("B"):TEXT("ESC"),TEXT("Back"),X+Exit.X,Y+Exit.Y,Exit.W,Exit.H,Ice,false);
    if(Party && !Set)
    {
        for(int J=0;J<3;++J)
        {
            const int Value=J==0?Votes.Shield:J==1?Votes.Storm:Votes.Crew-Votes.Shield-Votes.Storm;
            const float Mid=423+J*194;
            Text(J==0?TEXT("SHELTER"):J==1?TEXT("OVERLOAD"):TEXT("UNDECIDED"),Mid,709,16,J==0?Shield:J==1?Storm:Muted,.5f,179);
            Text(FString::FromInt(Value),Mid,731,24,Paper,.5f,179);
        }
    }
    else Text(Set?TEXT("Meet at the exit gate when the room is clear."):TEXT("Leave the junction untouched for the standard fight."),618,724,19,Muted,.5f,645);
    const FString Action=CanChoose?FString(Party?(MyVote==Selected+1?TEXT("Keep "):TEXT("Vote for ")):TEXT("Confirm "))+Name(Selected+1):FString(TEXT("Return"));
    UI.Button(P.PadActive?TEXT("A"):TEXT("ENTER"),Action,X+Accept.X,Y+Accept.Y,Accept.W,Accept.H,CanChoose?Tint(Selected+1):Gold,true);
}

// In the single-route view the two unused path slots leave room below the
// locked difficulty. Preserve the existing hazard, payout and cache forecast.
template<class TRect,class TLabel>
void Forecast(const AVMState& S,float Width,float Height,TRect& Rect,TLabel& Label)
{
    const auto& R=S.Run;
    if(!VMJunction::Site(R)) return;
    const float X=(Width-1440)*.5f+339,Y=(Height-810)*.5f+503;
    const uint32 Accent=Tint(R.Junction);
    const bool Safe=R.Junction==VMJunction::Shelter,Hot=R.Junction==VMJunction::Overload;
    Rect(X,Y,480,81,VM::Ink,.93f);
    Rect(X,Y,4,81,Accent);
    if(!Safe && !Hot)
    {
        const auto Votes=VMJunction::CountVotes(S);
        if(Votes.Crew>1)
        {
            Label(FString::Printf(TEXT("Shelter  %d       Overload  %d       %d votes to lock"),
                Votes.Shield,Votes.Storm,Votes.Needed()),X+18,Y+11,18,Accent,0,451);
            Label(TEXT("Travel now for the standard fight or return to vote."),X+18,Y+42,19,VM::Paper,0,450);
            return;
        }
    }
    Label(Safe?TEXT("SHELTER ACTIVE FOR 18 SECONDS"):Hot?TEXT("OVERLOAD ADDS LIGHTNING"):TEXT("STANDARD BOSS FIGHT"),
        X+18,Y+11,18,Accent,0,451);
    Label(Safe?TEXT("Take half damage inside the field. Normal cache."):
        Hot?TEXT("Lightning strikes. One gear choice gains 2 levels."):
        TEXT("Back out to route power before you travel."),X+18,Y+42,19,VM::Paper,0,450);
}

template<class TRect,class TLabel>
void Battle(const AVMPilot& P,float X,float Y,TRect& Rect,TLabel& Label)
{
    const auto& R=P.State->Run;
    const bool Safe=R.Junction==VMJunction::Shelter;
    const bool Waiting=R.GridTime<0;
    const bool Protected=Safe && VMJunction::Protected(P);
    const bool Warning=!Safe && !Waiting && R.GridTime<=VMJunction::Warning;
    const bool Exposed=Warning && VMJunction::Danger(P);
    if((Safe && R.GridTime==0) || (Waiting && P.State->Foes.ContainsByPredicate(
        [](const FVMFoe& F){return F.Boss && F.HP<=0;}))) return;
    if(!Safe)
    {
        if(Warning)
        {
            Rect(X,Y,180,5,VM::Ink,.8f);
            Rect(X,Y,180*FMath::Clamp(R.GridTime/VMJunction::Warning,0.f,1.f),5,Exposed?VM::Red:Storm);
        }
        return;
    }
    const uint32 Accent=Protected?VM::Mint:Shield;
    const TCHAR* Advice=Waiting?TEXT("A shield activates when the boss arrives."):
        Protected?TEXT("Shielded. Take 50% less damage."):TEXT("Enter the teal field for 50% less damage");
    Rect(X,Y,365,66,VM::Ink,.92f);
    Rect(X,Y,4,66,Accent);
    Label(TEXT("SHELTER"),X+14,Y+5,18,Accent,0,222);
    Label(Advice,X+14,Y+31,17,VM::Paper,0,338);
    if(Waiting) return;
    Label(FString::Printf(TEXT("%.1f s"),R.GridTime),X+350,Y+5,18,Accent,1,98);
    Rect(X+14,Y+57,336,3,0x2D4555);
    Rect(X+14,Y+57,336*FMath::Clamp(R.GridTime/VMJunction::Duration,0.f,1.f),3,Accent);
}
}
