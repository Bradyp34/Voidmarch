#pragma once
#include "VMArchive.h"
#include "VMGame.h"
#include "VMReward.h"
#include "VMSurge.h"

namespace VMFinds
{
constexpr int32 FirstRelic=VMSurge::Count;
constexpr int32 FirstUpgrade=FirstRelic+UE_ARRAY_COUNT(VM::Artifacts);

// Preserve each row number and family while a find is concealed. Colors,
// names, stat values and partner art must all follow the disclosure check.
struct FEntry
{
    FString Name,Detail,Caption,First,Second,Third,Status;
    int32 Id=0;
    bool Known=false,Surge=false,Relic=false,Linked=false;
    uint32 Tint=VM::Muted;
};

inline FEntry Read(const FVMRun& R,const FVMKit& K,int32 Row)
{
    FEntry E;
    E.Surge=Row<FirstRelic;
    E.Relic=!E.Surge && Row<FirstUpgrade;
    E.Id=E.Surge?Row:E.Relic?Row-FirstRelic:Row-FirstUpgrade;
    E.Caption=E.Surge?TEXT("SURGE"):E.Relic?TEXT("RELIC"):TEXT("UPGRADE");
    E.Known=!VMArchive::Hidden(R,5,Row);
    if(!E.Known)
    {
        E.Name=TEXT("???");
        E.Detail=E.Surge?TEXT("Unknown surge"):E.Relic?TEXT("Unknown relic"):TEXT("Unknown upgrade");
        E.Caption+=TEXT("    /    UNDISCOVERED");
        E.First=E.Surge?TEXT("Claim a Surge on an expedition."):
            E.Relic?TEXT("Take a relic from a cache, crate or fabricator."):
            TEXT("Take a stat upgrade during an expedition.");
        E.Second=TEXT("Your squad logs the first pickup automatically.");
        E.Status=TEXT("Discoveries survive extraction and defeat.");
        return E;
    }
    if(E.Surge)
    {
        const auto& Power=VMSurge::Info(E.Id);
        const int32 Pair=VMSurge::Partner(E.Id);
        E.Name=Power.Name;
        E.Tint=Power.Color;
        E.Detail=FString(Power.Grade)+TEXT(" surge");
        E.Caption+=TEXT("    /    ")+FString(Power.Grade).ToUpper();
        E.First=FString(Power.Trigger)+TEXT("    /    ")+Power.Effect;
        E.Linked=!VMArchive::Hidden(R,5,Pair);
        if(E.Linked)
        {
            const auto& Partner=VMSurge::Info(Pair);
            E.Second=FString(TEXT("With "))+Partner.Name+TEXT("    /    ")+Power.Evolution;
            E.Third=FString(Partner.Name)+TEXT(" also evolves    /    ")+Partner.Evolution;
            E.Status=TEXT("Equip both in a run to evolve the pair.");
        }
        else
        {
            E.Second=TEXT("Partner undiscovered.");
            E.Status=TEXT("Collect its partner to reveal both evolutions.");
        }
    }
    else if(E.Relic)
    {
        const auto& Item=VM::Artifacts[E.Id];
        E.Name=Item.Name;
        E.Tint=Item.Color;
        E.Detail=TEXT("Relic");
        E.Caption+=TEXT("    /    PASSIVE");
        E.First=Item.Benefit;
        E.Second=TEXT("Works alongside your other relics.");
        E.Status=TEXT("Collect again on your next expedition.");
    }
    else
    {
        const VMReward::FCard Base{VMReward::EKind::Upgrade,E.Id,0,1};
        const VMReward::FCard Strong{VMReward::EKind::Upgrade,E.Id,0,2};
        E.Name=VMReward::Name(Base,K);
        E.Tint=VM::Mint;
        E.Detail=TEXT("Upgrade");
        E.Caption+=TEXT("    /    RUN STATS");
        E.First=TEXT("Standard    /    ")+VMReward::Detail(Base,K);
        E.Second=TEXT("Enhanced    /    ")+VMReward::Detail(Strong,K);
        E.Status=TEXT("Stat gains last for the expedition.");
    }
    return E;
}

template<typename TRect,typename TLabel,typename TLine,typename TDiamond>
void Draw(const FEntry& E,const FVMRun& R,float W,float H,TRect& Rect,TLabel& Label,TLine& Line,TDiamond& Diamond)
{
    constexpr uint32 Gold=VM::Gold,Muted=VM::Muted,Paper=VM::Paper;
    const float CX=(W+694)*.5f,CY=(H-323)*.5f;
    constexpr float Half=264.f;
    Rect(CX-Half,CY-155,Half*2,316,VM::Ink,.94f);
    Rect(CX-Half,CY-155,Half*2,3,E.Tint);
    const int32 Masks[]={R.SeenSurges,R.SeenRelics,R.SeenUpgrades};
    constexpr int32 Sizes[]={VMSurge::Count,UE_ARRAY_COUNT(VM::Artifacts),VMArchive::UpgradeCount};
    constexpr const TCHAR* Kinds[]={TEXT("SURGES"),TEXT("RELICS"),TEXT("UPGRADES")};
    for(int Index=0;Index<3;++Index)
    {
        const float Left=CX-244+169*Index;
        const bool Chosen=Index==(E.Surge?0:E.Relic?1:2);
        const uint32 Color=Chosen?VM::Ice:Muted;
        const int32 Total=FMath::CountBits(uint64(Masks[Index]));
        Label(Kinds[Index],Left,CY-135,16,Color,0,88);
        Label(FString::Printf(TEXT("%d / %d"),Total,Sizes[Index]),Left+148,CY-135,16,Chosen?Paper:Muted,1,57);
        Rect(Left,CY-106,148,3,0x324D60);
        if(Total) Rect(Left,CY-106,148.f*Total/Sizes[Index],3,Color);
    }
    const float Mid=CY+11;
    auto Unknown=[&](float X)
    {
        for(int D:{-1,1}) for(int V:{-1,1}) Line(X,Mid-58*D,X+52*V,Mid,Muted,2,.65f);
        Label(TEXT("?"),X,Mid-32,53,Muted,.5f);
    };
    if(!E.Known)
    {
        Unknown(CX);
        Label(TEXT("UNDISCOVERED"),CX,CY+103,17,Muted,.5f);
        return;
    }
    if(E.Surge)
    {
        Line(CX-63,Mid,CX+63,Mid,E.Linked?Gold:Muted,2);
        Diamond(CX,Mid,8,E.Linked?Gold:Muted);
        VMSurge::Glyph(E.Id,E.Linked,CX-132,Mid,2.f,Line,Diamond);
        Label(E.Name,CX-132,CY+103,20,E.Tint,.5f,224);
        if(E.Linked)
        {
            const int32 Pair=VMSurge::Partner(E.Id);
            VMSurge::Glyph(Pair,true,CX+132,Mid,2.f,Line,Diamond);
            Label(VMSurge::Info(Pair).Name,CX+132,CY+103,20,VMSurge::Info(Pair).Color,.5f,224);
        }
        else
        {
            Unknown(CX+132);
            Label(TEXT("Unknown partner"),CX+132,CY+103,19,Muted,.5f,224);
        }
    }
    else
    {
        // A cut crystal and chevrons use the same shapes as the reward cards.
        for(int D:{-1,1})
        {
            if(E.Relic)
            {
                for(int V:{-1,1}) Line(CX,Mid+52*V,CX+43*D,Mid+26*V,E.Tint,5);
                Line(CX+43*D,Mid-26,CX+43*D,Mid+26,E.Tint,5);
                Line(CX+43*D,Mid-26,CX,Mid,E.Tint,5);
            }
            else for(int V:{-1,0,1}) Line(CX,Mid+V*32-15,CX+38*D,Mid+V*32+6,E.Tint,8);
        }
        if(E.Relic)
        {
            Line(CX,Mid,CX,Mid+52,E.Tint,5);
            Diamond(CX,Mid-24,9,E.Tint);
        }
        Label(E.Name,CX,CY+103,21,E.Tint,.5f,372);
    }
}
}
