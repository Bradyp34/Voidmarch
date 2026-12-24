#include "VMGame.h"
#include "VMArchive.h"
#include "VMTalents.h"
#include "VMTactics.h"

namespace VMTactics
{
namespace
{
// The visual column selects the shared gesture, cue and marker. Combat uses
// the actual operator for passives and path effects throughout the cast.
struct FAlternative { const TCHAR* Name; const TCHAR* Effect; int32 Visual; };
constexpr FAlternative Choices[]={
    {TEXT("Hold fast"),TEXT("Guard the squad for 2s and restore half of each magazine."),13},
    {TEXT("Siphon bloom"),TEXT("Aim a toxin blast. Heal the squad for 16 HP per hit, up to 64."),10},
    {TEXT("Snow trail"),TEXT("Chill nearby foes, refill stamina and gain 27% speed for 6s."),7},
    {TEXT("Plasma flare"),TEXT("Aim a heat burst. Burning enemies take an extra shock hit."),6},
    {TEXT("Null tide"),TEXT("Sweep a 12 m cone with void. Slow foes and regain ammo per hit."),8},
    {TEXT("Shield bash"),TEXT("Shove foes ahead with shock. Gain 1s of guard per hit, up to 4."),0},
    {TEXT("Rail spike"),TEXT("Fire a piercing shock lance. Shielded targets take double damage."),11},
    {TEXT("Icebreaker"),TEXT("Burst around you. Slowed foes take double damage and freeze."),12},
    {TEXT("Moonbite"),TEXT("Aim a void blast. Drain 12 HP per hit, doubled on a kill. Cap 48."),4},
    {TEXT("Flame wheel"),TEXT("Spin a burning melee strike around you. Triggers melee perks."),3},
    {TEXT("Regrowth"),TEXT("Heal the squad for 22 HP. Below half HP, add 36 HP and 2s guard."),1},
    {TEXT("Talon shot"),TEXT("Snipe one foe. Deal double damage below 35% health."),9},
    {TEXT("Live wire"),TEXT("Shock nearby enemies. Cut squad ordnance timers by 1s per hit, up to 4."),5},
    {TEXT("Last salvo"),TEXT("Gain 2s guard and 3s overdrive. Double both below 25% ammo."),2}
};
static_assert(UE_ARRAY_COUNT(Choices)==UE_ARRAY_COUNT(VM::Ops));
const FAlternative& For(int32 Op)
{
    return Choices[FMath::Clamp(Op,0,int32(UE_ARRAY_COUNT(Choices))-1)];
}
}

const TCHAR* Name(int32 Op){return For(Op).Name;}
const TCHAR* Description(int32 Op){return For(Op).Effect;}
int32 Visual(int32 Op){return For(Op).Visual;}
}

