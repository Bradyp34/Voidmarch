#include "VMLink.h"
#include "VMGame.h"
#include "VMLinkFX.h"
#include "VMObjective.h"
#include "VMRange.h"
#include "VMReaction.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"

namespace VMLink
{
namespace
{
struct FLink
{
    const TCHAR *Title,*Description;
    int32 Gun,Power;
    float Direct,Splash,Range;
    int32 Limit;
};
constexpr FLink Links[]={
    {TEXT("Hammerfall"),TEXT("Deal a heavy hit and push nearby foes away."),0,0,220,90,450,4},
    {TEXT("Storm relay"),TEXT("Chain lightning to four more enemies."),14,1,135,130,760,5},
    {TEXT("Firestorm"),TEXT("Ignite up to six enemies in a 6 m blast."),21,2,155,120,600,6},
    {TEXT("Whiteout"),TEXT("Freeze up to four foes for 2 s. Bosses thaw faster."),17,8,125,85,480,4},
    {TEXT("Leech bloom"),TEXT("Spread poison and gain up to 18 shield."),20,4,155,95,500,3},
    {TEXT("Singularity"),TEXT("Pull nearby foes into a 7 m void blast."),12,5,155,115,700,6}
};
static_assert(UE_ARRAY_COUNT(Links)==UE_ARRAY_COUNT(VM::Elements));

int32 Partner(const FVMKit& K,int Slot)
{
    return Slot==1?K.Power:Slot==2?K.Blade:K.Op*2+K.Alt;
}
bool Live(const AVMPilot& P)
{
    return P.State && P.Kit.HP>0 && P.State->Run.Stage==VM::Fight &&
        P.State->Run.WaveBand>0 && P.State->Run.Countdown<=0 && !VMRange::Active(*P.State);
}
FVector Center(const FVMFoe& F)
{
    return F.Pos+FVector(0,0,(F.Type==0?42:100)*F.Size());
}
void Sound(AVMPilot& P,int Cue,int E)
{
    AVMState* S=P.State;
    if(!P.IsLocallyControlled() || !S || !S->LinkSounds.IsValidIndex(Cue) || !S->LinkSounds[Cue]) return;
    constexpr float Pitch[]={.90f,1.22f,1.f,1.12f,.97f,.82f};
    UGameplayStatics::PlaySound2D(S,S->LinkSounds[Cue],P.Volume*(Cue?.55f:.44f),Pitch[E]);
}
}

const TCHAR* Name(int32 E){return uint32(E)<UE_ARRAY_COUNT(Links)?Links[E].Title:TEXT("");}
const TCHAR* Detail(int32 E){return uint32(E)<UE_ARRAY_COUNT(Links)?Links[E].Description:TEXT("");}

bool Practice(const AVMState& S)
{
    static const bool Enabled=FParse::Param(FCommandLine::Get(),TEXT("VMLinkTour"));
    return Enabled && VMObjective::Tour(&S);
}
void Equip(FVMKit& K,int32 E)
{
    if(uint32(E)>=UE_ARRAY_COUNT(Links)) return;
    K.Gun=Links[E].Gun;
    K.Power=Links[E].Power;
    K.Tier=1;
    K.Mod=0;
    FRandomStream Random(74802+E);
    K.GunRoll=FVMRoll::Make(Random,VMGear::Firearm,K.Gun,1);
    K.PowerRoll={};
    K.Ammo=K.MaxAmmo();
}

int32 Mask(const FVMKit& K)
{
    // The two matching slots must include a found item. A third,
    // unrelated roll never turns on a starter pair.
    const int E=K.Arm().Element;
    int Result=0;
    for(int I=1;I<=3;++I)
    {
        const bool Found=K.GunRoll.Level>0 || (I==1 && K.PowerRoll.Level>0) || (I==2 && K.BladeRoll.Level>0);
        if(Found && VMReaction::Element(K,I)==E) Result|=1<<I;
    }
    return Result;
}
int32 Element(const FVMKit& K){return Mask(K)?K.Arm().Element:INDEX_NONE;}
float Rest(const AVMPilot& P)
{
    return Live(P) && P.LinkCharge.Room==P.State->Run.Serial?P.LinkCharge.Rest:0.f;
}
bool Charged(const AVMPilot& P)
{
    const auto& C=P.LinkCharge;
    return C.Slot>=1 && C.Slot<=3 && Live(P) && C.Room==P.State->Run.Serial &&
        C.Gun==P.Kit.Gun && C.Partner==Partner(P.Kit,C.Slot) && (Mask(P.Kit)&(1<<C.Slot));
}
void Disarm(AVMPilot& P)
{
    // A quick swap cannot bypass the lockout after a hit.
    if(P.LinkCharge.Slot!=INDEX_NONE) P.LinkCharge={};
}
void Tick(AVMPilot& P,float Dt)
{
    auto& C=P.LinkCharge;
    if(!P.HasAuthority() || C.Room==INDEX_NONE) return;
    if(!Live(P) || C.Room!=P.State->Run.Serial || (C.Slot!=INDEX_NONE && !Charged(P))) C={};
    else if(C.Rest>0 && (C.Rest-=Dt)<=0) C={};
}
void Arm(AVMPilot& P,int32 Slot)
{
    if(!P.HasAuthority() || !Live(P) || Slot<1 || Slot>3 || P.Proc || Rest(P)>0 ||
        Charged(P) || !(Mask(P.Kit)&(1<<Slot))) return;
#if !UE_BUILD_SHIPPING
    static const bool Plain=FParse::Param(FCommandLine::Get(),TEXT("VMLinkPilot")) &&
        FParse::Param(FCommandLine::Get(),TEXT("VMNoLinks"));
    if(Plain && P.State->Test && P.GetNetMode()==NM_Standalone) return;
#endif
    auto& C=P.LinkCharge;
    C.Room=P.State->Run.Serial;
    C.Gun=P.Kit.Gun;
    C.Slot=Slot;
    C.Partner=Partner(P.Kit,Slot);
    C.Rest=0;
    Sound(P,0,P.Kit.Arm().Element);
    P.ForceNetUpdate();
}

void Hit(AVMPilot& P,int32 Index)
{
    if(!P.HasAuthority() || P.Proc || P.IsMelee || !Charged(P) || !P.State->Foes.IsValidIndex(Index)) return;
    auto& S=*P.State;
    const int E=P.Kit.Arm().Element;
    const auto& Spec=Links[E];
    const float Strength=P.Kit.Strength();
    const FVector At=Center(S.Foes[Index]);
    // Spend the charge before any damage can invoke another weapon effect.
    auto& C=P.LinkCharge;
    C={};
    C.Room=S.Run.Serial;
    C.Rest=Cooldown;
    TGuardValue<bool> Secondary(P.Proc,true);
    TGuardValue<EVMSource> Source(P.DamageSource,EVMSource::Effects);
    TArray<int,TInlineAllocator<6>> Hits;
    FVector From=At;
    int Next=Index,Leeches=0;
    [[maybe_unused]] const int Before=P.Kit.DamageDone;
    while(Next!=INDEX_NONE)
    {
        const int I=Next;
        Hits.Add(I);
        auto& F=S.Foes[I];
        // The initial bullet can kill. Its impact still anchors the blast.
        if(F.HP>0)
        {
            const FVector Pos=Center(F);
            if(E==VM::Shock && I!=Index)
            {
                S.FX(From,Pos,VM::Tints[E],0,-1);
                From=Pos;
            }
            if(E==VM::Cold && F.ControlLock<=0)
            {
                F.Freeze=FMath::Max(F.Freeze,F.Boss?.5f:2.f);
                F.ControlLock=F.Freeze+(F.Boss?6.f:2.5f);
                F.Interrupt();
            }
            if(!F.Boss && !F.Vaulting() && F.Perch==INDEX_NONE)
            {
                if(E==VM::Kinetic)
                    F.RecoilTravel=(I==Index?Pos-P.Origin():Pos-At).GetSafeNormal2D()*265.;
                if(E==VM::Void)
                {
                    const FVector In=At-Pos;
                    if(In.Size2D()>100.) F.RecoilTravel=In.GetSafeNormal2D()*(In.Size2D()-100.)*.86;
                }
            }
            S.DamageFoe(I,(I==Index?Spec.Direct:Spec.Splash)*Strength,E,&P);
            if(E==VM::Toxic) ++Leeches;
            if(E==VM::Heat && F.HP>0)
            {
                F.BurnDamage=FMath::Max(F.BurnDamage,9.f*Strength);
                F.Burn=FMath::Max(F.Burn,3.5f);
            }
        }
        if(Hits.Num()>=Spec.Limit) break;
        Next=INDEX_NONE;
        double Best=FMath::Square(Spec.Range);
        for(int J=0;J<S.Foes.Num();++J)
        {
            const auto& Other=S.Foes[J];
            if(Other.HP<=0 || Hits.Contains(J)) continue;
            const FVector To=Center(Other);
            const double D=FVector::DistSquared(From,To);
            if(D>Best || !S.Clear(From,To)) continue;
            Next=J;
            Best=D;
        }
    }
    if(Leeches) P.Kit.Shield(6.f*Leeches);
    S.LinkImpact(&P,S.Run.Serial,uint8(E),At,From);
    P.ForceNetUpdate();
#if !UE_BUILD_SHIPPING
    if(S.Test) UE_LOG(LogTemp,Display,TEXT("VM LINK HIT element=%d gun=%d room=%d damage=%d targets=%d"),
        E,P.Kit.Gun,S.Run.Serial,P.Kit.DamageDone-Before,Hits.Num());
#endif
}
}

void AVMPilot::OnRep_LinkCharge(const FVMLinkCharge& Previous)
{
    if((Previous.Slot==INDEX_NONE || Previous.Room!=LinkCharge.Room) && VMLink::Charged(*this))
        VMLink::Sound(*this,0,Kit.Arm().Element);
}

void AVMState::LinkImpact_Implementation(AVMPilot* Shooter,int32 Room,uint8 Element,
    FVector_NetQuantize10 At,FVector_NetQuantize10 End)
{
    if(Room!=Run.Serial || !IsValid(Shooter) || Element>VM::Void) return;
    ++Shooter->LinkBursts;
    VMLink::Sound(*Shooter,1,Element);
    VMLinkFX::Spawn(*this,Element,At,End);
}
