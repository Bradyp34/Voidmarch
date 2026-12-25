#pragma once
#include "CoreMinimal.h"

class AVMPilot;
class AVMState;

namespace VMEvade
{
    constexpr float WindowSeconds=.34f;
    struct FWindow
    {
        int Room=INDEX_NONE, Attacker=INDEX_NONE;
        float Begin=0;
        FVector Start=FVector::ZeroVector, Feet=FVector::ZeroVector, Attack=FVector::ZeroVector;
        bool Crouched=false, Pending=false;
    };
    struct FGift {const TCHAR* Name; const TCHAR* Detail; uint32 Tint;};
    const FGift& Info(int Op);
    void Reward(AVMPilot& P,int Attacker,FVector Start);
    void Start(AVMPilot& P);
    void Cancel(AVMPilot& P);
    void Escaped(AVMPilot& P,int Attacker,FVector Attack);
    void Resolve(AVMState& S);
    bool Armed(const AVMPilot& P);
#if !UE_BUILD_SHIPPING
    bool RewardTest(AVMPilot& P);
    bool Test(AVMPilot& P);
#endif
}