namespace
{
FVector Core(const FVMFoe& F)
{
    return F.Pos+FVector(0,0,(F.Type==0?42:100)*F.Size());
}

// Stop a ranged cast at the first body or wall. A slight inset on the
// approach side keeps the line-of-sight check out of the wall itself.
FVector AimPoint(const AVMState& S,FVector Eye,FVector Direction,float Range,int32* Body=nullptr)
{
    float Limit=S.Trace(Eye,Direction,Range);
    for(int I=0;I<S.Foes.Num();++I)
    {
        const auto& F=S.Foes[I];
        if(F.HP<=0) continue;
        const FVector Offset=Core(F)-Eye;
        const double Depth=Offset|Direction;
        if(Depth<=0 || Depth>=Limit) continue;
        const double Radius=(F.Type==0?48.:88.)*F.Size();
        if((Offset-Direction*Depth).SizeSquared()>Radius*Radius) continue;
        if(Body && !S.Clear(Eye,Core(F))) continue;
        Limit=float(Depth);
        if(Body) *Body=I;
    }
    return Eye+Direction*FMath::Max(0.f,Limit-9);
}

void Conduct(AVMPilot& P,FVector Start)
{
    // Each link can turn a corner only if the new source can see its target.
    auto& S=*P.State;
    TArray<int32,TInlineAllocator<4>> Hits;
    for(int Hop=0;Hop<4;++Hop)
    {
        int32 Chosen=INDEX_NONE;
        double Best=FMath::Square(Hop?620.:860.);
        for(int I=0;I<S.Foes.Num();++I)
        {
            const auto& F=S.Foes[I];
            if(F.HP<=0 || Hits.Contains(I)) continue;
            const FVector At=Core(F);
            const double D=FVector::DistSquared(At,Start);
            if(D<=Best && S.Clear(Start,At)){Best=D; Chosen=I;}
        }
        if(Chosen==INDEX_NONE) break;
        Hits.Add(Chosen);
        const FVector Next=Core(S.Foes[Chosen]);
        S.FX(Start,Next,0x80C6FF,0,-1);
        S.DamageFoe(Chosen,210-22*Hop,VM::Shock,&P);
        Start=Next;
    }
}

void Alternate(AVMPilot& Pilot,FVector Aim,FVector Point,int32 Body,float& Radius)
{
    auto& S=*Pilot.State;
    auto& K=Pilot.Kit;
    const FVector Eye=Pilot.Origin();
    auto Squad=[&](auto Apply)
    {
        for(auto* Mate:S.Team()) if(Mate->Kit.HP>0) Apply(*Mate);
    };
    // Use the same target centres, surface occlusion and edge tolerance as
    // Burst. Count direct contacts only. A kill via a talent is not a hit.
    auto Field=[&](float Range,auto Apply)
    {
        Radius=VMTalents::TacticalRadius(K,Range);
        if(S.Run.Stage!=VM::Fight) return;
        for(int32 I=0;I<S.Foes.Num();++I)
        {
            auto& F=S.Foes[I];
            const FVector At=Core(F);
            if(F.HP<=0 || FVector::Dist(At,Point)>Radius+45*F.Size() || !S.Clear(Point,At)) continue;
            Apply(I,F);
        }
    };
    int32 Hits=0;
    switch(K.Op)
    {
    case 0: // Hold fast
        Squad([](AVMPilot& Mate)
        {
            const int32 Full=Mate.Kit.MaxAmmo();
            Mate.Kit.Ammo=FMath::Min(Full,Mate.Kit.Ammo+(Full+1)/2);
            Mate.Guard=FMath::Max(Mate.Guard,2.f);
        });
        break;
    case 1: // Siphon bloom
        Field(470,[&](int32 I,FVMFoe&)
        {
            ++Hits;
            S.DamageFoe(I,135,VM::Toxic,&Pilot);
        });
        if(Hits) Squad([&](AVMPilot& Mate){VMTalents::Heal(K,Mate,16.f*FMath::Min(Hits,4));});
        break;
    case 2: // Snow trail
        Radius=575;
        S.Burst(Point,Radius,165,VM::Cold,&Pilot,false,true);
        Pilot.Energy=1;
        Pilot.Rush=FMath::Max(Pilot.Rush,6.f);
        break;
    case 3: // Plasma flare
        Field(465,[&](int32 I,FVMFoe& F)
        {
            const bool Lit=F.Burn>0 && (F.ElementMarks&1);
            S.DamageFoe(I,155,VM::Heat,&Pilot);
            if(Lit && F.HP>0)
            {
                S.FX(Point,Core(F),VM::Tints[VM::Shock],0,-1);
                S.DamageFoe(I,185,VM::Shock,&Pilot);
            }
        });
        break;
    case 4: // Null tide
        Field(1200,[&](int32 I,FVMFoe& F)
        {
            if(((Core(F)-Eye).GetSafeNormal()|Aim)<VMTactics::ConeDot(K.Op)) return;
            ++Hits;
            S.FX(Eye,Core(F),VM::Tints[VM::Void],0,-1);
            S.DamageFoe(I,187,VM::Void,&Pilot);
            F.Slow=FMath::Max(F.Slow,1.6f);
        });
        K.Ammo=FMath::Min(K.MaxAmmo(),K.Ammo+FMath::CeilToInt(K.MaxAmmo()*.15f*FMath::Min(Hits,4)));
        break;
    case 5: // Shield bash
        Field(560,[&](int32 I,FVMFoe& F)
        {
            if(((Core(F)-Eye).GetSafeNormal()|Aim)<VMTactics::ConeDot(K.Op)) return;
            ++Hits;
            S.DamageFoe(I,252,VM::Shock,&Pilot);
            if(F.Boss || F.HP<=0) return;
            F.RecoilTravel=(F.Pos-Eye).GetSafeNormal2D()*(F.Type==1?155.:305.);
            F.Freeze=FMath::Max(F.Freeze,.7f);
            F.Interrupt();
            F.Wait=FMath::Max(F.Wait,.8f);
        });
        Pilot.Guard=FMath::Max(Pilot.Guard,float(FMath::Min(Hits,4)));
        break;
    case 6: // Rail spike
    {
        const float Limit=S.Trace(Eye,Aim,3200);
        S.FX(Eye,Eye+Aim*Limit,VM::Tints[VM::Shock],0,-1);
        for(int32 I=0;I<S.Foes.Num();++I)
        {
            auto& F=S.Foes[I];
            const FVector Delta=Core(F)-Eye;
            const double Depth=Delta|Aim;
            if(F.HP<=0 || Depth<=0 || Depth>=Limit || (Delta-Aim*Depth).Size()>(F.Type==0?59.:92.)*F.Size()) continue;
            if(!S.Clear(Eye,Core(F))) continue;
            S.DamageFoe(I,F.Shield>0?516:258,VM::Shock,&Pilot);
        }
        break;
    }
    case 7: // Icebreaker
        Field(625,[&](int32 I,FVMFoe& F)
        {
            const bool Chilled=F.Slow>0 || F.Freeze>0;
            S.DamageFoe(I,Chilled?340:170,VM::Cold,&Pilot);
            if(Chilled) F.Freeze=FMath::Max(F.Freeze,F.Boss?.25f:1.6f);
        });
        break;
    case 8: // Moonbite
        Field(390,[&](int32 I,FVMFoe& F)
        {
            S.DamageFoe(I,235,VM::Void,&Pilot);
            Hits+=F.HP<=0?2:1;
        });
        if(Hits) K.Heal(12.f*FMath::Min(Hits,4));
        break;
    case 9: // Flame wheel
    {
        TGuardValue<bool> Melee(Pilot.IsMelee,true);
        Radius=VMTalents::MeleeRadius(K,465);
        S.Burst(Point,Radius,222,VM::Heat,&Pilot,false,true);
        break;
    }
    case 10: // Regrowth
        Squad([&](AVMPilot& Mate)
        {
            const bool Wounded=Mate.Kit.HP<Mate.Kit.MaxHP()*.5f;
            VMTalents::Heal(K,Mate,Wounded?58:22);
            if(Wounded) Mate.Guard=FMath::Max(Mate.Guard,2.f);
        });
        break;
    case 11: // Talon shot
        S.FX(Eye,Point,VM::Tints[VM::Kinetic],0,-1);
        if(S.Foes.IsValidIndex(Body))
        {
            const auto& F=S.Foes[Body];
            S.DamageFoe(Body,F.HP<F.MaxHP*.35f?796:398,VM::Kinetic,&Pilot);
        }
        break;
    case 12: // Live wire
        Field(715,[&](int32 I,FVMFoe&)
        {
            S.DamageFoe(I,158,VM::Shock,&Pilot);
            ++Hits;
        });
        if(Hits) Squad([&](AVMPilot& Mate)
        {
            Mate.Grenade=FMath::Max(0.f,Mate.Grenade-FMath::Min(Hits,4));
        });
        break;
    case 13: // Last salvo
    {
        const bool Low=K.Ammo*4<K.MaxAmmo();
        Pilot.Guard=FMath::Max(Pilot.Guard,Low?4.f:2.f);
        Pilot.Buff=FMath::Max(Pilot.Buff,Low?6.f:3.f);
        break;
    }
    }
}
}

