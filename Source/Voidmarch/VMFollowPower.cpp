#include "VMFollow.h"
#include "VMGame.h"

namespace VMFollow
{
namespace
{
// Pairs use the same order as the boss cache in VMTalents. A follow-up
// belongs to the chosen path, even if the other passive is learned later.
constexpr FInfo Moves[]={
    {Melee,Impact,TEXT("Knock enemies back in an 8 m cone for 210 damage."),0xFFAB5B},
    {Reload,Shield,TEXT("Guard for 2 s. Interrupt non-boss attacks within 7 m."),0xFFD06B},

    {Dash,Heal,TEXT("Give the weakest in 15 m 28 shield and 1.6 s guard."),0x74FFBF},
    {Eye,Heal,TEXT("Reload 30% for pilots in 10 m. Boost damage 35% for 4 s."),0xFF8A87},

    {Eye,Wave,TEXT("Reset dash, refill stamina and run 27% faster for 4 s."),0x82E8FF},
    {Ordnance,Shield,TEXT("Cut grenade or spell cooldown by 6 s and guard for 2 s."),0x72CFFF},

    {Shot,Flame,TEXT("Ignite up to 5 foes within 5 m for 145 fire damage."),0xFF753A},
    {Dash,Flame,TEXT("Burn foes within 6 m for 110. Double vs burning foes."),0xFFB33E},

    {Eye,Vortex,TEXT("Pull foes within 7 m to the hit and root them for 2 s."),0xBA91FF},
    {Melee,Vortex,TEXT("Deal 130 void to up to 5 foes and gain 6 shield per hit."),0xF59CFF},

    {Dash,Wave,TEXT("Blast foes back 3.5 m and stun them for 1.25 s."),0x64CAFF},
    {Ordnance,Shield,TEXT("Give 12 shield in 10 m. Add 2.5 s of guard, up to 8.5 s."),0x99E9FF},

    {Shot,Chain,TEXT("Arc 140 shock to 4 foes. Jump to shields first."),0xFFDA63},
    {Reload,Chain,TEXT("Shock 4 foes in 8 m. Cut active cooldown by 1 s each."),0xFFE784},

    {Melee,Frost,TEXT("Deal 135 cold in 5 m. Double vs slowed or frozen foes."),0x6ECFFF},
    {Ordnance,Frost,TEXT("Freeze up to 6 foes within 8 m for 2.4 s."),0x9DF6FF},

    {Shot,Impact,TEXT("Pierce 10 m past the hit for 210 void and load 25%."),0xD499FF},
    {Dash,Shield,TEXT("Guard for 2 s and deal 35% more damage for 4 s."),0xB9A0FF},

    {Melee,Wave,TEXT("Slash all around you for 180 shock damage in 6 m."),0xFF8B69},
    {Eye,Heal,TEXT("Fill your magazine and guard for 1 s."),0xFFA96D},

    {Shot,Heal,TEXT("Root foes for 2 s and give nearby pilots 15 shield."),0xA4EF55},
    {Reload,Flame,TEXT("Poison foes in 7 m for 100. Double below half HP."),0xC1FA65},

    {Eye,Impact,TEXT("Add 400 damage. A kill cuts active cooldown by 5 s."),0xFFCE93},
    {Ordnance,Chain,TEXT("Snipe the 3 farthest foes in 35 m for 170 damage each."),0xFFB07C},

    {Dash,Wave,TEXT("Refill stamina in sight (10 m). Grenade/spell -4 s."),0x75EDFC},
    {Shot,Frost,TEXT("Freeze foes in a line for 2 s, 10 m past the hit."),0xA5F7FF},

    {Reload,Heal,TEXT("Guard for 1 s. Gain 25 shield or 50 below half HP."),0xFFC97C},
    {Melee,Flame,TEXT("Burn an 8 m cone for 180 and run 27% faster for 3 s."),0xFF7946}
};
static_assert(UE_ARRAY_COUNT(Moves)==Count && Count==2*UE_ARRAY_COUNT(VM::Ops));

FVector Body(const FVMFoe& F)
{
    return F.Pos+FVector(0,0,(F.Type==0?42:100)*F.Size());
}

// Use the same control immunity as grenade rolls and elemental reactions.
void Hold(FVMFoe& F,float Seconds,bool Root=false)
{
    if(F.ControlLock>0) return;
    float& Timer=Root?F.RootTime:F.Freeze;
    Timer=FMath::Max(Timer,Seconds*(F.Boss?.25f:1.f));
    F.ControlLock=Timer+(F.Boss?6.f:2.5f);
}

void Load(AVMPilot& P,float Fraction)
{
    const int Max=P.Kit.MaxAmmo();
    P.Kit.Ammo=FMath::Min(Max,P.Kit.Ammo+FMath::CeilToInt(Max*Fraction));
}

enum class EShape { Ball, Fan, Beam, Attackers, Farthest };
using FTargets=TArray<int32,TInlineAllocator<8>>;

struct FCast
{
    AVMPilot& P;
    AVMState& S;
    FVector Here,At;
    uint32 Color;

