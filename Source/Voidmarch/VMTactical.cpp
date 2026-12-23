#include "VMGame.h"
#include "VMTalents.h"

namespace
{
FVector Core(const FVMFoe& F)
{
    return F.Pos+FVector(0,0,(F.Type==0?42:100)*F.Size());
}

// Stop a ranged cast at the first body or wall. A slight inset on the
// approach side keeps the line-of-sight check out of the wall itself.
FVector AimPoint(const AVMState& S,FVector Eye,FVector Direction,float Range)
{
    float Limit=S.Trace(Eye,Direction,Range);
    for(const auto& F:S.Foes)
    {
        if(F.HP<=0) continue;
        const FVector Offset=Core(F)-Eye;
        const double Depth=Offset|Direction;
        if(Depth<=0 || Depth>=Limit) continue;
        const double Radius=(F.Type==0?48.:88.)*F.Size();
        if((Offset-Direction*Depth).SizeSquared()<=Radius*Radius) Limit=float(Depth);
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
}

void AVMPilot::CastTactical(FVector AimDirection)
{
    if(!HasAuthority() || !State || Skill>0 || Casting() || Kit.HP<=0 || State->Run.Stage==VM::Base) return;
    const int Op=Kit.Op,Id=VMAbility::TacticalBase+Op;
    const FVector Here=Origin();
    FVector Point=Here;
    if(Op==4 || Op==7) Point=AimPoint(*State,Here,AimDirection,2400);
    if(Op==9) Point=AimPoint(*State,Here,AimDirection,370);

    Skill=19;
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
    switch(Op)
    {
    case 0: // Breach pulse staggers ordinary enemies. Boss tells stay intact.
        Blast(640,225,VM::Kinetic);
        for(auto& F:State->Foes)
        {
            if(F.Boss || F.HP<=0 || FVector::Dist(Core(F),Here)>Radius+45 || !State->Clear(Here,Core(F))) continue;
            F.RecoilTravel=(F.Pos-Here).GetSafeNormal2D()*(F.Type==1?125.:260.);
            F.Freeze=FMath::Max(F.Freeze,.36f);
            F.Attack=0;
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
    State->AbilityImpact(this,Id,Point,Radius,State->Run.Serial,State->Level.FloorNormal(Point));
}