void AVMPilot::CastTactical(FVector AimDirection)
{
    if(!HasAuthority() || !State || Skill>0 || Casting() || Kit.HP<=0 || State->Run.Stage==VM::Base) return;
    if(Kit.Op<0 || Kit.Op>=int32(UE_ARRAY_COUNT(VM::Ops))) return;
    const int Op=Kit.Op,Id=VMAbility::TacticalBase+(Kit.Alt?VMTactics::Visual(Op):Op);
    const FVector Here=Origin();
    FVector Point=Here;
    int32 VictimIndex=INDEX_NONE;
    if(Kit.Alt)
    {
        if(Op==1 || Op==3 || Op==8) Point=AimPoint(*State,Here,AimDirection,2400);
        if(Op==11) Point=AimPoint(*State,Here,AimDirection,3200,&VictimIndex);
    }
    else
    {
        if(Op==4 || Op==7) Point=AimPoint(*State,Here,AimDirection,2400);
        if(Op==9) Point=AimPoint(*State,Here,AimDirection,370);
    }

    TGuardValue<EVMSource> SourceScope(DamageSource,EVMSource::Active);
    VMArchive::OnCast(*this);
    Skill=Kit.TacticalCooldown();
    TacticalTime=.65f;
    Reload=0;
    Scoped=Sprinting=false;
    State->AbilityCast(this,Id,Point,State->Run.Serial);
    float Radius=0;
    auto Boost=[&](float Seconds){Buff=FMath::Max(Buff,Seconds);};
    auto GuardTeam=[&](float Seconds)
    {
        for(auto* Member:State->Team()) if(Member->Kit.HP>0)
            Member->Guard=FMath::Max(Member->Guard,Seconds);
    };
    auto Blast=[&](float Range,float Damage,int Element,bool Pull=false)
    {
        Radius=VMTalents::TacticalRadius(Kit,Range);
        State->Burst(Point,Radius,Damage,Element,this,Pull,true);
    };
    if(Kit.Alt) Alternate(*this,AimDirection,Point,VictimIndex,Radius);
    else switch(Op)
    {
    case 0: // Breach pulse staggers ordinary enemies. Boss tells stay intact.
        Blast(640,225,VM::Kinetic);
        for(auto& F:State->Foes)
        {
            if(F.Boss || F.HP<=0 || FVector::Dist(Core(F),Here)>Radius+45 || !State->Clear(Here,Core(F))) continue;
            F.RecoilTravel=(F.Pos-Here).GetSafeNormal2D()*(F.Type==1?125.:260.);
            F.Freeze=FMath::Max(F.Freeze,.36f);
            F.Interrupt();
            F.Wait=FMath::Max(.65f,F.Wait);
        }
        break;
    case 1: // Restore pulse can lift a fallen pilot anywhere on the map.
        for(auto* Member:State->Team())
        {
            if(Member->Kit.HP<=0)
            {
                Member->Guard=3;
                ++Kit.Rescues;
            }
            VMTalents::Heal(Kit,*Member,76);
        }
        break;
    case 2:
        Kit.Ammo=Kit.MaxAmmo();
        Energy=1;
        Grenade=0;
        Boost(7);
        break;
    case 3:
        Blast(780,155,VM::Heat);
        Energy=1;
        Boost(5);
        break;
    case 4:
    {
        int Hits=0;
        for(const auto& F:State->Foes)
            if(F.HP>0 && FVector::Dist(Core(F),Point)<=580+45*F.Size() && State->Clear(Point,Core(F))) ++Hits;
        Blast(580,205,VM::Void);
        Grenade=FMath::Max(0.f,Grenade-1.5f*FMath::Min(4,Hits));
        break;
    }
    case 5:
        GuardTeam(6);
        break;
    case 6:
        Radius=860;
        Conduct(*this,Here);
        break;
    case 7:
        Blast(640,183,VM::Cold);
        break;
    case 8:
        Blast(860,140,VM::Void,true);
        Guard=FMath::Max(Guard,1.8f);
        break;
    case 9:
    {
        // Surge counts as a melee hit for Flourish and the ammo passive.
        TGuardValue<bool> BladeHit(IsMelee,true);
        Blast(VMTalents::MeleeRadius(Kit,355),275,VM::Shock);
        Boost(4);
        break;
    }
    case 10:
        for(auto* Member:State->Team()) if(Member->Kit.HP>0) VMTalents::Heal(Kit,*Member,44);
        Blast(580,90,VM::Toxic);
        break;
    case 11:
        Kit.Ammo=Kit.MaxAmmo();
        Boost(8);
        break;
    case 12:
        Blast(860,125,VM::Cold);
        for(auto& F:State->Foes)
            if(F.HP>0 && FVector::Dist(Core(F),Here)<=Radius+45*F.Size() && State->Clear(Here,Core(F)))
                F.Freeze=FMath::Max(F.Freeze,F.Boss?.32f:2.25f);
        break;
    case 13:
        GuardTeam(3);
        Blast(620,195,VM::Kinetic);
        break;
    }
    VMTalents::Tactical(*this);
    // Only power impacts need a surface normal. Send the exact cast direction
    // for a sweep so remote players see the arc even if the caster turns.
    const bool Sweep=Kit.Alt && VMTactics::ConeDot(Op)>0;
    State->AbilityImpact(this,Id,Point,Radius,State->Run.Serial,Sweep?AimDirection:State->Level.FloorNormal(Point));
}