    // Pick a short ordered list before applying damage. A kill, a shield
    // break or a push cannot change who else the same attack will reach.
    FTargets Targets(FVector From,double Range,int Limit,EShape Shape=EShape::Ball) const
    {
        FTargets Result;
        const FVector Axis=(At-Here).GetSafeNormal();
        const double Length=Shape==EShape::Beam?S.Trace(From,Axis,float(Range)):Range;
        for(int I=0;I<S.Foes.Num();++I)
        {
            const auto& F=S.Foes[I];
            if(F.HP<=0 || (Shape==EShape::Attackers && (F.Boss || F.Attack<=0))) continue;
            const FVector To=Body(F),Offset=To-From;
            const double D=Offset.SizeSquared();
            if(D>Range*Range) continue;
            if(Shape==EShape::Fan && (Axis|Offset)<.64*FMath::Sqrt(D)) continue;
            if(Shape==EShape::Beam)
            {
                const double Depth=Offset|Axis;
                if(Depth<0 || Depth>Length || (Offset-Axis*Depth).SizeSquared()>110.*110.) continue;
            }
            int Slot=0;
            while(Slot<Result.Num())
            {
                const double Previous=FVector::DistSquared(Body(S.Foes[Result[Slot]]),From);
                if(Shape==EShape::Farthest?D>Previous:D<Previous) break;
                ++Slot;
            }
            if(Slot>=Limit || !S.Clear(From,To)) continue;
            if(Result.Num()==Limit) Result.Pop(EAllowShrinking::No);
            Result.Insert(I,Slot);
        }
        return Result;
    }

    // Always include the caster. Do not revive, buff downed players or
    // deliver support through cover.
    template<typename T>
    void Team(double Radius,T Benefit) const
    {
        Benefit(P);
        for(auto* Ally:S.Team())
        {
            if(Ally==&P || Ally->Kit.HP<=0) continue;
            const FVector To=Ally->Origin();
            if(FVector::DistSquared(Here,To)<=Radius*Radius && S.Clear(Here,To))
                Benefit(*Ally);
        }
    }

    void FireLine(bool Freeze) const
    {
        const auto Hits=Targets(Here,FVector::Distance(Here,At)+1000.,6,EShape::Beam);
        if(Hits.Num()) S.FX(Here,Body(S.Foes[Hits.Last()]),Color,0,-1);
        for(int I:Hits)
        {
            if(Freeze) Hold(S.Foes[I],2);
            S.DamageFoe(I,Freeze?100:210,Freeze?VM::Cold:VM::Void,&P);
        }
    }

