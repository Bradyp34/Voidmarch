#include "VMEchoPower.h"
#include "VMGame.h"
#include "VMEcho.h"
#include "Engine/World.h"

namespace VMEchoPower
{
namespace
{
constexpr FInfo Library[]={
    {TEXT("Trailblaze"),TEXT("Dash"),TEXT("Burn up to 4 foes in your path for 55 fire."),0xFF803D},
    {TEXT("Ghost Step"),TEXT("Dash"),TEXT("Gain 0.4 s of guard and +27% move speed for 1.5 s."),0x97FFF7},
    {TEXT("Clip Shift"),TEXT("Dash"),TEXT("Load 25% of your mag. Double within 4 m of a foe."),0xFFE372},

    {TEXT("Pinpoint"),TEXT("Eye shot"),TEXT("Root the target for 1.6 s. Shock it for 45."),0xFFCE5C},
    {TEXT("Cryo Relay"),TEXT("Eye shot"),TEXT("Chill 3 other foes within 5 m for 48 cold."),0x70DAFF},
    {TEXT("Clock Thief"),TEXT("Eye shot"),TEXT("Dash is ready 0.6 s sooner. Grenades and spells, 1 s sooner."),0xB59BFF},

    {TEXT("Siphon Edge"),TEXT("Melee hit"),TEXT("Gain 4 shield, or 10 against burning or toxic foes."),0xFF6F95},
    {TEXT("Glass Hammer"),TEXT("Melee hit"),TEXT("Shatter slowed or rooted foes for 120 shock in 3 m."),0x8AFCFF},
    {TEXT("Fault Line"),TEXT("Melee hit"),TEXT("Pierce up to 4 foes in an 8 m line for 80 void."),0xCD93FF},

    {TEXT("Redline"),TEXT("Reload from empty"),TEXT("Gain +35% damage and faster fire for 2.4 s."),0xFF6B50},
    {TEXT("Black Magnet"),TEXT("Reload from empty"),TEXT("Drag up to 4 foes within 7 m toward you for 65 void."),0xAF89FF},
    {TEXT("Split Second"),TEXT("Reload from empty"),TEXT("Reset dash and cut active cooldown by 3 s."),0x77F6C5},

    {TEXT("Thorn Cage"),TEXT("Grenade or spell"),TEXT("Root 4 foes near your aim for 1.8 s and deal 70 toxin."),0xBCF84F},
    {TEXT("Static Field"),TEXT("Grenade or spell"),TEXT("Shock 4 foes near aim for 90. Gain guard vs shields."),0xFFDF4C},
    {TEXT("Backblast"),TEXT("Grenade or spell"),TEXT("Push back up to 5 foes within 5 m of you for 70 fire damage."),0xFF8953},

    {TEXT("Aurora"),TEXT("Active ability"),TEXT("Chill 6 foes in 16 m. Freeze burning or toxic foes."),0x70EEFA},
    {TEXT("Flashover"),TEXT("Active ability"),TEXT("Strike 5 foes for 60 fire. Triple vs afflicted foes."),0xFF6181},
    {TEXT("Double Down"),TEXT("Active ability"),TEXT("Refill your gun. Reduce grenade or spell cooldown by 6 s."),0xFFDB76}
};
static_assert(UE_ARRAY_COUNT(Library)==Count);

FVector Center(const FVMFoe& F)
{
    return F.Pos+FVector(0,0,(F.Type==0?42:100)*F.Size());
}

bool ChilledOrHeld(const FVMFoe& F)
{
    return F.Slow>0 || F.RootTime>0 || F.Freeze>0;
}

// Share the pellet/beam immunity window and boss resistance with weapon rolls.
void Restrain(FVMFoe& F,float Seconds,bool Freeze=false)
{
    if(F.ControlLock>0) return;
    const float Duration=Seconds*(F.Boss?.25f:1.f);
    float& Timer=Freeze?F.Freeze:F.RootTime;
    Timer=FMath::Max(Timer,Duration);
    F.ControlLock=Duration+(F.Boss?6.f:2.5f);
}

struct FAction
{
    AVMPilot& P;
    AVMState& S;
    FVector At,Axis;
    int Contact;
    bool Feedback;

