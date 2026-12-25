#include "VMAwaken.h"
#if !UE_BUILD_SHIPPING
#include "VMAwakenArt.h"
#include "VMRelic.h"

bool VMAwaken::Test(AVMPilot& P)
{
    if(!P.State || !P.State->Test || P.GetNetMode()!=NM_Standalone || P.State->Team().Num()!=1) return false;
    auto& S=*P.State;
    TGuardValue<FVMRun> Run(S.Run,FVMRun());
    TGuardValue<FVMKit> Kit(P.Kit,FVMKit());
    TGuardValue<FVMLevel> Level(S.Level,FVMLevel());
    TGuardValue<TArray<FVMFoe>> Foes(S.Foes,{});
    TGuardValue<TSharedPtr<FVisual>> View(S.AwakeView,{});
    TGuardValue<VMHit::FQueue> Hits(P.HitQueue,{});
    TGuardValue<TArray<VMHit::FNumber>> Numbers(P.HitNumbers,{});
    TGuardValue<float> Volume(P.Volume,0),Mark(P.HitMark,0),Shown(P.ShownDamage,0),Buff(P.Buff,0);
    TGuardValue<float> Guard(P.Guard,0),Skill(P.Skill,0),Time(P.AwakeTime,0),Flash(P.AwakeFlash,0);
    TGuardValue<int32> Last(P.AwakeLast,INDEX_NONE);
    TGuardValue<bool> Crit(P.Crit,false),Melee(P.IsMelee,false),Chain(P.Proc,false);
    TGuardValue<EVMSource> Source(P.DamageSource,EVMSource::Gun);
    auto& K=P.Kit;
    auto& Mob=S.Foes;
    int Checks=0,Errors=0;
    auto Check=[&](bool OK,const TCHAR* Label)
    {
        ++Checks;
        if(!OK)
        {
            ++Errors;
            UE_LOG(LogTemp,Error,TEXT("VM AWAKE FAIL %s check=%d slot=%d damage=%d"),Label,Checks,K.Awakened,K.DamageDone);
        }
    };
    Check(S.AwakeSounds.Num()==4 && !S.AwakeSounds.Contains(nullptr),TEXT("four sound cues"));
    {
        // Avoid taking an expedition snapshot while exercising the real picker.
        TGuardValue<TObjectPtr<UVMProfile>> Profile(S.Profile,nullptr);
        S.Run.Stage=VM::Gate;
        K.Relics=(1<<1)|(1<<8);
        K.Money=80;
        P.AwakeTime=2;
        Check(!Choose(P,-1) && !Choose(P,12) && !Choose(P,2) && Active(K)==INDEX_NONE,TEXT("ownership"));
        Check(Choose(P,1) && !P.AwakeTime && !Choose(P,1) && Choose(P,8) && Active(K)==8 &&
            K.Has(1) && K.Has(8) && K.Money==80,TEXT("free switch keeps both passives"));
        K.HP=0;
        Check(!Choose(P,1),TEXT("downed"));
        K.HP=50;
        S.Run.Stage=VM::Fight;
        Check(!Choose(P,1) && Active(K)==8,TEXT("combat lock"));
        K.Relics=1<<1;
        Check(!Valid(K) && Active(K)==INDEX_NONE,TEXT("stale slot"));
    }

    const FVector Here=P.GetActorLocation();
    S.Level.Solids.Add(FBox(Here+FVector(480,-500,-500),Here+FVector(490,500,500)));
    auto Prepare=[&](int Id)
    {
        K=FVMKit();
        K.Awakened=Id+1;
        K.Relics=1<<Id;
        K.HP=50;
        P.AwakeTime=P.Guard=0;
        P.Skill=8;
        P.IsMelee=Id==10;
        Mob.Reset();
        // Six in line, one still spawning and another behind a wall.
        for(int I=0;I<8;++I)
        {
            auto& F=Mob.AddDefaulted_GetRef();
            F.Pos=Here+FVector(I==6?60:I==7?520:100+65*I,0,-42);
            F.Arrival=I==6?.1f:1.f;
            F.HP=F.MaxHP=5000;
        }
    };
    constexpr int Targets[]={3,4,4,6,6,6,5,1,5,5,5,4};
    static_assert(UE_ARRAY_COUNT(Targets)==VMRelic::Count);
    for(int Id=0;Id<VMRelic::Count;++Id)
    {
        Prepare(Id);
        if(Id==0 || Id==6) Mob[0].HP=0;
        if(Id==Reload) Mob[1].Boss=true;
        auto Activate=[&]()
        {
            if(Id==0 || Id==6) Hit(P,0,false,false,true);
            else if(Id==1 || Id==9) Hit(P,0,true,false,false);
            else if(Id==7 || Id==10) Hit(P,0,false,true,false);
            else Fire(P,ECast(Id),FVector::ForwardVector);
        };
        S.Run.Countdown=1;
        Activate();
        Check(!P.AwakeTime && !K.DamageDone,TEXT("wait for combat"));
        S.Run.Countdown=0;
        Activate();
        const int Damage=K.DamageDone;
        int Count=0;
        for(const auto& F:Mob) Count+=int(F.HP>0 && F.HP<F.MaxHP);
        Check(Count==Targets[Id] && Damage>0 && K.Output.Effects==Damage &&
            !P.Proc && P.DamageSource==EVMSource::Gun,Info(Id).Name);
        Check(Mob[6].HP==5000 && Mob[7].HP==5000,TEXT("arrival and cover"));
        Activate();
        Check(P.AwakeTime==Info(Id).Cooldown && K.DamageDone==Damage,TEXT("no repeat casts"));
        switch(Id)
        {
        case 0: Check(K.HP==50 && K.Barrier==12 && Damage==225,TEXT("shield for each drain")); break;
        case 1: Check(Mob[0].HP==5000 && Damage==380,TEXT("chain skips original target")); break;
        case 2: Check(Mob[0].Burn>0 && !Mob[4].Burn,TEXT("burn only four")); break;
        case 3: Check(Mob[0].Freeze==2.35f && Mob[1].Freeze==.5f,TEXT("boss thaws sooner")); break;
        case 4: Check(Damage==1320,TEXT("dash hits each target once")); break;
        case 5: Check(K.HP==K.MaxHP() && P.Guard==3 && !K.Awakened,TEXT("single use guard")); break;
        case 6: Check(Mob[1].Burn>0 && Mob[5].Burn>0,TEXT("vortex burns survivors")); break;
        case 7: Check(Damage==100,TEXT("empty wallet")); break;
        case 8: Check(Damage==725,TEXT("five quills")); break;
        case 9: Check(Damage==775 && Mob[0].HP==4845,TEXT("fan includes original target")); break;
        case 10: Check(P.Skill==5,TEXT("melee tactical refund")); break;
        case 11: Check(P.Guard==4,TEXT("guard per hit")); break;
        }
    }

    Prepare(Wound);
    P.Proc=true;
    Fire(P,Wound);
    P.Proc=false;
    Fire(P,Reload);
    Check(!K.DamageDone && !P.AwakeTime,TEXT("no secondary or mismatched events"));
    Prepare(Dash);
    Fire(P,Dash,FVector::ZeroVector);
    Fire(P,Dash,-FVector::ForwardVector);
    Check(!K.DamageDone && !P.AwakeTime,TEXT("empty dash preserves cooldown"));
    Prepare(9);
    Mob[1].Pos=Here+FVector(-100,0,-42);
    P.DamageSource=EVMSource::Effects;
    Hit(P,0,true,false,false);
    P.DamageSource=EVMSource::Gun;
    Hit(P,0,false,true,false);
    Check(!K.DamageDone,TEXT("eye shots require a gun and a weak hit"));
    Hit(P,0,true,false,false);
    Check(Mob[1].HP==5000 && Mob[5].HP==4845,TEXT("fan travels forward"));
    for(int Wallet:{85,250,999})
    {
        Prepare(7);
        K.Money=Wallet;
        Hit(P,0,false,false,false);
        Hit(P,0,false,true,true);
        Check(!K.DamageDone,TEXT("require a fresh, surviving target"));
        Hit(P,0,false,true,false);
        Check(K.Money==Wallet && K.DamageDone==100+FMath::Min(250,Wallet),TEXT("salvage cap and no charge"));
    }
    Reset(S);
    UE_LOG(LogTemp,Display,TEXT("VM AWAKE POWER powers=%d checks=%d errors=%d"),VMRelic::Count,Checks,Errors);
    return !Errors;
}
#endif
