#pragma once
#include "CoreMinimal.h"

// Both pointer input and painting use the same centred 1440 x 810 space.
// Public rooms follow the fixed controls, so a new arrival never shifts
// the number pad under a player midway through entering an invite.
namespace VMLobbyLayout
{
    constexpr int Visible=6;
    constexpr int Refresh=0,Back=1,Paste=2,Key1=3,Clear=12,Key0=13,Erase=14,Join=15,Room=16;
    constexpr int Continue=3,HostBack=4,Copy=5,Regenerate=6;

    struct FArea
    {
        float X,Y,W,H;
        bool Contains(FVector2D At) const {return At.X>=X && At.X<X+W && At.Y>=Y && At.Y<Y+H;}
    };
    constexpr FArea InviteField{894,241,464,67};
    constexpr FArea ReturnButton{52,720,152,50};
    constexpr FArea Primary{894,597,464,64};
    constexpr FArea JoinArea(int Slot,int First)
    {
        if(Slot==Refresh) return {652,181,160,43};
        if(Slot==Back) return ReturnButton;
        if(Slot==Paste) return {1228,181,130,43};
        if(Slot==Join) return Primary;
        if(Slot>=Room) return {80,254.f+(Slot-Room-First)*68.f,724,60};
        return {894.f+((Slot-Key1)%3)*157.f,325.f+((Slot-Key1)/3)*66.f,150,58};
    }
    constexpr FArea HostArea(int Slot)
    {
        if(Slot==Continue) return Primary;
        if(Slot==HostBack) return ReturnButton;
        if(Slot==Copy) return {894,399,226,54};
        if(Slot==Regenerate) return {1132,399,226,54};
        return {80,247.f+Slot*118.f,734,106};
    }
    inline int Hit(bool IsHost,bool HasCode,FVector2D At,int First,int Rooms)
    {
        if(IsHost)
        {
            for(int I=0;I<(HasCode?7:5);++I)
                if(HostArea(I).Contains(At)) return I;
        }
        else
        {
            if(InviteField.Contains(At)) return Key1;
            First=FMath::Clamp(First,0,FMath::Max(0,Rooms-Visible));
            for(int I=0;I<Room;++I)
                if(JoinArea(I,First).Contains(At)) return I;
            for(int I=First;I<FMath::Min(First+Visible,Rooms);++I)
                if(JoinArea(Room+I,First).Contains(At)) return Room+I;
        }
        return INDEX_NONE;
    }

    inline int Scroll(int First,int Selected,int Rooms,int Wheel)
    {
        if(Wheel) First+=Wheel;
        else if(Selected>=Room)
            First=FMath::Clamp(First,Selected-Room-Visible+1,Selected-Room);
        return FMath::Clamp(First,0,FMath::Max(0,Rooms-Visible));
    }
    inline int Move(bool IsHost,bool HasCode,int Selected,int DX,int DY,int First,int Rooms)
    {
        if(!DX && !DY) return Selected;
        if(IsHost)
        {
            if(Selected<=2)
            {
                if(DX) return HasCode && Selected!=2?Copy:Continue;
                return Selected==0 && DY<0?HostBack:Selected+DY;
            }
            if(Selected==HostBack) return DX || DY<0?Continue:0;
            if(Selected==Continue)
            {
                if(DX<0) return 2;
                if(DY>0) return HostBack;
                return HasCode?Copy:2;
            }
            if(DY) return DY<0?1:Continue;
            if(Selected==Copy) return DX<0?1:Regenerate;
            return DX<0?Copy:1;
        }
        const int Entry=Rooms?Room+FMath::Clamp(First,0,Rooms-1):Refresh;
        if(Selected==Refresh) return DX?Paste:(DY<0 || !Rooms?Back:Entry);
        if(Selected==Back) return DX?Join:(DY<0 && Rooms?Room+Rooms-1:Refresh);
        if(Selected>=Room)
        {
            if(DX) return Key1+3*FMath::Clamp(Selected-Room-First-1,0,3)+(DX<0?2:0);
            if(Selected==Room && DY<0) return Refresh;
            if(Selected>=Room+Rooms-1 && DY>0) return Back;
            return Selected+DY;
        }
        if(Selected==Paste) return DX?Refresh:DY<0?Join:Key1;
        if(Selected==Join) return DX?Back:DY<0?Key0:Paste;
        const int Column=(Selected-Key1)%3;
        if(DX)
        {
            if(Column==0 && DX<0) return Entry;
            if(Column==2 && DX>0) return Refresh;
            return Selected+DX;
        }
        if(DY<0 && Selected<Key1+3) return Paste;
        if(DY>0 && Selected>=Clear) return Join;
        return Selected+3*DY;
    }
}