    // Bound both proc damage and network traffic, independent of wave size.
    // Nearest first avoids spending the budget on old spawns at the back.
    template<typename FApply>
    int Strike(int Id,FVector From,float Range,int Limit,FApply OnHit,float Width=0) const
    {
        const float Reach=Width>0?S.Trace(From,Axis,Range):Range;
        TArray<int,TInlineAllocator<8>> Hits;
        for(int I=0;I<S.Foes.Num();++I)
        {
            const auto& F=S.Foes[I];
            if(F.HP<=0 || (Id==4 && I==Contact)) continue;
            const FVector To=Center(F);
            const FVector Delta=To-From;
            if(Width>0)
            {
                const double Along=Delta|Axis;
                if(Along<0 || Along>Reach || (Delta-Axis*Along).SizeSquared()>Width*Width) continue;
            }
            else if(Delta.SizeSquared()>Reach*Reach) continue;
            int Slot=0;
            while(Slot<Hits.Num() && FVector::DistSquared(From,Center(S.Foes[Hits[Slot]]))<=Delta.SizeSquared()) ++Slot;
            if(Slot>=Limit || !S.Clear(From,To)) continue;
            Hits.Insert(I,Slot);
            if(Hits.Num()>Limit) Hits.Pop(EAllowShrinking::No);
        }
        if(Feedback && Width>0) S.FX(From,From+Axis*Reach,Library[Id].Color,0,-1);
        for(int I:Hits)
        {
            if(Feedback) S.FX(From,Center(S.Foes[I]),Library[Id].Color,0,-1);
            OnHit(I,S.Foes[I]);
        }
        return Hits.Num();
    }

