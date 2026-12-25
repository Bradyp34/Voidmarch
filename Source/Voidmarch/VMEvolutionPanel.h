#pragma once
#include "VMBuild.h"
#include "VMChoiceUI.h"
#include "VMEvolution.h"
#include "VMFollow.h"
#include "VMGame.h"
#include "VMTalents.h"

namespace VMEvolutionPanel
{
// Master adds a passive rank. It does not unlock a follow-up evolution.
inline FString Passive(const FVMKit& K,int Path,int Rank)
{
    return VMTalents::Benefit(K.Op,Path,Rank+int(VMBuild::Has(K,VMBuild::Class,3)));
}

// Break at a word boundary and keep numbers with their units. Allow one
// short line on a reward card, two lines on the narrower combat receipt.
template<class T>
void Effect(const FString& Text,float X,float Y,float Width,float Size,uint32 Tone,const T& Label)
{
    const float Step=Size+3;
    if(Text.Len()*Size*.53f<Width)
    {
        Label(Text,X,Y+Step*.5f,Size,Tone,0,Width);
        return;
    }
    int Best=MAX_int32,Split=INDEX_NONE;
    for(int I=1;I<Text.Len()-1;++I)
    {
        if(Text[I]!=' ' || FChar::IsDigit(Text[I-1])) continue;
        const int Cost=FMath::Abs(Text.Len()-1-2*I) - (Text[I-1]=='.' || Text[I-1]==','?10:0);
        if(Cost<Best){Best=Cost; Split=I;}
    }
    if(Split<0){Label(Text,X,Y+Step*.5f,Size,Tone,0,Width);return;}
    Label(Text.Left(Split),X,Y,Size,Tone,0,Width);
    Label(Text.Mid(Split+1),X,Y+Step,Size,Tone,0,Width);
}

// Keep each emblem legible at both the inventory and cache scales. The
// second color distinguishes the center of a power in high contrast.
template<class L>
void Emblem(const VMEvolution::FInfo& Skill,float X,float Y,float Scale,const L& Line)
{
    const uint32 C=Skill.Color;
    auto Stroke=[&](float A,float B,float D,float E,float Width=3,bool Bright=false)
    {
        Line(X+Scale*A,Y+Scale*B,X+Scale*D,Y+Scale*E,Bright?VM::Paper:C,Width*Scale);
    };
    switch(Skill.Style)
    {
    case VMFollow::Impact:
        for(int D:{-1,1})
        {
            Stroke(-12,-4*D,-18,-12*D);
            Stroke(-17,-11*D,-8,-5*D);
            Stroke(-5,0,8,12*D,4);
            Stroke(5,0,18,12*D,4,true);
        }
        break;
    case VMFollow::Wave:
        for(int I:{-1,0,1})
        {
            const float B=I*9;
            Stroke(-18,B+3,-9,B-3,3,!I);
            Stroke(-10,B-3,8,B+3,3,!I);
            Stroke(7,B+3,17,B-3,3,!I);
        }
        break;
    case VMFollow::Chain:
        Stroke(3,-19,-11,2,5);
        Stroke(-13,1,10,-1,4,true);
        Stroke(9,-2,-4,19,5);
        Stroke(-9,-12,-17,-1);
        Stroke(9,12,17,1);
        break;
    case VMFollow::Vortex:
        for(int I=0;I<3;++I)
            for(int J=0;J<7;++J)
            {
                const float A=I*UE_TWO_PI/3+J*.37f,B=A+.37f;
                const float D=6+J*1.8f;
                Stroke(D*FMath::Cos(A),D*FMath::Sin(A),(D+2)*FMath::Cos(B),(D+2)*FMath::Sin(B),3,J<2);
            }
        break;
    case VMFollow::Frost:
        for(int I=0;I<6;++I)
        {
            const float A=I*UE_PI/3,U=FMath::Cos(A),V=FMath::Sin(A);
            Stroke(U*4,V*4,U*19,V*19,3,true);
            for(int D:{-1,1}) Stroke(U*10,V*10,U*14-V*D*5,V*14+U*D*5);
        }
        break;
    case VMFollow::Flame:
        Stroke(-3,-19,8,-7,4);
        Stroke(8,-7,8,0);
        Stroke(8,0,13,-5);
        Stroke(13,-5,13,6);
        Stroke(13,6,0,18,4);
        Stroke(0,18,-13,6,4);
        Stroke(-13,6,-13,0);
        Stroke(-13,0,-4,-6);
        Stroke(-4,-6,-4,-19);
        for(int D:{-1,1})
        {
            Stroke(0,-3,D*5,6,3,true);
            Stroke(0,11,D*5,5,3,true);
        }
        break;
    case VMFollow::Heal:
        Stroke(0,-14,0,14,8,true);
        Stroke(-14,0,14,0,8,true);
        for(int D:{-1,1}) for(int E:{-1,1}) Stroke(D*7,E*16,D*16,E*7);
        break;
    case VMFollow::Shield:
        for(int D:{-1,1})
        {
            Stroke(0,-17,D*14,-11);
            Stroke(D*14,-11,D*14,5);
            Stroke(D*14,5,0,18);
            Stroke(D*9,-4,0,5,4,true);
        }
        break;
    }
}

// The two evolutions share a bracer mesh. Show the new power itself, and
// compare it to its final form (or the equipped form at the last rank).
template<class Paint,class D>
void Preview(const FVMKit& K,int Path,int Branch,int Rank,float X,float Y,const Paint& UI,const D& Diamond)
{
    using namespace VM;
    const int Id=K.Op*2+Path;
    const auto& Skill=VMEvolution::Info(Id,Branch,Rank);
    const uint32 C=Skill.Color;
    const float A=X+100,B=Y+126,L=X+197;
    UI.Tile(X+6,Y+6,612,241,VMChoiceUI::Panel,12);
    UI.Tile(X+10,Y+10,604,233,C,10,.055f);
    UI.Sun(A,B,72,C,true);
    Diamond(A,B,63,C);
    Diamond(A,B,68,VMChoiceUI::Edge);
    for(int J:{-1,1})
    {
        UI.Spark(A+J*48,B-49,7,C);
        UI.Spark(A+J*48,B+49,5,VM::Paper);
    }
    Emblem(Skill,A,B,1.94f,UI.Pen);
    UI.Label(Branch==1?TEXT("ASSAULT"):TEXT("UTILITY"),L,Y+19,17,C);
    UI.Label(FString::Printf(TEXT("RANK %d"),Rank),X+509,Y+19,17,Gold,1,106);
    for(int I=0;I<3;++I) UI.Rect(X+519+I*26,Y+27,22,6,I<Rank?Gold:VMChoiceUI::Edge);
    UI.Label(Skill.Name,L,Y+41,34,Paper,0,397);
    Effect(Skill.Effect,L,Y+87,397,21,Paper,UI.Label);
    UI.Pen(L,Y+151,X+594,Y+151,C,1,.45f);
    const bool Next=Rank==2;
    if(Next || VMEvolution::Choice(K))
    {
        UI.Label(Next?TEXT("AT RANK 3"):TEXT("CURRENT EFFECT"),L,Y+160,16,Next?Gold:Muted);
        Effect(VMEvolution::Info(Id,Branch,Next?3:2).Effect,L,Y+182,397,18,Muted,UI.Label);
    }
    else UI.Label(TEXT("You keep your original follow-up."),L,Y+179,19,Muted,0,397);
}

template<class Paint>
void Reward(const AVMPilot& P,int Path,int Rank,float X,float Y,const Paint& UI)
{
    using namespace VM;
    const auto& K=P.Kit;
    const int Id=2*K.Op+Path;
    const auto& Move=VMFollow::Info(Id);
    UI.Label(FString(VMTalents::Name(K.Op,Path)).ToUpper()+TEXT(" FOLLOW-UP"),X+22,Y+12,17,Move.Color,0,325);
    UI.Label(TEXT("Within 6 seconds"),X+602,Y+12,17,Gold,1,230);
    UI.Tile(X+21,Y+41,582,37,VMChoiceUI::Deep,6);
    UI.Label(VMFollow::Start(P),X+33,Y+47,19,Paper,0,245);
    for(int D:{-1,1}) UI.Pen(X+292,Y+58+D*6,X+300,Y+58,Gold,3);
    UI.Label(VMFollow::Step(P,Id),X+315,Y+47,19,Paper,0,275);
    UI.Label(Move.Effect,X+23,Y+84,18,Paper,0,577);
    UI.Pen(X+22,Y+112,X+602,Y+112,VMChoiceUI::Edge,1);
    UI.Label(TEXT("NOW"),X+22,Y+121,16,Muted);
    UI.Label(Passive(K,Path,K.Rank),X+117,Y+119,18,Muted,0,482);
    UI.Label(TEXT("ON CLAIM"),X+22,Y+152,16,Mint);
    UI.Label(Passive(K,Path,Rank),X+117,Y+150,19,Mint,0,482);
}
}
