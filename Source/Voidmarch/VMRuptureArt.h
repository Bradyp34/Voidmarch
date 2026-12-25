#pragma once

class AVMState;
struct FVMFoe;

namespace VMRupture
{
struct FVisual;
void Draw(AVMState& S,const FVMFoe& F,float Motion);
void Hide(AVMState& S);
bool WarningVisible(const AVMState& S);
#if !UE_BUILD_SHIPPING
bool TestArt(AVMState& S);
#endif
}
