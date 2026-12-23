#pragma once
#include "CoreMinimal.h"

// Internal validation for LAN endpoints and the developer launch shortcut.
struct FVMLan
{
    int32 Octets[4]={192,168,1,1};
    bool Allowed() const
    {
        for(int32 N:Octets) if(N<0 || N>255) return false;
        return Octets[0]==10 || Octets[0]==127 ||
            (Octets[0]==172 && Octets[1]>=16 && Octets[1]<=31) ||
            (Octets[0]==192 && Octets[1]==168) ||
            (Octets[0]==169 && Octets[1]==254);
    }
    FString Address() const
    {
        return FString::Printf(TEXT("%d.%d.%d.%d"),Octets[0],Octets[1],Octets[2],Octets[3]);
    }
};
