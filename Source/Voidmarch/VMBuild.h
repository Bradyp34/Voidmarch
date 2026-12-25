#pragma once
#include "VMSurge.h"

namespace VMBuild
{
    constexpr int32 Class=VMSurge::Count;
    constexpr int32 Nodes=21;
    constexpr int32 Refund=21;
    // The three mastery actions have their own request codes so a repeated
    // click on a newly learned leaf cannot accidentally spend another 7.
    constexpr int32 FirstMastery=22;
    int32 Mastery(const FVMKit& K,int32 Id);
    int32 Rank(const FVMKit& K,int32 Id);
    const TCHAR* MasteryName(int32 Path);
    FString MasteryEffect(int32 Path,int32 Level);
    constexpr int32 ResetPrice=30;
    constexpr int32 ExchangePrice=45;
    inline FVector2D Position(float Width,int32 Row)
    {
        const float X=Width-375+192*(Row/7-1);
        const int N=Row%7;
        if(!N) return FVector2D(X,258);
        if(N<3) return FVector2D(X+(N==1?-44:44),336);
        return FVector2D(X+(N-4.5f)*44,417);
    }
    struct FOption
    {
        FString Name,Detail,Action;
        int32 Code=0;
        bool Active=false,Ready=false;
        int Specialize=0,DisplayRank=0;
        FString Perk,PerkHelp;
    };
    int32 Tabs(const FVMKit& K);
    const TCHAR* Tab(const FVMKit& K,int32 Panel);
    int32 Tree(const FVMKit& K,int32 Panel);
    int32 Rows(const FVMRun& R,const FVMKit& K,int32 Panel);
    FOption Option(const FVMRun& R,const FVMKit& K,int32 Panel,int32 Row);
    int32 Parent(int32 Node);
    int32 Spent(int32 Mask);
    bool Has(const FVMKit& K,int32 TreeId,int32 Node);
    bool Valid(const FVMKit& K);
    void Earn(const FVMRun& R,FVMKit& K,int32 Seen);
    void Release(FVMKit& K,int32 Id);
    void Choose(AVMPilot& P,int32 Code);
    float MoveSpeed(const FVMKit& K);
    void Activate(AVMPilot& P,int32 Id,FVector At);
    bool Test();
}
