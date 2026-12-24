#include "VMWeaponTrait.h"
#if !UE_BUILD_SHIPPING
#include "VMGame.h"
#include "VMWeaponTraitFX.h"
#include "GameFramework/CharacterMovementComponent.h"

bool VMWeaponTrait::Test(AVMState& S,AVMPilot& P)
{
    if(!S.Test || S.GetNetMode()!=NM_Standalone || !P.HasAuthority()) return false;
    TGuardValue<FVMKit> Kit(P.Kit,FVMKit());
    TGuardValue<FVMRun> Run(S.Run,FVMRun());
    TGuardValue<FVMLevel> Level(S.Level,FVMLevel());
    TGuardValue<TArray<FVMFoe>> Foes(S.Foes,{});
    TGuardValue<VMHit::FQueue> Queue(P.HitQueue,{});
    TGuardValue<float> Volume(P.Volume,0),Mark(P.HitMark,0),Shown(P.ShownDamage,0),Buff(P.Buff,0);
    TGuardValue<float> Dash(P.DashCooldown,3),Skill(P.Skill,10),FlashTime(P.TraitFlash,0);
    TGuardValue<int32> Bursts(P.TraitPulses,0);
    TGuardValue<bool> Crit(P.Crit,false),Secondary(P.Proc,false),Blade(P.IsMelee,false),Ads(P.Scoped,false);
    auto* Move=P.GetCharacterMovement();
    TGuardValue<FVector> Velocity(Move->Velocity,FVector::ZeroVector);
    TGuardValue<TEnumAsByte<EMovementMode>> Mode(Move->MovementMode,MOVE_Walking);
    S.Run.Stage=VM::Fight;
    S.Run.Serial=100;
    const FVector Here=P.GetActorLocation();
    int Errors=0,Checks=0;
    auto Check=[&](bool Pass,const TCHAR* What){
        ++Checks;
        if(!Pass)
        {
            ++Errors;
            UE_LOG(LogTemp,Error,TEXT("VM TRAIT FAIL gun=%d %s"),P.Kit.Gun,What);
        }
    };
    constexpr float Life=5000;
    FRandomStream Roll(71001);
    auto Set=[&](int Gun)
    {
        Reset(P);
        P.TraitPulses=0;
        P.Kit.Gun=Gun;
        P.Kit.GunRoll=FVMRoll::Make(Roll,VMGear::Firearm,Gun,1);
        P.Kit.Ammo=0;
        P.Kit.Tier=1;
        P.DashCooldown=3;
        P.Skill=10;
        S.Level.Solids.Reset();
        S.Foes.Reset();
        const auto& Spec=Info(Gun);
        for(int I=0;I<8;++I)
        {
            auto& F=S.Foes.AddDefaulted_GetRef();
            F.Pos=Here+FVector(Spec.Trigger==ETrigger::Far?1100:600,I*43,0);
            F.HP=F.MaxHP=Life;
        }
        P.Scoped=Spec.Trigger==ETrigger::Aimed;
        Move->MovementMode=Spec.Trigger==ETrigger::Air?MOVE_Falling:MOVE_Walking;
        Move->Velocity=Spec.Trigger==ETrigger::Moving?FVector(300,0,0):FVector::ZeroVector;
    };
    TSet<FString> Names,Rules;
    for(int I=0;I<int(UE_ARRAY_COUNT(VM::Guns));++I)
    {
        Set(I);
        const auto& Def=Info(I);
        Names.Add(Def.Name);
        Rules.Add(Def.Rule);
        Check(FCString::Strlen(Def.Rule)<=58 && FCString::Strlen(Def.Name)<=17 && Def.Need>=1,TEXT("labels"));
        Check(Enabled(P) && Def.Element==P.Kit.Arm().Element,TEXT("gun and effect"));
        const bool Switch=Def.Trigger==ETrigger::Switch;
        for(int N=0;N<Def.Need;++N)
        {
            Check(!P.TraitPulses && Hits(P)==N,TEXT("early charge"));
            Record(P,Switch?N%2:0,Def.Trigger==ETrigger::Eye);
        }
        Check(P.TraitPulses==1 && !Hits(P) && Flash(P)>0 && !P.Proc,TEXT("single payoff"));
        const auto& Primary=S.Foes[0];
        const auto& Next=S.Foes[1];
        int Hurt=0;
        for(const auto& F:S.Foes) Hurt+=F.HP<Life;
        Check(Hurt==(Def.Damage>0?Def.Limit:0),TEXT("damage cap"));
        switch(Def.Effect)
        {
        case EEffect::Burst: Check(Primary.HP<Life && Next.HP<Life,TEXT("blast")); break;
        case EEffect::Chain: Check(Primary.HP==Life && Next.HP<Life,TEXT("other targets")); break;
        case EEffect::Pin: Check(Primary.RootTime==Def.Control && !Primary.Freeze,TEXT("root")); break;
        case EEffect::Pull: Check(Next.RecoilTravel.Y<0,TEXT("pull")); break;
        case EEffect::Shove: Check(Primary.RecoilTravel.X>0,TEXT("shove")); break;
        case EEffect::Freeze: Check(Primary.Freeze==Def.Control && !Primary.RootTime,TEXT("freeze")); break;
        case EEffect::Strike: Check(Life-Primary.HP==Def.Damage,TEXT("precision")); break;
        case EEffect::Supply:
            Check(P.Kit.Ammo==(I==13?4:I==19?6:3) && P.DashCooldown==(I==13?0:I==19?2:3) &&
                P.Skill==(I==21?8:10),TEXT("ammo and cooldown"));
            break;
        }
        Tick(P,.8f);
        Check(!Flash(P),TEXT("flash expiry"));
    }
    Check(Names.Num()==24 && Rules.Num()==24,TEXT("distinct cards"));
    Set(0);
    P.Kit.GunRoll={};
    Record(P,0,false);
    Check(!Enabled(P) && !Hits(P),TEXT("plain equipment"));
    Set(0);
    S.Run.Stage=VM::Base;
    Record(P,0,false);
    S.Run.Stage=VM::Fight;
    P.Proc=true; Record(P,0,true); P.Proc=false;
    P.IsMelee=true; Record(P,0,false); P.IsMelee=false;
    Record(P,-1,false); Record(P,8,true);
    Check(!Hits(P),TEXT("base, secondary, melee or invalid target"));
    Record(P,0,false); P.Kit.HP=0; Tick(P,0); P.Kit.HP=140;
    Check(!Hits(P),TEXT("death reset"));
    Record(P,0,false); ++S.Run.Serial; Tick(P,0);
    Check(!Hits(P),TEXT("room reset"));
    Record(P,0,false); P.Kit.Gun=2; Tick(P,0); P.Kit.Gun=0;
    Check(!Hits(P),TEXT("swap reset"));
    S.Level.Solids.Add(FBox(Here+FVector(570,12,-50),Here+FVector(640,28,150)));
    for(int I=0;I<5;++I) Record(P,0,false);
    Check(S.Foes[0].HP==Life-65 && S.Foes[1].HP==Life,TEXT("cover"));
    Set(3); Record(P,0,false); Record(P,1,false);
    Check(Hits(P)==1,TEXT("focus changes"));
    Record(P,1,false); ++S.Foes[1].Reinforcement; Record(P,1,false);
    Check(Hits(P)==1,TEXT("respawn starts fresh"));
    Set(12); Record(P,0,false); Record(P,0,false);
    Check(Hits(P)==1,TEXT("switch needs another target"));
    Set(2); Record(P,0,false); Check(!P.TraitPulses,TEXT("body is not eye"));
    Set(9); S.Foes[0].Pos=Here+FVector(999,0,0); Record(P,0,false);
    Check(!P.TraitPulses,TEXT("too near"));
    Set(10); S.Foes[0].Pos=Here+FVector(901,0,0); Record(P,0,false);
    Check(!Hits(P),TEXT("too far"));
    Set(6); P.Scoped=true; Record(P,0,false); Check(!Hits(P),TEXT("hip"));
    Set(7); P.Scoped=false; Record(P,0,false); Check(!Hits(P),TEXT("aim"));
    Set(8); Move->Velocity=FVector::ZeroVector; Record(P,0,false);
    Check(!Hits(P),TEXT("stationary"));
    Set(16); Move->MovementMode=MOVE_Walking; Record(P,0,false);
    Check(!P.TraitPulses,TEXT("grounded"));
    Set(10); S.Foes[0].Boss=true; S.Foes[1].ControlLock=2;
    Record(P,0,false); Record(P,0,false);
    Check(S.Foes[0].Freeze==.375f && S.Foes[1].Freeze==0 && S.Foes[2].Freeze==1.5f,TEXT("boss and control lock"));
    Set(22); S.Foes[0].Boss=true; Record(P,0,false);
    Check(S.Foes[0].RecoilTravel.IsNearlyZero() && S.Foes[1].RecoilTravel.X>0,TEXT("boss cannot be shoved"));
    Reset(P);
    VMWeaponTraitFX::Reset(S);
    UE_LOG(LogTemp,Display,TEXT("VM TRAIT guns=%d checks=%d errors=%d"),Names.Num(),Checks,Errors);
    return !Errors;
}
#endif
