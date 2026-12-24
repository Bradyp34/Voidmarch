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

template<class TLine,class TLabel>
void Damage(const FVMKit& K,const FBreakdown& Data,float L,float T,const auto& UI,const TLine& Line,const TLabel& Label)
{
    using namespace VM;
    UI.Gem(L+32,T+29,8,Ice,true);
    Label(TEXT("YOUR DAMAGE THIS PLANET"),L+51,T+17,18,Ice,0,322);
    Label(Number(Data.Total),L+611,T+10,32,Paper,1,221);
    Line(L+24,T+55,L+612,T+55,0x474762,1);
    const float Step=231.f/Data.Count;
    for(int I=0;I<Data.Count;++I)
    {
        const auto& Row=Data.Rows[I];
        const float Y=T+59+(I+.5f)*Step;
        const uint32 Tone=Row.Damage?Paper:Muted;
        UI.Gem(L+28,Y,5,Row.Damage?Row.Color:0x716E87);
        Label(Row.Name,L+42,Y-12,18,Tone,0,151);
        UI.Plate(L+202,Y-5,230,10,UI.Contrast?0x46465C:0x393A54,0x292C47,4);
        if(Row.Damage>0)
        {
            const float Length=FMath::Max(2.f,230.f*Row.Damage/Data.Total);
            UI.Plate(L+202,Y-5,Length,10,Row.Color,Row.Color,4);
            if(Length>8) Line(L+206,Y-4,L+201+Length,Y-4,Paper,1,.43f);
        }
        Label(Number(Row.Damage),L+540,Y-12,19,Tone,1,98);
        Label(Data.Percent(Row.Damage),L+612,Y-12,19,Row.Damage?Row.Color:Muted,1,63);
    }
    Line(L+24,T+291,L+612,T+291,0x474762,1);
    if(K.Output.Cores)
    {
        Label(FString::Printf(TEXT("%s traits and %s cores triggered"),*Number(K.Output.Activations),
            *Number(K.Output.Cores)),L+24,T+297,17,0xC6A9FF,0,289);
        Label(FString::Printf(TEXT("%s core damage in grenades & spells"),*Number(K.Output.CoreDamage)),
            L+24,T+319,16,VM::Gold,0,291);
    }
    else Label(FString::Printf(TEXT("Gun trait activations    %s"),*Number(K.Output.Activations)),L+24,T+305,18,0xC6A9FF,0,287);
    Label(FString::Printf(TEXT("%s eye hits, %s damage taken"),*Number(K.WeakHits),*Number(K.DamageTaken)),
        L+612,T+(K.Output.Parries || K.Output.Arts?297:305),17,Muted,1,290);
    if(K.Output.Parries || K.Output.Arts)
        Label(FString::Printf(TEXT("%s parries, %s arts, %s damage"),*Number(K.Output.Parries),
            *Number(K.Output.Arts),*Number(K.Output.BladeDamage)),L+612,T+319,16,Mint,1,290);
}

// AtMs is the host's combat clock. Relative times stay fixed while a downed
// player waits for teammates and while the report is open.
template<class TLine,class TLabel>
void LastHits(const AVMPilot& P,float L,float T,const auto& UI,const TLine& Line,const TLabel& Label)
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
        UI.Plate(L+20,Y,596,61,Hit.Down?0x532737:0x2A2C45,UI.Contrast?0:0x16182D,10);
        Line(L+130,Y+10,L+130,Y+51,Tone,1,.35f);
        UI.Gem(L+130,Y+30,5,Tone,Hit.Down);
        if(Hit.Down) Label(TEXT("DOWN"),L+37,Y+19,18,Tone,0,91);
        else
        {
            const float Seconds=FMath::Max(0,Last.AtMs-Hit.AtMs)*.001f;
            Label(FString::Printf(TEXT("%.1f s"),Seconds),L+38,Y+8,18,Tone,0,86);
            Label(TEXT("earlier"),L+38,Y+31,16,Muted);
        }
        Label(Hit.Source,L+148,Y+4,I?21:23,Paper,0,316);
        Label(Hit.Move,L+148,Y+32,18,Hit.Down?0xFFC2BB:Muted,0,316);
        Label(FString::Printf(TEXT("-%d HP"),Hit.Damage),L+601,Y+(Hit.Saved?4:15),23,Tone,1,126);
        if(Hit.Saved) Label(TEXT("Second Heart"),L+601,Y+32,17,Gold,1,126);
    }
    if(!Last.Advice.IsEmpty())
    {
        const float Tip=T+159+Count*34;
        Line(L+24,Tip,L+612,Tip,0x3B4350,1);
        UI.Gem(L+31,Tip+21,7,Gold,true);
        Label(TEXT("NEXT TIME"),L+45,Tip+12,16,Gold);
        Label(Last.Advice,L+24,Tip+36,20,Paper,0,588);
    }
}

