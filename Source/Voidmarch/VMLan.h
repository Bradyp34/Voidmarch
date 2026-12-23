#pragma once
#include "CoreMinimal.h"

// A direct connect address is composed only from four decimal octets.
// No hostnames, URLs, commands, switches or arbitrary travel options.
struct FVMLan
{
    int32 Octets[4]={192,168,1,1};
    int32 Digits=0;
    float Repeat=0;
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
    void Type(int32 Index,int32 Digit)
    {
        if(Index<0 || Index>=4 || Digit<0 || Digit>9) return;
        const int32 N=(Digits?Octets[Index]*10:0)+Digit;
        if(N>255 || Digits>=3) {Digits=1; Octets[Index]=Digit;}
        else {++Digits; Octets[Index]=N;}
    }
    void Step(int32 Index,int32 Delta)
    {
        if(Index>=0 && Index<4) Octets[Index]=(Octets[Index]+256+Delta)%256;
        Digits=0;
    }
};
