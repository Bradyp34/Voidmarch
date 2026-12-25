#pragma once
#include "VMBuild.h"
#include "VMEvolution.h"
#include "VMFollow.h"
#include "VMGame.h"
#include "VMTalents.h"

namespace VMBuild
{
template<class R,class L,class T,class D>
void Draw(const AVMPilot& P,float Width,int Selection,const auto& UI,const R& Rect,const L& Line,const T& Label,const D& Diamond)
{
    using namespace VM;
    const auto& K=P.Kit;
    const auto& Session=P.State->Run;
    const int Id=Tree(K,P.Panel);
    const auto O=Option(Session,K,P.Panel,Selection);
    const float Left=Width-689,Mid=Left+314;
    const uint32 Accent=Id<0 || Id==Class?Gold:VMSurge::Info(Id).Color;
    UI.Panel(Left,53,628,659,Accent,Line);
    auto Title=[&](const FString& Name,const FString& Hint,uint32 Tint)
    {
        Label(Name,Left+28,78,34,Paper,0,382);
        UI.Plate(Left+425,80,175,36,UI.Contrast?0:0x36354F,UI.Contrast?0:0x22263E,7);
        UI.Gem(Left+445,98,8,Tint,Id>=0);
        Label(Id<0?FString::Printf(TEXT("%d salvage"),K.Money):FString::Printf(TEXT("%d insight"),K.Insights),
            Left+585,86,19,Tint,1,124);
        const bool Trigger=Id>=0 && Id!=Class;
        if(Trigger)
        {
            UI.Plate(Left+28,128,89,25,0x303350,Ink,5);
            Label(TEXT("TRIGGER"),Left+72,130,16,Tint,.5f,78);
        }
        Label(Hint,Left+(Trigger?129:29),128,19,Paper,0,Trigger?462:566);
        Line(Left+29,165,Left+598,165,Tint,1,.48f);
    };
    if(Id>=0)
    {
        const bool Path=Id==Class;
        const TCHAR* Name=Path?VMTalents::Name(K.Op,K.Path):VMSurge::Info(Id).Name;
        FString Hint=Path?FString(TEXT("Upgrade your active ability and master passives.")):FString(VMSurge::Info(Id).Trigger);
        if(const int Branch=Path?VMEvolution::Choice(K):0)
            Hint=FString::Printf(TEXT("Rank %d    %s activates with your follow-up."),K.Rank,VMEvolution::Info(VMFollow::IdFor(K),Branch,K.Rank).Name);
        Title(Name,Hint,Accent);
        const int Chosen=Mastery(K,Id),Level=Rank(K,Id);
        const bool Full=K.Growth.IsValidIndex(Id) && Spent(K.Growth[Id])>=12;
        constexpr uint32 Colors[]={0xFF9365,0x75D6FF,0x91F1AD};
        constexpr const TCHAR* Columns[]={TEXT("IMPACT"),TEXT("MOBILITY"),TEXT("RECOVERY")};
        for(int Branch=0;Branch<3;++Branch)
        {
            const float X=Mid+192*(Branch-1);
            const uint32 Tint=Colors[Branch];
            UI.Plate(X-92,181,184,266,UI.Contrast?0:0x191C31,UI.Contrast?0:0x0E1123,11);
            UI.Plate(X-88,185,176,36,UI.Contrast?0:0x313349,UI.Contrast?0:0x212439,8);
            UI.Gem(X-72,203,5,Tint,true);
            UI.Gem(X+72,203,5,Tint,true);
            const bool Crown=Chosen==Branch+1;
            Label(Full && (!Chosen || Crown)?MasteryName(Branch+1):Columns[Branch],X,192,17,Crown?Gold:Tint,.5f,126);
            auto Point=[&](int N){return Position(Width,7*Branch+N);};
            for(int J=1;J<7;++J)
            {
                const auto A=Point((J-1)/2),B=Point(J);
                const bool Live=Has(K,Id,7*Branch+J);
                const bool Focused=7*Branch+J==Selection;
                const uint32 PathTone=Focused?Gold:Live?Tint:Muted;
                Line(A.X,A.Y,B.X,B.Y,PathTone,Focused || Live?3:1.5f,Live || Focused || UI.Contrast?1:.45f);
                if(Live || Focused) UI.Gem((A.X+B.X)*.5f,(A.Y+B.Y)*.5f,5,PathTone);
            }
            for(int J=0;J<7;++J)
            {
                const auto A=Point(J);
                const int I=7*Branch+J;
                const bool Live=Has(K,Id,I);
                const bool Focused=I==Selection;
                const float Radius=J==0?20:17;
                const uint32 Border=UI.Contrast?Paper:Focused?Gold:Live?Tint:0x76788D;
                if(Full && Live && J>=3 && (!Chosen || Crown))
                {
                    const float Z=A.Y-28;
                    for(int N=0;N<FMath::Max(1,Level);++N)
                        UI.Gem(A.X+(Level==2?N*13-6.5f:0),Z,6,Gold,Crown);
                    Line(A.X-Radius+1,A.Y+Radius+6,A.X+Radius-1,A.Y+Radius+6,Gold,3);
                }
                if(Focused)
                {
                    UI.Plate(A.X-Radius-3,A.Y-Radius-3,2*Radius+6,2*Radius+6,Border,Paper,10);
                    if(!(Full && Live && J>=3)) UI.Gem(A.X,A.Y-Radius-7,6+UI.Beat,Gold,true);
                }
                UI.Plate(A.X-Radius,A.Y-Radius,2*Radius,2*Radius,Focused?Ink:Border,Focused?Ink:Border,8);
                const float Q=Radius-2;
                UI.Plate(A.X-Q,A.Y-Q,2*Q,2*Q,Live?Paper:Focused?0x514060:0x30334B,
                    Live?Tint:0x191A30,6);
                Label(FString::FromInt(I+1),A.X,A.Y-11,18,Live?Ink:Paper,.5f,2*Q-2);
                if(Live)
                {
                    UI.Gem(A.X,A.Y+Radius,7,Ink);
                    Line(A.X-3,A.Y+Radius,A.X-1,A.Y+Radius+2,Mint,2);
                    Line(A.X-1,A.Y+Radius+2,A.X+3,A.Y+Radius-2,Mint,2);
                }
            }
        }
        const FString Status=Chosen?FString::Printf(TEXT("%s    Rank %d     Reset this tree to change mastery."),MasteryName(Chosen),Level):
            Full?FString(TEXT("Select a gold end node to master one branch. Keep all perks.")):
            FString(TEXT("Finish all three columns to unlock a mastery for this tree."));
        Label(Status,Mid,458,17,Full?Gold:Muted,.5f,565);
        const uint32 FocusTone=Selection>=0 && Selection<Nodes?Colors[Selection/7]:Gold;
        UI.Gem(Left+40,534,10,FocusTone,true);
        const FString TitleText=O.Specialize?O.Name+FString::Printf(TEXT("    Rank %d"),O.DisplayRank):O.Name;
        Label(TitleText,Left+62,514,29,Paper,0,O.Specialize?318:529);
        Label(O.Detail,Left+28,560,20,FocusTone,0,564);
        if(O.Specialize)
        {
            const int NewRank=O.DisplayRank;
            const FString When=Path?TEXT("On active ability"):TEXT("On surge");
            Label(When+FString::Printf(TEXT("    %d s cooldown"),O.Specialize==2 && NewRank==1?6:4),Left+598,525,16,Gold,1,256);
            if(O.Specialize==3) Label(TEXT("Shields the most wounded nearby pilot, including you."),Left+28,585,17,Paper,0,569);
            Label(FString::Printf(TEXT("Keeps %s    %s"),*O.Perk,*O.PerkHelp),Left+28,O.Specialize==3?610:604,17,Muted,0,569);
        }
        else Label(Path?TEXT("Resetting this tree keeps your class path and evolution."):
            TEXT("Effects recharge in 1.5 s. Reset this tree to change paths."),Left+28,604,17,Muted,0,569);
    }
    else
    {
        Title(TEXT("Surge exchange"),FString::Printf(TEXT("Revisit an earlier offer for %d salvage."),ExchangePrice),Gold);
        if(O.Code>=1000)
        {
            const int Out=(O.Code-1000)/32,In=(O.Code-1000)%32;
            const auto& S=VMSurge::Info(In);
            const bool Pair=VMSurge::Owned(K,VMSurge::Partner(In)) && VMSurge::Partner(In)!=Out;
            UI.Arc(Mid,260,75,-1.29f,2.58f,S.Color,1.5f,.6f,Line);
            UI.Arc(Mid,260,75,UE_PI-1.29f,2.58f,S.Color,1.5f,.6f,Line);
            for(int Sign:{-1,1})
            {
                Line(Mid+Sign*93,260,Mid+Sign*212,260,S.Color,1,.37f);
                UI.Gem(Mid+Sign*93,260,8,S.Color,true);
            }
            VMSurge::Glyph(In,Pair,Mid,260,2.2f,Line,Diamond);
            Label(S.Name,Mid,345,32,S.Color,.5f,550);
            Label(S.Trigger,Mid,402,20,Muted,.5f,550);
            Label(S.Effect,Mid,429,22,Paper,.5f,550);
            Label(Pair?FString(TEXT("Evolved   "))+S.Evolution:FString(S.Grade),Mid,460,19,Mint,.5f,552);
            const int Points=Out<Class && K.Growth.IsValidIndex(Out)?Spent(K.Growth[Out]):0;
            Label(Out==Class?FString(TEXT("Equip in an open slot")):FString::Printf(TEXT("Remove %s and recover %d insight"),VMSurge::Info(Out).Name,Points),
                Left+28,526,21,Paper,0,564);
            Label(Out<Class && VMSurge::Evolved(K,Out)?TEXT("This breaks the current evolution."):TEXT("Other equipped surges keep their upgrades."),
                Left+28,569,18,Gold,0,565);
            Label(TEXT("Removed surges stay available here for this run."),Left+28,607,17,Muted);
        }
        else Label(O.Detail,Mid,332,21,Muted,.5f,542);
    }
    Line(Left+28,496,Left+600,496,Accent,1,.45f);
    UI.Gem(Left+28,496,4,Accent);
    UI.Plate(Left+25,646,578,45,O.Ready?Gold:UI.Contrast?0:0x2E324B,O.Ready?0xFFDB8C:UI.Contrast?0:0x212539,9);
    const int Price=O.Code>=1000?ExchangePrice:O.Code>=0 && O.Code%32==Refund?ResetPrice:0;
    if(O.Ready)
    {
        UI.Plate(Left+38,654,74,29,Ink,0x25273D,5);
        Label(P.PadActive?TEXT("A"):TEXT("ENTER"),Left+75,658,17,Paper,.5f,65);
    }
    const FString Action=Session.Stage!=VM::Gate?FString(TEXT("Spend after everyone claims the cache")):
        Price>K.Money?FString::Printf(TEXT("Need %d more salvage"),Price-K.Money):
        O.Specialize && O.Ready?FString::Printf(TEXT("%s for %d insight"),Rank(K,Id)?TEXT("Upgrade to rank 2"):TEXT("Choose mastery"),Rank(K,Id)?10:7):
        O.Specialize && Rank(K,Id)<2?FString::Printf(TEXT("Need %d more insight"),(Rank(K,Id)?10:7)-K.Insights):
        O.Ready?FString(TEXT("Spend "))+O.Action:O.Action.IsEmpty()?O.Name:O.Action;
    Label(Action,Mid,656,20,O.Ready?Ink:Paper,.5f,O.Ready?381:551);
}
}