// The award represents the player's whole planet, including weapons swapped
// out earlier. Never attribute those hits to the gun in the final loadout.
template<class TLine,class TLabel>
void Spotlight(const FVMKit& K,const FBreakdown& Data,bool Wipe,float L,float T,const auto& UI,const TLine& Line,const TLabel& Label)
{
    using namespace VM;
    const auto& Lead=Data.Rows[0];
    const float X=L+318,Y=T+76;
    const uint32 Tint=Wipe?Muted:Gold;
    UI.Gem(X,Y,49,UI.Contrast?0:0x36354B);
    UI.Gem(X,Y,34,Ink);
    UI.Gem(X,Y-19,8,Tint,true);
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
        UI.Gem(X+Sign*227,Y,5,Tint);
        UI.Gem(X+Sign*235,Y,3,Tint,true);
    }
    Label(Lead.Damage?(Data.Count==7?TEXT("YOUR TOP TRACKED SOURCE"):TEXT("YOUR TOP DAMAGE SOURCE")):
        Wipe?TEXT("YOUR RESULTS"):TEXT("PLANET CLEARED"),
        X,T+142,18,Tint,.5f,540);
    if(Lead.Damage)
    {
        Label(Lead.Name,X,T+173,40,Lead.Color,.5f,559);
        Label(FString::Printf(TEXT("%s damage (%s of your total)"),*Number(Lead.Damage),*Data.Percent(Lead.Damage)),
            X,T+230,21,Paper,.5f,560);
    }
    else
    {
        Label(Ops[K.Op].Name,X,T+173,40,Paper,.5f,559);
        Label(Data.Total?TEXT("Earlier damage has no source breakdown."):TEXT("No personal damage recorded."),
            X,T+230,20,Muted,.5f,560);
    }
    Line(L+24,T+291,L+612,T+291,0x474762,1);
    UI.Gem(X,T+318,6,Tint,true);
    Label(FString::Printf(TEXT("%s kills this planet"),*Number(K.Frags)),X-21,T+306,18,Paper,1,266);
    Label(FString::Printf(TEXT("%s salvage earned"),*Number(K.Earned)),X+21,T+306,18,Gold,0,266);
}

