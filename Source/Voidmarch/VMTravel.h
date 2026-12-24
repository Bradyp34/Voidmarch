#pragma once
#include "VMData.h"

// A route has six depths. Destination IDs are permanent save data. The first
// six also describe the historical fixed itinerary used by visit formats 0-6.
namespace VMTravel
{
    struct FPlace
    {
        const TCHAR* Name;
        const TCHAR* Region;
        uint32 Tint;
        uint32 Water;
        uint32 Land;
        int32 Element;
        int32 Biome;
    };
    inline constexpr FPlace Places[]={
        {TEXT("Earth"),TEXT("Canopy outposts"),0x65E8AC,0x145083,0x56C790,VM::Toxic,0},
        {TEXT("Luna"),TEXT("Hollow highlands"),0xD4E4EE,0x546894,0xC3D3E4,VM::Void,1},
        {TEXT("Mars"),TEXT("Basalt canyons"),0xFF936A,0x8B362E,0xFC945C,VM::Heat,2},
        {TEXT("Europa"),TEXT("Glacial shelf"),0x86D6FF,0x3278A0,0xBCF9FF,VM::Cold,3},
        {TEXT("Asteroid Belt"),TEXT("Orbital refinery"),0xFFD080,0x524150,0xD39756,VM::Kinetic,4},
        {TEXT("Outer Ruins"),TEXT("Lost citadel"),0xC699FF,0x372865,0x976AD9,VM::Void,5},
        {TEXT("Deimos"),TEXT("Fractured moon"),0xF59BFF,0x471B62,0xD56DE7,VM::Void,1},
        {TEXT("Io"),TEXT("Sulfur caldera"),0xFFD449,0xA2381D,0xFFDA49,VM::Heat,2},
        {TEXT("Titan"),TEXT("Hydrocarbon tides"),0xFED589,0x5F392D,0xEBA64A,VM::Toxic,0},
        {TEXT("Neptune"),TEXT("Tempest stations"),0x63CEFF,0x123DB2,0x47BFFF,VM::Shock,3}
    };
    inline constexpr int32 Count=UE_ARRAY_COUNT(Places),Mask=(1<<Count)-1;
    inline constexpr int32 Pools[][2]={{0,1},{2,6},{3,7},{4,8},{9,9},{5,5}};
    inline constexpr int32 Stops=UE_ARRAY_COUNT(Pools);
    static_assert(Count<=16 && Stops<=7 && Stops==UE_ARRAY_COUNT(VM::Worlds));
    inline const FPlace& Place(int32 Id){return Places[FMath::Clamp(Id,0,Count-1)];}
    inline const TCHAR* Name(int32 Id){return Id>=0 && Id<Count?Places[Id].Name:TEXT("Unknown");}
    inline int32 Biome(int32 Id){return Id<0?-1:Place(Id).Biome;}
    inline int32 Element(int32 Id){return Place(Id).Element;}
    inline bool Paired(int32 Depth){return Pools[Depth][0]!=Pools[Depth][1];}
    inline FString PoolName(int32 Depth)
    {
        if(Depth<0 || Depth>=Stops) return TEXT("Unknown");
        const auto& Options=Pools[Depth];
        return Paired(Depth)?FString::Printf(TEXT("%s or %s"),Name(Options[0]),Name(Options[1])):FString(Name(Options[0]));
    }
    // No global random draws. Generate once when the captain launches, then
    // replicate and persist the complete result as one four-bit ID per stop.
    inline int32 Roll(int32 Seed)
    {
        uint32 V=uint32(Seed)+2u;
        V=(V^(V>>16))*0x7feb352du;
        V=(V^(V>>15))*0x846ca68bu;
        V^=V>>16;
        int32 Packed=0;
        for(int32 Depth=0;Depth<Stops;++Depth)
            Packed|=Pools[Depth][(V>>Depth)&1u]<<(4*Depth);
        return Packed;
    }
    inline int32 At(int32 Packed,int32 Depth)
    {
        if(Depth<0 || Depth>=Stops) return INDEX_NONE;
        return Packed?int32((uint32(Packed)>>(Depth*4))&15u):Depth;
    }
    inline bool Valid(int32 Packed)
    {
        if(uint32(Packed)>>(Stops*4)) return false;
        for(int32 Depth=0;Depth<Stops;++Depth)
        {
            const int32 Id=At(Packed,Depth);
            if(Id!=Pools[Depth][0] && Id!=Pools[Depth][1]) return false;
        }
        return true;
    }
}
