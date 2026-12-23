#pragma once
#include "VMBuild.h"
#include "VMGame.h"
#include "VMTalents.h"

namespace VMBuild
{
template<class R,class L,class T,class D>
void Draw(const AVMPilot& P,float Width,int Selection,const R& Rect,const L& Line,const T& Label,const D& Diamond)
{
    using namespace VM;
    const auto& K=P.Kit;
    const auto& Session=P.State->Run;
    const int Id=Tree(K,P.Panel);
    const auto O=Option(Session,K,P.Panel,Selection);
    const float Left=Width-689,Mid=Left+314;
    Rect(Left,53,628,659,Ink,.96f);
    Rect(Left,53,628,3,Id<0?Gold:Ice);
    auto Title=[&](const FString& Name,const FString& Hint,uint32 Tint)
    {
        Label(Name,Left+28,83,34,Tint,0,540);
        Label(Hint,Left+29,128,19,Paper,0,558);
        Line(Left+29,172,Left+598,172,Muted,1,.5f);
    };
    if(Id>=0)
    {
        const bool Path=Id==Class;
        const TCHAR* Name=Path?VMTalents::Name(K.Op,K.Path):VMSurge::Info(Id).Name;
        Title(Name,Path?FString(TEXT("Class path    /    Active bonuses and passive mastery")):
            FString(TEXT("Trigger    /    "))+VMSurge::Info(Id).Trigger,Path?Gold:VMSurge::Info(Id).Color);
        constexpr uint32 Colors[]={0xFF9365,0x75D6FF,0x91F1AD};
        constexpr const TCHAR* Columns[]={TEXT("IMPACT"),TEXT("MOBILITY"),TEXT("RECOVERY")};
        for(int Branch=0;Branch<3;++Branch)
        {
            const float X=Mid+192*(Branch-1);
            const uint32 Tint=Colors[Branch];
            Label(Columns[Branch],X,196,16,Tint,.5f,170);
            auto Point=[&](int N){return Position(Width,7*Branch+N);};
            for(int J=1;J<7;++J)
            {
                const auto A=Point((J-1)/2),B=Point(J);
                const bool Live=Has(K,Id,7*Branch+J);
                Line(A.X,A.Y,B.X,B.Y,Live?Tint:Muted,Live?3:1,Live?1:.55f);
            }
            for(int J=0;J<7;++J)
            {
                const auto A=Point(J);
                const int I=7*Branch+J;
                const bool Live=Has(K,Id,I);
                if(I==Selection) Rect(A.X-20,A.Y-20,40,40,Paper);
                Rect(A.X-17,A.Y-17,34,34,Live || I==Selection?Tint:0x406275);
                Rect(A.X-15,A.Y-15,30,30,Live?Tint:0x102739);
                Label(FString::FromInt(I+1),A.X,A.Y-11,18,Live?Ink:Paper,.5f);
            }
        }
        Label(TEXT("Start each column at the top. Pick one side at each fork."),Mid,456,17,Muted,.5f,565);
        Label(O.Name,Left+28,517,29,Paper,0,550);
        Label(O.Detail,Left+28,562,20,Ice,0,564);
        Label(TEXT("Bonus effects recharge in 1.5 s. Last row resets this tree."),Left+28,608,17,Muted,0,550);
    }
    else
    {
        Title(TEXT("Surge exchange"),TEXT("Revisit offers from this expedition for 45 salvage."),Gold);
        if(O.Code>=1000)
        {
            const int Out=(O.Code-1000)/32,In=(O.Code-1000)%32;
            const auto& S=VMSurge::Info(In);
            const bool Pair=VMSurge::Owned(K,VMSurge::Partner(In)) && VMSurge::Partner(In)!=Out;
            VMSurge::Glyph(In,Pair,Mid,264,2.2f,Line,Diamond);
            Label(S.Name,Mid,345,32,S.Color,.5f,550);
            Label(S.Trigger,Mid,402,20,Muted,.5f,550);
            Label(S.Effect,Mid,429,22,Paper,.5f,550);
            Label(Pair?FString(TEXT("Evolves    /    "))+S.Evolution:FString(S.Grade),Mid,460,19,Mint,.5f,552);
            const int Points=Out<Class && K.Growth.IsValidIndex(Out)?Spent(K.Growth[Out]):0;
            Label(Out==Class?FString(TEXT("Equip in an open slot")):FString::Printf(TEXT("Remove %s    /    Refund %d insight"),VMSurge::Info(Out).Name,Points),
                Left+28,526,21,Paper,0,564);
            Label(Out<Class && VMSurge::Evolved(K,Out)?TEXT("This breaks the current evolution."):TEXT("Other equipped surges keep their upgrades."),
                Left+28,569,18,Gold,0,565);
            Label(TEXT("Removed surges stay available here for this run."),Left+28,607,17,Muted);
        }
        else Label(O.Detail,Mid,332,21,Muted,.5f,542);
    }
    Line(Left+28,496,Left+600,496,Muted,1,.45f);
    Rect(Left+25,646,578,45,O.Ready?0x1A4943:0x162A3B);
    const int Price=O.Code>=1000?ExchangePrice:O.Code>=0 && O.Code%32==Refund?ResetPrice:0;
    Label(Session.Stage!=VM::Gate?FString(TEXT("Spend after everyone claims the cache")):
        Price>K.Money?FString::Printf(TEXT("Need %d more salvage"),Price-K.Money):
        O.Ready?FString(TEXT("Confirm    /    "))+O.Action:O.Action,Mid,656,20,O.Ready?Mint:Muted,.5f,554);
}
}