template<class TRect,class TLine,class TLabel,class TMark>
void Draw(const AVMPilot& P,const FVMRun& R,bool Tour,float X,float Y,
    const auto& UI,const TRect& Rect,const TLine& Line,const TLabel& Label,const TMark& Mark)
{
    using namespace VM;
    const auto& K=P.Kit;
    const bool Wipe=R.Stage==Lost;
    const uint32 Accent=Wipe?Red:Mint;
    const float L=X-648,B=X+12,T=Y-271;
    const int RunTime=R.PriorSeconds+R.Elapsed;
    Rect(0,0,2*X,2*Y,Ink,.94f);
    if(!UI.Contrast) UI.Sky(2*X,2*Y,false,Line);
    Mark(L+25,Y-324,1.15f);
    Label(Wipe?TEXT("SQUAD LOST"):Tour?TEXT("TOUR COMPLETE"):R.World==5?TEXT("EXPEDITION COMPLETE"):TEXT("EXTRACTED"),
        L+71,Y-354,49,Accent,0,641);
    Label(FString::Printf(TEXT("%s     ROOM %02d"),*FString(Worlds[R.World]).ToUpper(),R.ShortVisit()?R.Leg:R.Depth()),
        X+646,Y-361,17,Muted,1,303);
    Label(TEXT("SQUAD TOTALS"),X+69,Y-361,17,Ice,0,244);
    auto Stat=[&](int I,const FString& Value,uint32 Tint)
    {
        const float A=X+67+196*I;
        UI.Plate(A,Y-332,188,41,UI.Contrast?0:0x30324F,0x171B32,8);
        UI.Gem(A+16,Y-311,5,Tint);
        Label(Value,A+103,Y-325,22,Paper,.5f,151);
    };
    Stat(0,FString::Printf(TEXT("%s kills"),*Number(R.PriorKills+R.Kills)),Red);
    Stat(1,FString::Printf(TEXT("%02d:%02d"),RunTime/60,RunTime%60),Ice);
    Stat(2,FString::Printf(TEXT("%d %s"),R.Pushes,R.Pushes==1?TEXT("push"):TEXT("pushes")),Gold);

    const FBreakdown Data(K);
    UI.Panel(L,T,636,347,Accent,Line);
    UI.Panel(B,T,636,347,Ice,Line);
    if(Wipe && !P.LastStand.IsEmpty() && P.LastStand[0].Down)
        LastHits(P,L,T,UI,Line,Label);
    else Spotlight(K,Data,Wipe,L,T,UI,Line,Label);
    Damage(K,Data,B,T,UI,Line,Label);

    if(Tour) Label(TEXT("Practice run. Campaign progress is unchanged."),X,Y+94,21,Gold,.5f,1110);
    else
    {
        auto Points=[&](float Center,const FString& Title,const FString& Amount,uint32 Tint)
        {
            UI.Plate(Center-142,Y+89,284,38,UI.Contrast?0:0x29293E,0x141728,8);
            Label(Title,Center-125,Y+97,17,Paper,0,162);
            Label(Amount,Center+121,Y+94,22,Tint,1,76);
        };
        Points(X-(R.Forfeit?306:153),TEXT("Bonus banked"),FString(TEXT("+"))+Number(R.Settled),Mint);
        if(R.Forfeit) Points(X,TEXT("Points lost"),Number(R.Forfeit),Red);
        Points(X+(R.Forfeit?306:153),TEXT("Points at base"),Number(R.Points),Gold);
    }

    // Keep the existing VMControls::DebriefHit input regions.
    if(!P.HasAuthority()) Label(TEXT("Waiting for the host"),X,Y+151,23,Ice,.5f);
    else for(int I=0;I<2;++I)
    {
        const float Center=X+(I?153:-153);
        UI.Plate(Center-145,Y+140,290,54,I?0x3A3955:Gold,I?0x252640:0xFFDE91,11);
        UI.Plate(Center-130,Y+151,77,32,Ink,0x24263B,6);
        const TCHAR* Key=I?(P.PadActive?TEXT("Y"):TEXT("M")):(P.PadActive?TEXT("A"):TEXT("ENTER"));
        Label(Key,Center-92,Y+156,18,Paper,.5f,67);
        Label(I?TEXT("Main menu"):TEXT("Return to base"),Center+39,Y+153,21,I?Paper:Ink,.5f,176);
    }

    const auto Outfit=FVMOutfit::Capture(K);
    const float F=Y+222;
    UI.Panel(L,F,1296,127,Gold,Line);
    UI.Gem(L+31,F+27,7,Ice,true);
    Label(TEXT("FINAL LOADOUT"),L+49,F+16,17,Ice,0,145);
    Label(TEXT("EQUIPMENT"),L+49,F+46,16,Muted,0,142);
    Label(Outfit.Suit,L+208,F+10,23,Paper,0,731);
    Label(FString::Printf(TEXT("%s salvage left"),*Number(K.Money)),X+624,F+13,19,Gold,1,309);
    Label(Outfit.Gear,L+208,F+45,19,Paper,0,1038);
    Line(L+24,F+77,X+624,F+77,0x474762,1);
    UI.Gem(L+31,F+101,6,Gold);
    Label(TEXT("PLANET GATES"),L+49,F+90,17,Gold,0,145);
    Label(R.Difficulty(),L+208,F+88,19,Muted,0,749);
    Label(FString::Printf(TEXT("%d %s, %d %s"),K.Rescues,K.Rescues==1?TEXT("revive"):TEXT("revives"),
        K.Downs,K.Downs==1?TEXT("down"):TEXT("downs")),X+624,F+88,19,Muted,1,265);
    if(!P.State->SaveNotice.IsEmpty()) Label(P.State->SaveNotice,X,Y+362,19,Gold,.5f,1140);
}
}
