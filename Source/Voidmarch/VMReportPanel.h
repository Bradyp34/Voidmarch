#pragma once
#include "VMGame.h"

namespace VMReportPanel
{
inline FString Number(int32 Value)
{
    return FText::AsNumber(Value).ToString();
}

struct FChannel
{
    const TCHAR* Name;
    int32 Damage;
    uint32 Color;
};

// Keep older checkpoints honest. Unknown damage is a separate bucket and
// cannot win the top contributor award.
struct FBreakdown
{
    FChannel Rows[7];
    int Count=6;
    int Total=0;
    explicit FBreakdown(const FVMKit& K)
        : Rows{{TEXT("Guns"),K.Output.Gun,VM::Ice},
               {TEXT("Melee"),K.Output.Melee,0xFFA67F},
               {TEXT("Grenades & spells"),K.Output.Ordnance,VM::Gold},
               {TEXT("Active ability"),K.Output.Active,VM::Mint},
               {TEXT("Gun traits"),K.Output.Trait,0xBFA1FF},
               {TEXT("Other effects"),K.Output.Effects,0xFF99C2},
               {TEXT("Earlier damage"),0,VM::Muted}}
    {
        for(int I=0;I<Count;++I)
        {
            Total+=Rows[I].Damage;
            for(int J=I;J>0 && Rows[J].Damage>Rows[J-1].Damage;--J) Swap(Rows[J],Rows[J-1]);
        }
        if(K.DamageDone>Total)
        {
            Rows[Count++].Damage=K.DamageDone-Total;
            Total=K.DamageDone;
        }
    }

