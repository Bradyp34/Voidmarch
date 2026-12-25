#pragma once
#include "VMGame.h"
#include "VMBuild.h"
#include "VMInterface.h"
#include "VMObjective.h"

namespace VMMastery
{
inline bool Practice(const AVMState& S)
{
#if UE_BUILD_SHIPPING
    return false;
#else
    static const bool Enabled=FParse::Param(FCommandLine::Get(),TEXT("VMMasteryTour"));
    return Enabled && VMObjective::Tour(&S);
#endif
}

inline void Prepare(AVMState& S,int World)
{
    auto& R=S.Run;
    R.VisitVersion=FVMRun::CurrentVisit;
    R.Itinerary=VMTravel::Roll(R.Seed);
    R.ChoiceBits=2<<2;
    S.SetRoom(4,3,false);
    S.Pending=S.OpeningBudget=R.Remaining=0;
    R.Stage=VM::Gate;
    const int Tree=World<3?VMBuild::Class:int(VMSurge::Spool);
    for(auto* P:S.Team())
    {
        auto& K=P->Kit;
        if(World<3){K.Path=0; K.Rank=3; K.Evolution=1;}
        else K.Surges=K.SurgeBank=1<<VMSurge::Spool;
        K.Growth.Init(0,VMBuild::Class+1);
        K.Growth[Tree]=(1<<0)|(1<<1)|(1<<3)|(1<<7)|(1<<8)|(1<<11)|(1<<14)|(1<<15)|(1<<18);
        K.Insights=17;
        K.Claimed=true;
        K.Money=200;
        VMBuild::Choose(*P,Tree*32+VMBuild::FirstMastery+World%3);
        P->SetActorLocation(S.Level.Stations[2]-FVector(148,0,-92),false,nullptr,ETeleportType::TeleportPhysics);
    }
    S.ForceNetUpdate();
}

inline uint32 PracticeColor(int World)
{
    constexpr uint32 Colors[]={0xFFB14D,0x60C8FF,0x72FFD1};
    return Colors[World%3];
}

template<class B,class L,class T>
void PracticePanel(int World,float W,float H,const B& UI,const L& Line,const T& Label)
{
    using namespace VM;
    const float X=(W+694)*.5f-304,Y=H*.5f-220;
    const int Path=World%3+1;
    const uint32 Tone=PracticeColor(World);
    UI.Panel(X,Y,608,440,Tone,Line);
    Label(World<3?TEXT("CLASS MASTERY"):TEXT("ARC SPOOL MASTERY"),X+24,Y+22,17,Tone);
    Label(VMBuild::MasteryName(Path),X+24,Y+53,34,Paper,0,555);
    Label(World<3?TEXT("Use your active ability to trigger this power."):
        TEXT("Shoot enemy eyes. Every third hit triggers Arc spool."),X+24,Y+104,20,Paper,0,558);
    for(int I=0;I<2;++I)
    {
        const float Top=Y+156+I*97;
        UI.Plate(X+20,Top,568,86,UI.Contrast?0:0x292D47,VMUI::Deep,11);
        UI.Gem(X+45,Top+23,8,Tone,!I);
        Label(I?TEXT("RANK 2"):TEXT("RANK 1"),X+65,Top+11,18,Tone);
        Label(I?TEXT("10 insight"):TEXT("Equipped"),X+564,Top+11,18,I?Gold:Mint,1);
        Label(VMBuild::MasteryEffect(Path,I+1),X+40,Top+46,19,Paper,0,526);
    }
    Label(TEXT("Open the tree in your bag and select the mastered"),X+25,Y+359,19,Paper,0,556);
    Label(TEXT("perk to upgrade it. Reset the tree to try another."),X+25,Y+389,19,Paper,0,556);
}
}
