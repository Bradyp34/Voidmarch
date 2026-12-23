#pragma once

#include "CoreMinimal.h"

// Breed is independent of the chassis. A host can replay a room without
// changing its collision masks, ranged quota or the boss's phase sequence.
namespace VMBeast
{
    enum EBreed : uint8
    {
        Native, Hookjaw, Firepod, Stinger, Razorwing,
        Borer, Bellmaw, Ironhorn, Kilnback,
        Glassray, Seedmother, Loom, Lifebloom, Count
    };
    struct FSpec
    {
        const TCHAR* Name;
        uint32 Light;
        float HP;
        float Travel;
        float Cooldown;
        float Orbit;
    };
    constexpr FSpec Roster[]={
        {TEXT(""),           0,        1,     1,     1,   1240},
        {TEXT("Hookjaw"),    0xFFF477, 1.08f, 1.07f, .85f,   0},
        {TEXT("Firepod"),    0xFF4B1D, 1.22f, .88f,  1.13f,  0},
        {TEXT("Stinger"),    0xBCFF41, 1,     1,     1.14f,  0},
        {TEXT("Razorwing"),  0x4BEBFF, 1,     1.25f, .81f,   0},
        {TEXT("Borer"),      0xFFAD27, 1.20f, .92f,  .94f,   0},
        {TEXT("Bellmaw"),    0xDF6AFF, 1.06f, .86f,  1.12f,  0},
        {TEXT("Ironhorn"),   0xFF4938, 1.11f, 1.22f, 1,      0},
        {TEXT("Kilnback"),   0xFF8935, 1.16f, .8f,   1.15f,  0},
        {TEXT("Glassray"),   0x4AFBFF, 1,     1.14f, 1.10f, 1810},
        {TEXT("Seedmother"), 0xEEFF51, 1.21f, .75f,  1.16f, 1440},
        {TEXT("Loom"),       0xFC61C9, 1.08f, 1.23f, .91f,   930},
        {TEXT("Lifebloom"),  0x38FFA2, 1,     .94f,  1.21f, 1660}
    };
    static_assert(UE_ARRAY_COUNT(Roster)==Count);

    inline const FSpec& Info(uint8 Breed){return Roster[Breed<Count?Breed:0];}
}
