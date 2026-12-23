#pragma once

#include "VMGame.h"

namespace VMConversion
{
enum EMode : int32 {Stock, Bank, Fork, Delay};
constexpr float PairTime=2.4f, Fuse=.35f;
constexpr int32 Mark=4;
constexpr float Range=10000.f;
int Option(const FVMRun& R,int Row);
const TCHAR* Name(int Id);
const TCHAR* Benefit(int Id);
const TCHAR* Cost(int Id);
uint32 Color(int Id);
bool Hidden(const FVMRun& R,int Id);
void Equip(AVMPilot& P,int Value);
void ClearPrime(AVMPilot& P);
void Reset(AVMPilot& P);
void Step(AVMPilot& P,float Dt);
bool Preview(const AVMPilot& P,FVector& Bounce,FVector& End,bool& HitsFoe,bool* Weak=nullptr);

// Shared hit volumes keep the projected bank and the authoritative shot aligned.
float Sphere(const FVector& Start,const FVector& D,const FVector& Center,float Radius);
float Intersect(const FVMFoe& F,const FVMCreature& Model,const FVector& Start,
    const FVector& Ray,float Extra,float& Weak);

struct FShot
{
    int32 Foe=INDEX_NONE,PrimaryLane=MAX_int32;
    float Distance=Range;
    FVector Impact=FVector::ZeroVector;
    bool Weak=false;
    void Record(int Lane,int Index,float Travel,const FVector& Point,bool Critical);
    void Resolve(AVMPilot& P) const;
};
bool Bounce(AVMPilot& P,const FVector& Direction,float Distance,const FVector& Normal,int& WeakContact);

#if !UE_BUILD_SHIPPING
int BonusHits();
bool Test(AVMState& S,AVMPilot& P);
void NetCheck(AVMState& S);
#endif
}