    void Arc(int Contact) const
    {
        FTargets Hit;
        FVector From=At;
        // Start on the struck body if it survived, then favor shielded
        // targets. Each hop needs a clear path from the last body.
        while(Hit.Num()<4)
        {
            int Best=INDEX_NONE;
            double Score=TNumericLimits<double>::Max();
            for(int I=0;I<S.Foes.Num();++I)
            {
                const auto& F=S.Foes[I];
                if(F.HP<=0 || Hit.Contains(I)) continue;
                const FVector To=Body(F);
                const double D=FVector::DistSquared(From,To);
                if(D>700.*700.) continue;
                const double Value=I==Contact?-1.:D+(F.Shield>0?0.:500000.);
                if(Value>=Score || !S.Clear(From,To)) continue;
                Best=I;
                Score=Value;
            }
            if(Best==INDEX_NONE) break;
            Hit.Add(Best);
            const FVector End=Body(S.Foes[Best]);
            if(Best!=Contact) S.FX(From,End,Color,0,-1);
            S.DamageFoe(Best,140,VM::Shock,&P);
            From=End;
        }
    }
};
}

const FInfo& Info(int32 Id)
{
    return Moves[Id];
}

void Apply(AVMPilot& P,int32 Id,FVector At,int32 Contact)
{
    if(!P.HasAuthority() || !P.State || P.State->Run.Stage!=VM::Fight ||
        P.Kit.HP<=0 || Id<0 || Id>=Count) return;
    AVMState& S=*P.State;
    const FCast Cast{P,S,P.Origin(),At,Info(Id).Color};
    TGuardValue<bool> Secondary(P.Proc,true);
    switch(Id)
    {
    case 0: // Ramjet
    case 27: // Redline
    {
        const bool Ignite=Id==27;
        for(int I:Cast.Targets(Cast.Here,800,6,EShape::Fan))
        {
            auto& F=S.Foes[I];
            if(!Ignite && !F.Boss) F.RecoilTravel=(F.Pos-Cast.Here).GetSafeNormal2D()*300.;
            S.DamageFoe(I,Ignite?180:210,Ignite?VM::Heat:VM::Kinetic,&P);
        }
        if(Ignite) P.Rush=FMath::Max(P.Rush,3.f);
        break;
    }
    case 1: // Retort
        P.Guard=FMath::Max(P.Guard,2.f);
        for(int I:Cast.Targets(Cast.Here,700,6,EShape::Attackers))
        {
            auto& F=S.Foes[I];
            F.Interrupt();
            F.Wait=FMath::Max(F.Wait,.9f);
        }
        break;
    case 2: // Triage
    {
        AVMPilot* Weakest=&P;
        Cast.Team(1500,[&](AVMPilot& Ally)
        {
            if(Ally.Kit.HP/Ally.Kit.MaxHP()<Weakest->Kit.HP/Weakest->Kit.MaxHP()) Weakest=&Ally;
        });
        Weakest->Kit.Shield(28);
        Weakest->Guard=FMath::Max(Weakest->Guard,1.6f);
        if(Weakest!=&P) S.FX(Cast.Here,Weakest->Origin(),Cast.Color,0,-1);
        break;
    }
    case 3: // Adrenaline
        Cast.Team(1000,[](AVMPilot& Ally)
        {
            Load(Ally,.3f);
            Ally.Buff=FMath::Max(Ally.Buff,4.f);
        });
        break;
    case 4: // Tailwind
        P.DashCooldown=0;
        P.Energy=1;
        P.Rush=FMath::Max(P.Rush,4.f);
        break;
    case 5: // Crosswind
        P.Grenade=FMath::Max(0.f,P.Grenade-6);
        P.Guard=FMath::Max(P.Guard,2.f);
        break;
    case 6: // Flashpoint
        for(int I:Cast.Targets(At,500,5)) S.DamageFoe(I,145,VM::Heat,&P);
        break;
    case 7: // Bellows
        for(int I:Cast.Targets(Cast.Here,600,6))
        {
            const auto& F=S.Foes[I];
            const bool Lit=F.Burn>0 && (F.ElementMarks&1);
            S.DamageFoe(I,Lit?220:110,VM::Heat,&P);
        }
        break;
    case 8: // Long Orbit
        for(int I:Cast.Targets(At,700,6))
        {
            auto& F=S.Foes[I];
            const FVector Delta=At-F.Pos;
            if(!F.Boss && Delta.Size2D()>85.)
                F.RecoilTravel=Delta.GetSafeNormal2D()*(Delta.Size2D()-85.)*.85;
            Hold(F,2,true);
        }
        break;
    case 9: // Reclaimer
        for(int I:Cast.Targets(At,500,5))
        {
            S.DamageFoe(I,130,VM::Void,&P);
            P.Kit.Shield(6);
        }
        break;
    case 10: // Repulsor
        for(int I:Cast.Targets(Cast.Here,700,6))
        {
            auto& F=S.Foes[I];
            if(!F.Boss) F.RecoilTravel=(F.Pos-Cast.Here).GetSafeNormal2D()*350.;
            Hold(F,1.25f);
            S.DamageFoe(I,95,VM::Shock,&P);
        }
        break;
    case 11: // Borrowed Light
        Cast.Team(1000,[](AVMPilot& Ally)
        {
            Ally.Kit.Shield(12);
            // Extend a fresh six-second Shield field. A second Aegis cannot
            // stack the extension indefinitely or shorten a stronger guard.
            if(Ally.Guard<8.5f) Ally.Guard=FMath::Min(Ally.Guard+2.5f,8.5f);
        });
        break;
    case 12: // Grid Fault
        Cast.Arc(Contact);
        break;
    case 13: // Surge Return
        for(int I:Cast.Targets(Cast.Here,800,4))
        {
            S.FX(Cast.Here,Body(S.Foes[I]),Cast.Color,0,-1);
            S.DamageFoe(I,110,VM::Shock,&P);
            P.Skill=FMath::Max(0.f,P.Skill-1);
        }
        break;
    case 14: // Brittle
        for(int I:Cast.Targets(At,500,5))
        {
            const auto& F=S.Foes[I];
            S.DamageFoe(I,F.Slow>0 || F.Freeze>0?270:135,VM::Cold,&P);
        }
        break;
    case 15: // Cold Snap
        for(int I:Cast.Targets(Cast.Here,800,6)) Hold(S.Foes[I],2.4f);
        break;
    case 16: // Hollow Point
        Cast.FireLine(false);
        Load(P,.25f);
        break;
    case 17: // Veil
        P.Guard=FMath::Max(P.Guard,2.f);
        P.Buff=FMath::Max(P.Buff,4.f);
        break;
    case 18: // Wide Arc
        for(int I:Cast.Targets(Cast.Here,600,8)) S.DamageFoe(I,180,VM::Shock,&P);
        break;
    case 19: // Flourish
        P.Kit.Ammo=P.Kit.MaxAmmo();
        P.Guard=FMath::Max(P.Guard,1.f);
        break;
    case 20: // Shared Roots
        for(int I:Cast.Targets(At,500,5)) Hold(S.Foes[I],2,true);
        Cast.Team(1000,[](AVMPilot& Ally){Ally.Kit.Shield(15);});
        break;
    case 21: // Spore Ring
        for(int I:Cast.Targets(Cast.Here,700,6))
        {
            const auto& F=S.Foes[I];
            S.DamageFoe(I,F.HP<F.MaxHP*.5f?200:100,VM::Toxic,&P);
        }
        break;
    case 22: // Standoff
        if(S.Foes.IsValidIndex(Contact))
        {
            const auto& F=S.Foes[Contact];
            // The authoritative shot already reached this eye. A second ray
            // to the torso would reject a valid shot over low cover.
            if(F.HP>0) S.DamageFoe(Contact,400,VM::Kinetic,&P);
            if(F.HP<=0) P.Skill=FMath::Max(0.f,P.Skill-5);
        }
        break;
    case 23: // Rangefinder
        for(int I:Cast.Targets(Cast.Here,3500,3,EShape::Farthest))
        {
            S.FX(Cast.Here,Body(S.Foes[I]),Cast.Color,0,-1);
            S.DamageFoe(I,170,VM::Kinetic,&P);
        }
        break;
    case 24: // Mesh Link
        Cast.Team(1000,[](AVMPilot& Ally)
        {
            Ally.Energy=1;
            Ally.Grenade=FMath::Max(0.f,Ally.Grenade-4);
        });
        break;
    case 25: // Whiteout
        Cast.FireLine(true);
        break;
    case 26: // Last Stand
        P.Kit.Shield(P.Kit.HP<P.Kit.MaxHP()*.5f?50:25);
        P.Guard=FMath::Max(P.Guard,1.f);
        break;
    }
}
}
