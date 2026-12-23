#pragma once
#include "CoreMinimal.h"

namespace VMGuide
{
    struct FEntry { FString A,B,C; };

    // Book and Slot are Archive row indices, not inventory IDs. The HUD
    // checks secret visibility before requesting either the name or copy.
    FString Title(int Book,int Slot);
    FEntry Equipment(int Panel,int Id);
    FEntry Describe(int Book,int Slot);
    bool Test();
}
