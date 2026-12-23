#pragma once
#include "CoreMinimal.h"

class UVMProfile;
class AVMState;

namespace VMCheckpoint
{
    // A missing slot is a clean first launch. Recovery and blocked writes
    // return a message suitable for display in the host's lobby.
    UVMProfile* Load(FString& Notice);
    bool Save(UVMProfile* Profile,FString& Notice);

#if !UE_BUILD_SHIPPING
    bool Test();
    bool TestLegacy(AVMState& State);
#endif
}
