#pragma once
#include "CoreMinimal.h"

class AVMState;
class AVMPilot;
struct FVMFoe;
struct FVMRun;
struct FVMPuppet;

namespace VMCrown
{
enum ECrown:int32 {Ember,Storm,Rime,Briar,Eclipse,Bastion,Count};
enum EAction:int32 {Kill,Eye,Dash,Melee,Cast,Reload};
enum EEvent:int32 {Prepare,Release,Shatter,Taken,Proc,Frosted};
struct FInfo
{
    const TCHAR* Name;
    uint32 Tint;
    float Radius;
    const TCHAR* Danger;
    const TCHAR* Power;
    EAction Action;
    float Cooldown;
};
const FInfo& Info(int32 Id);
constexpr float CastSeconds=1.65f,SecondBoltSeconds=1.f;
int32 Offer(const FVMRun& R,int32 Leg,int32 Route);
int32 Active(const AVMState& S);
float Now(const AVMState& S);
bool Practice(const AVMState& S);
void Equip(const FVMRun& R,FVMFoe& F,int32 Index);
void Tick(AVMState& S,FVMFoe& F,float Dt);
void Break(AVMState& S,FVMFoe& F,AVMPilot& P);
void Use(AVMPilot& P,EAction Action,int32 Contact=INDEX_NONE);
void Visual(AVMState& S,FVMPuppet& Puppet,const FVMFoe& F,float Dt);
#if !UE_BUILD_SHIPPING
bool Test(AVMPilot& P);
bool TestPower(AVMPilot& P);
bool TestArt(AVMState& S);
bool TestCombat(AVMPilot& P);
void NetCheck(AVMState& S,AVMPilot& Captain,AVMPilot& Guest);
#endif
}
