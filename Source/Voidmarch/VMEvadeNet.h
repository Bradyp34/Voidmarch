#pragma once

#if !UE_BUILD_SHIPPING
class AVMState;
class AVMPilot;

namespace VMEvade
{
    void NetCheck(AVMState& S,AVMPilot& Captain,AVMPilot& Guest);
}
#endif
