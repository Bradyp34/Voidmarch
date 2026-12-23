#pragma once
#include "VMLan.h"

namespace VM
{
    inline bool ParseAddress(FVMLan& Out,const FString& Raw)
    {
        TArray<FString> Parts;
        if(Raw.Len()>15 || Raw.ParseIntoArray(Parts,TEXT("."),false)!=4) return false;
        FVMLan Parsed;
        for(int32 I=0;I<4;++I)
        {
            const auto& Part=Parts[I];
            if(Part.IsEmpty() || Part.Len()>3) return false;
            for(TCHAR C:Part) if(C<'0' || C>'9') return false;
            Parsed.Octets[I]=FCString::Atoi(*Part);
        }
        if(!Parsed.Allowed()) return false;
        Out=Parsed;
        return true;
    }
}
