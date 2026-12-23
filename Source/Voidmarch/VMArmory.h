#pragma once
#include "CoreMinimal.h"

class AVMPilot;
struct FVMRun;
struct FVMKit;

namespace VMArmory
{
    // Panel indices 0..4 also index the overview's five buttons. Only
    // canonical item IDs, never filtered row positions, cross the network.
    enum EPanel { Gun, Blade, Ordnance, Active, Passive, Overview };
    inline constexpr const TCHAR* Slots[]={TEXT("Gun"),TEXT("Melee"),TEXT("Ordnance"),TEXT("Active"),TEXT("Passive")};
    int Count(const FVMRun& R,const FVMKit& K,int Panel);
    int Item(const FVMRun& R,const FVMKit& K,int Panel,int Row);
    int Worn(const FVMKit& K,int Panel);
    using FExtras=TArray<int,TInlineAllocator<8>>;
    FExtras Extras(const FVMRun& R);
    bool Available(const FVMRun& R,const FVMKit& K,int Panel,int Id);
    void Open(AVMPilot& P,int Slot);
    bool Back(AVMPilot& P);
    int Hit(int Panel,FVector2D Pos);
    inline int Spacing(int Panel) {return Panel==Overview?93:Panel==Active || Panel==Passive?140:52;}
    inline bool BackHit(FVector2D Pos) {return Pos.X>=48 && Pos.X<=211 && Pos.Y>=149 && Pos.Y<186;}
#if !UE_BUILD_SHIPPING
    bool Test();
#endif
}