    FString Percent(int32 Amount) const
    {
        const int Rounded=Total>0?FMath::RoundToInt(100.f*Amount/Total):0;
        return Amount && !Rounded?FString(TEXT("<1%")):FString::Printf(TEXT("%d%%"),Rounded);
    }
};

template<class TRect,class TLine,class TLabel>
void Damage(const FVMKit& K,const FBreakdown& Data,float L,float T,const TRect& Rect,const TLine& Line,const TLabel& Label)
{
    using namespace VM;
    Label(TEXT("YOUR DAMAGE    /    THIS PLANET"),L+24,T+19,18,Ice,0,350);
    Label(Number(Data.Total),L+611,T+10,32,Paper,1,221);
    Line(L+24,T+55,L+612,T+55,0x344A60,1);
    const float Step=231.f/Data.Count;
    for(int I=0;I<Data.Count;++I)
    {
        const auto& Row=Data.Rows[I];
        const float Y=T+59+(I+.5f)*Step;
        const uint32 Tone=Row.Damage?Paper:Muted;
        Label(Row.Name,L+24,Y-12,19,Tone,0,157);
        Rect(L+191,Y-5,241,10,0x253B50);
        if(Row.Damage>0)
            Rect(L+191,Y-5,FMath::Max(2.f,241.f*Row.Damage/Data.Total),10,Row.Color);
        Label(Number(Row.Damage),L+540,Y-12,19,Tone,1,98);
        Label(Data.Percent(Row.Damage),L+612,Y-12,19,Row.Damage?Row.Color:Muted,1,63);
    }
    Line(L+24,T+291,L+612,T+291,0x344A60,1);
    if(K.Output.Cores)
    {
        Label(FString::Printf(TEXT("%s gun traits    /    %s cores triggered"),*Number(K.Output.Activations),
            *Number(K.Output.Cores)),L+24,T+297,17,0xC6A9FF,0,289);
        Label(FString::Printf(TEXT("%s core damage in grenades & spells"),*Number(K.Output.CoreDamage)),
            L+24,T+319,16,VM::Gold,0,291);
    }
    else Label(FString::Printf(TEXT("Gun trait activations    %s"),*Number(K.Output.Activations)),L+24,T+305,18,0xC6A9FF,0,287);
    Label(FString::Printf(TEXT("%s eye hits    /    %s damage taken"),*Number(K.WeakHits),*Number(K.DamageTaken)),
        L+612,T+(K.Output.Parries || K.Output.Arts?297:305),17,Muted,1,290);
    if(K.Output.Parries || K.Output.Arts)
        Label(FString::Printf(TEXT("%s parries   /   %s arts   /   %s dmg"),*Number(K.Output.Parries),
            *Number(K.Output.Arts),*Number(K.Output.BladeDamage)),L+612,T+319,16,Mint,1,290);
}

// AtMs is the host's combat clock. Relative times stay fixed while a downed
// player waits for teammates and while the report is open.
template<class TRect,class TLine,class TLabel>
void LastHits(const AVMPilot& P,float L,float T,const TRect& Rect,const TLine& Line,const TLabel& Label)
{
    using namespace VM;
    const auto& Last=P.LastStand[0];
    Label(TEXT("WHAT DOWNED YOU"),L+24,T+18,20,Red);
    Label(TEXT("Most recent first"),L+612,T+20,17,Muted,1);
    const int Count=FMath::Min(3,P.LastStand.Num());
    for(int I=0;I<Count;++I)
    {
        const auto& Hit=P.LastStand[I];
        const float Y=T+55+I*65;
        const uint32 Tone=Hit.Down?Red:Hit.Saved?Gold:Muted;
        Rect(L+20,Y,596,61,Hit.Down?0x3E232F:0x152738);
        Rect(L+20,Y,4,61,Tone);
        if(Hit.Down) Label(TEXT("DOWN"),L+37,Y+19,18,Tone,0,91);
        else
        {
            const float Seconds=FMath::Max(0,Last.AtMs-Hit.AtMs)*.001f;
            Label(FString::Printf(TEXT("%.1f s"),Seconds),L+38,Y+8,18,Tone,0,86);
            Label(TEXT("earlier"),L+38,Y+31,16,Muted);
        }
        Label(Hit.Source,L+133,Y+4,I?21:23,Paper,0,332);
        Label(Hit.Move,L+133,Y+32,18,Hit.Down?0xFFC2BB:Muted,0,332);
        Label(FString::Printf(TEXT("-%d HP"),Hit.Damage),L+601,Y+(Hit.Saved?4:15),23,Tone,1,126);
        if(Hit.Saved) Label(TEXT("Second Heart"),L+601,Y+32,17,Gold,1,126);
    }
    if(!Last.Advice.IsEmpty())
    {
        const float Tip=T+159+Count*34;
        Line(L+24,Tip,L+612,Tip,0x3B4350,1);
        Label(TEXT("NEXT TIME"),L+24,Tip+12,16,Gold);
        Label(Last.Advice,L+24,Tip+36,20,Paper,0,588);
    }
}

// The award represents the player's whole planet, including weapons swapped
// out earlier. Never attribute those hits to the gun in the final loadout.
template<class TLine,class TLabel>
void Spotlight(const FVMKit& K,const FBreakdown& Data,bool Wipe,float L,float T,const TLine& Line,const TLabel& Label)
{
    using namespace VM;
    const auto& Lead=Data.Rows[0];
    const float X=L+318,Y=T+76;
    const uint32 Tint=Wipe?Muted:Gold;
    // Faceted medal and two short sprays of gold, drawn at canvas resolution.
    for(int Sign:{-1,1})
    {
        Line(X,Y-41,X+Sign*39,Y,Tint,3);
        Line(X,Y+41,X+Sign*39,Y,Tint,3);
        Line(X+Sign*22,Y-10,X,Y+17,Paper,6);
        Line(X+Sign*12,Y-12,X,Y+3,Tint,4);
        for(int I=0;I<4;++I)
        {
            const float B=X+Sign*(46+I*14),C=Y+18-I*(5+I);
            Line(B,C,B+Sign*7,C-17,Tint,6);
            Line(B,C,B+Sign*16,C+1,Tint,5);
        }
        Line(X+Sign*118,Y,X+Sign*221,Y,Tint,1,.4f);
    }
    Label(Lead.Damage?(Data.Count==7?TEXT("YOUR TOP TRACKED SOURCE"):TEXT("YOUR TOP DAMAGE SOURCE")):
        Wipe?TEXT("YOUR RESULTS"):TEXT("PLANET CLEARED"),
        X,T+142,18,Tint,.5f,540);
    if(Lead.Damage)
    {
        Label(Lead.Name,X,T+173,40,Lead.Color,.5f,559);
        Label(FString::Printf(TEXT("%s damage    /    %s of your total"),*Number(Lead.Damage),*Data.Percent(Lead.Damage)),
            X,T+230,21,Paper,.5f,560);
    }
    else
    {
        Label(Ops[K.Op].Name,X,T+173,40,Paper,.5f,559);
        Label(Data.Total?TEXT("Earlier damage has no source breakdown."):TEXT("No personal damage recorded."),
            X,T+230,20,Muted,.5f,560);
    }
    Line(L+24,T+291,L+612,T+291,0x344A60,1);
    Label(FString::Printf(TEXT("This planet    /    %s kills    /    %s salvage earned"),*Number(K.Frags),*Number(K.Earned)),
        X,T+305,18,Paper,.5f,586);
}

template<class TRect,class TLine,class TLabel,class TMark>
void Draw(const AVMPilot& P,const FVMRun& R,bool Tour,float X,float Y,
    const TRect& Rect,const TLine& Line,const TLabel& Label,const TMark& Mark)
{
    using namespace VM;
    const auto& K=P.Kit;
    const bool Wipe=R.Stage==Lost;
    const uint32 Accent=Wipe?Red:Mint;
    const float L=X-648,B=X+12,T=Y-271;
    const int RunTime=R.PriorSeconds+R.Elapsed;
    Rect(0,0,2*X,2*Y,Ink,.88f);
    Mark(L+25,Y-324,1.15f);
    Label(Wipe?TEXT("SQUAD LOST"):Tour?TEXT("TOUR COMPLETE"):R.World==5?TEXT("EXPEDITION COMPLETE"):TEXT("EXTRACTED"),
        L+71,Y-354,49,Accent,0,641);
    Label(FString::Printf(TEXT("%s    /    ROOM %02d    /    SQUAD TOTALS"),*FString(Worlds[R.World]).ToUpper(),R.Depth()),
        X+646,Y-356,17,Muted,1,550);
    Label(FString::Printf(TEXT("%s kills    /    %02d:%02d    /    %d %s"),
        *Number(R.PriorKills+R.Kills),RunTime/60,RunTime%60,R.Pushes,R.Pushes==1?TEXT("push"):TEXT("pushes")),
        X+646,Y-326,25,Paper,1,550);

    const FBreakdown Data(K);
    for(float A:{L,B})
    {
        Rect(A,T,636,347,Ink,.98f);
        Rect(A,T,636,4,A==L?Accent:Ice);
    }
    if(Wipe && !P.LastStand.IsEmpty() && P.LastStand[0].Down)
        LastHits(P,L,T,Rect,Line,Label);
    else Spotlight(K,Data,Wipe,L,T,Line,Label);
    Damage(K,Data,B,T,Rect,Line,Label);

    if(Tour) Label(TEXT("Practice only    /    Campaign progress unchanged"),X,Y+94,21,Gold,.5f,1110);
    else
    {
        FString Result=FString::Printf(TEXT("Bonus banked  +%d"),R.Settled);
        if(R.Forfeit) Result+=FString::Printf(TEXT("    /    Lost  %d"),R.Forfeit);
        Result+=FString::Printf(TEXT("    /    Available at base  %d %s"),R.Points,R.Points==1?TEXT("point"):TEXT("points"));
        Label(Result,X,Y+94,21,Gold,.5f,1110);
    }

    // Keep the existing VMControls::DebriefHit input regions.
    if(!P.HasAuthority()) Label(TEXT("Waiting for the host"),X,Y+151,23,Ice,.5f);
    else for(int I=0;I<2;++I)
    {
        const float Center=X+(I?153:-153);
        Rect(Center-145,Y+140,290,54,I?0x203548:0x154862);
        if(!I) Rect(Center-145,Y+140,5,54,Ice);
        const TCHAR* Caption=I?(P.PadActive?TEXT("[ Y ]    Main menu"):TEXT("[ M ]    Main menu")):
            (P.PadActive?TEXT("[ A ]    Return to base"):TEXT("[ ENTER ]    Return to base"));
        Label(Caption,Center,Y+152,21,I?Paper:Ice,.5f,272);
    }

    const auto Outfit=FVMOutfit::Capture(K);
    const float F=Y+222;
    Rect(L,F,1296,127,Ink,.93f);
    Rect(L,F,4,127,0x466078);
    Label(TEXT("FINAL LOADOUT"),L+24,F+16,17,Ice,0,170);
    Label(Outfit.Suit,L+208,F+10,23,Paper,0,731);
    Label(FString::Printf(TEXT("%s salvage left"),*Number(K.Money)),X+624,F+13,19,Gold,1,309);
    Label(Outfit.Gear,L+208,F+45,19,Paper,0,1038);
    Line(L+24,F+77,X+624,F+77,0x344A60,1);
    Label(TEXT("PLANET GATES"),L+24,F+90,17,Muted,0,170);
    Label(R.Difficulty(),L+208,F+88,19,Muted,0,749);
    Label(FString::Printf(TEXT("%d %s    /    %d %s"),K.Rescues,K.Rescues==1?TEXT("revive"):TEXT("revives"),
        K.Downs,K.Downs==1?TEXT("down"):TEXT("downs")),X+624,F+88,19,Muted,1,265);
    if(!P.State->SaveNotice.IsEmpty()) Label(P.State->SaveNotice,X,Y+362,19,Gold,.5f,1140);
}
}