    bool Apply(int Id) const
    {
        auto& K=P.Kit;
        const FVMFoe* Hit=S.Foes.IsValidIndex(Contact)?&S.Foes[Contact]:nullptr;
        switch(Id)
        {
        case 0:
            return Strike(Id,At,390,4,[&](int I,FVMFoe&){S.DamageFoe(I,55,VM::Heat,&P);},145)>0;
        case 1:
            P.Guard=FMath::Max(P.Guard,.4f);
            P.Rush=FMath::Max(P.Rush,1.5f);
            return true;
        case 2:
        {
            // Do not turn a committed empty reload into a tactical reload.
            if(P.Reload>0 || K.Ammo>=K.MaxAmmo()) return false;
            const bool Close=S.Foes.ContainsByPredicate([&](const FVMFoe& F){
                return F.HP>0 && FVector::DistSquared(At,Center(F))<=400*400 && S.Clear(At,Center(F));
            });
            K.Ammo=FMath::Min(K.MaxAmmo(),K.Ammo+FMath::CeilToInt(K.MaxAmmo()*(Close?.5f:.25f)));
            return true;
        }
        case 3:
            if(!Hit || Hit->HP<=0) return false;
            Restrain(S.Foes[Contact],1.6f);
            S.DamageFoe(Contact,45,VM::Shock,&P);
            return true;
        case 4:
            return Strike(Id,At,500,3,[&](int I,FVMFoe&){S.DamageFoe(I,48,VM::Cold,&P);})>0;
        case 5:
            if(P.DashCooldown<=0 && P.Grenade<=0) return false;
            P.DashCooldown=FMath::Max(0.f,P.DashCooldown-.6f);
            P.Grenade=FMath::Max(0.f,P.Grenade-1.f);
            return true;
        case 6:
            if(!Hit) return false;
            K.Shield(Hit->Burn>0?10:4);
            return true;
        case 7:
            if(!Hit || !ChilledOrHeld(*Hit)) return false;
            return Strike(Id,Center(*Hit),300,4,[&](int I,FVMFoe&){S.DamageFoe(I,120,VM::Shock,&P);})>0;
        case 8:
            return Strike(Id,At,800,4,[&](int I,FVMFoe&){S.DamageFoe(I,80,VM::Void,&P);},116)>0;
        case 9:
            P.Buff=FMath::Max(P.Buff,2.4f);
            return true;
        case 10:
            return Strike(Id,At,700,4,[&](int I,FVMFoe& F){
                const FVector Delta=At-F.Pos;
                if(!F.Boss) F.RecoilTravel=Delta.GetSafeNormal2D()*FMath::Max(0.,(Delta.Size2D()-150.)*.72);
                S.DamageFoe(I,65,VM::Void,&P);
            })>0;
        case 11:
            if(P.DashCooldown<=0 && P.Skill<=0) return false;
            P.DashCooldown=0;
            P.Skill=FMath::Max(0.f,P.Skill-3);
            return true;
        case 12:
            return Strike(Id,At,420,4,[&](int I,FVMFoe& F){
                Restrain(F,1.8f);
                S.DamageFoe(I,70,VM::Toxic,&P);
            })>0;
        case 13:
            return Strike(Id,At,520,4,[&](int I,FVMFoe& F){
                if(F.Shield>0) P.Guard=FMath::Max(P.Guard,1.5f);
                S.DamageFoe(I,90,VM::Shock,&P);
            })>0;
        case 14:
        {
            const FVector Here=P.Origin();
            return Strike(Id,Here,500,5,[&](int I,FVMFoe& F){
                if(!F.Boss) F.RecoilTravel=(F.Pos-Here).GetSafeNormal2D()*280.;
                S.DamageFoe(I,70,VM::Heat,&P);
            })>0;
        }
        case 15:
            return Strike(Id,At,1600,6,[&](int I,FVMFoe& F){
                if(F.Burn>0) Restrain(F,1.8f,true);
                S.DamageFoe(I,55,VM::Cold,&P);
            })>0;
        case 16:
            return Strike(Id,At,1600,5,[&](int I,FVMFoe& F){
                S.DamageFoe(I,F.Burn>0 || ChilledOrHeld(F)?180:60,VM::Heat,&P);
            })>0;
        case 17:
            if(K.Ammo>=K.MaxAmmo() && P.Grenade<=0) return false;
            K.Ammo=K.MaxAmmo();
            P.Grenade=FMath::Max(0.f,P.Grenade-6);
            return true;
        }
        return false;
    }
};

void Resolve(const FAction& A,EAction Action)
{
    auto& P=A.P;
    if(P.Proc || !P.HasAuthority() || P.Kit.HP<=0) return;
    const auto& R=A.S.Run;
    if(R.Stage!=VM::Fight || R.Countdown>0 || !R.WaveBand) return;

    // Trials count actions independent of active sockets and proc cooldowns.
    if(A.Feedback) VMEcho::Event(P,Action);
    if(!P.Kit.Echoes) return;
    TGuardValue<bool> Secondary(P.Proc,true);
    // RunClock stops in a solo menu and resets with EchoTimers between planets.
    const double Now=A.S.RunClock;
    if(P.EchoTimers.Num()!=Count) P.EchoTimers.Init(0.,Count);
    for(int Id=Action*3;Id<Action*3+3;++Id)
    {
        if(!(P.Kit.Echoes&(1<<Id)) || Now<P.EchoTimers[Id] || !A.Apply(Id)) continue;
        P.EchoTimers[Id]=Now+Cooldown(Id);
        if(A.Feedback) A.S.EchoFX(&P,Id,Id==14?P.Origin():A.At,A.S.Run.Serial);
    }
}
}

const FInfo& Info(int Id){return Library[Id];}

double Cooldown(int Id)
{
    constexpr double Delays[]={1.5,1.6,1.8, 1.6,1.4,1.8, 2.8,1.4,1.2, 3.,2.5,3., 4.,4.,4., 6.,6.,6.};
    static_assert(UE_ARRAY_COUNT(Delays)==Count);
    return Delays[Id];
}

void Fire(AVMPilot& P,EAction Action,FVector At,int Contact,FVector Axis)
{
    if(P.State) Resolve({P,*P.State,At,Axis,Contact,true},Action);
}

#if !UE_BUILD_SHIPPING
bool Test(AVMPilot& P)
{
    if(!P.State || !P.State->Test || P.GetNetMode()!=NM_Standalone) return false;
    auto& S=*P.State;
    TGuardValue<FVMKit> Kit(P.Kit,FVMKit());
    TGuardValue<FVMRun> Run(S.Run,FVMRun());
    TGuardValue<float> Clock(S.RunClock,10.25f);
    TGuardValue<FVMLevel> Level(S.Level,FVMLevel());
    TGuardValue<TArray<FVMFoe>> Foes(S.Foes,{});
    TGuardValue<TArray<double>> Timers(P.EchoTimers,{});
    TGuardValue<float> Volume(P.Volume,0),Mark(P.HitMark,0),Shown(P.ShownDamage,0),Guard(P.Guard,0);
    TGuardValue<float> Rush(P.Rush,0),Buff(P.Buff,0),Reload(P.Reload,0),DashWait(P.DashCooldown,2);
    TGuardValue<float> Skill(P.Skill,12),Grenade(P.Grenade,9);
    TGuardValue<bool> Critical(P.Crit,false),Secondary(P.Proc,false);
    // Dummy targets can't die, so no loot, profile, kill hooks or new spawns.
    // Use the real resolver, suppressing only trials and cosmetic feedback.
    const FVector Here=P.Origin();
    const FAction A{P,S,Here,FVector::ForwardVector,0,false};
    constexpr float Life=5000;
    auto Reset=[&](int Mask)
    {
        P.Kit.Echoes=Mask;
        P.EchoTimers.Reset();
        S.Foes.Reset();
        for(int I=0;I<7;++I)
        {
            auto& F=S.Foes.AddDefaulted_GetRef();
            F.Pos=Here+FVector(180+I*30,0,-42);
            F.HP=F.MaxHP=Life;
        }
    };
    int Checks=0,Errors=0;
    auto Check=[&](bool Good,const TCHAR* What){
        ++Checks;
        if(!Good){++Errors;UE_LOG(LogTemp,Error,TEXT("VM ECHO POWER FAIL %s"),What);}
    };
    for(const auto& Card:Library)
        Check(FCString::Strlen(Card.Name)<=20 && FCString::Strlen(Card.Effect)<=60,Card.Name);
    Reset(7);
    P.Kit.Ammo=0;
    Resolve(A,Dash);
    S.Run.Stage=VM::Fight;
    S.Run.Countdown=1;
    Resolve(A,Dash);
    S.Run.Countdown=0;
    S.Run.WaveBand=0;
    Resolve(A,Dash);
    S.Run.WaveBand=3;
    P.Proc=true;
    Resolve(A,Dash);
    P.Proc=false;
    Check(P.EchoTimers.IsEmpty() && !P.Kit.Ammo && !P.Guard && S.Foes[0].HP==Life,TEXT("combat guards"));
    Resolve(A,Dash);
    Check(S.Foes[3].Burn>0 && S.Foes[4].HP==Life && P.Guard>0 && P.Rush>0 &&
        P.Kit.Ammo==(P.Kit.MaxAmmo()+1)/2,TEXT("three dash sockets and target limit"));
    const int Damage=P.Kit.DamageDone;
    Resolve(A,Dash);
    Check(P.Kit.DamageDone==Damage && P.Kit.Ammo<P.Kit.MaxAmmo() && !P.Proc,TEXT("independent cooldowns"));
    S.RunClock+=1.51f;
    Resolve(A,Dash);
    Check(P.Kit.DamageDone>Damage && P.Kit.Ammo<P.Kit.MaxAmmo(),TEXT("only elapsed combat time recharges effects"));

    Reset(7<<3);
    Resolve(A,Weak);
    Check(S.Foes[0].RootTime>0 && !S.Foes[0].Slow && S.Foes[3].Slow>0 && S.Foes[4].HP==Life &&
        P.DashCooldown<2 && P.Grenade==8,TEXT("precision and secondary targets"));
    P.Kit.Echoes=7<<6;
    P.Kit.HP=30;
    S.Foes[0].Burn=1;
    const float Before=S.Foes[0].HP;
    Resolve(A,Melee);
    Check(P.Kit.HP==30 && P.Kit.Barrier==10 && S.Foes[0].HP<=Before-200 && S.Foes[0].Slow>0,TEXT("root shatter, siphon and void line"));

    Reset(7<<9);
    Resolve(A,Empty);
    Check(P.Buff>0 && S.Foes[0].RecoilTravel.X<0 && !P.DashCooldown && P.Skill==9,TEXT("empty magazine"));
    P.Buff=P.Guard=0;
    Reset(7<<12);
    S.Foes[0].Shield=300;
    S.Foes[1].Boss=true;
    Resolve(A,Ordnance);
    Check(S.Foes[0].RootTime>1 && S.Foes[1].RootTime>0 && S.Foes[1].RootTime<.5f &&
        P.Guard>0 && S.Foes[0].Shield<300 && S.Foes[0].RecoilTravel.X>0 &&
        S.Foes[1].RecoilTravel.IsZero() && S.Foes[4].Burn>0,TEXT("ordnance and resistant boss"));

    Reset(7<<15);
    S.Foes[0].Burn=1;
    Resolve(A,Tactical);
    Check(S.Foes[0].Freeze>0 && !S.Foes[1].Freeze && S.Foes[1].Slow>0 && S.Foes[1].Burn>0 &&
        S.Foes[1].HP<Life-250 && P.Kit.Ammo==P.Kit.MaxAmmo() && P.Grenade==2,TEXT("active combos"));
    Reset(1);
    S.Level.Solids.Add(FBox(Here+FVector(80,-90,-90),Here+FVector(120,90,90)));
    Resolve(A,Dash);
    Check(S.Foes[0].HP==Life,TEXT("dash cannot pierce walls"));
    UE_LOG(LogTemp,Display,TEXT("VM ECHO POWER cards=%d checks=%d errors=%d"),Count,Checks,Errors);
    return Errors==0;
}
#endif
}
