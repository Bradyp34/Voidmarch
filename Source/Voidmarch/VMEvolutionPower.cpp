#include "VMEvolution.h"
#include "VMFollow.h"
#include "VMGame.h"

namespace VMEvolution
{
namespace
{
using FList=TArray<int32,TInlineAllocator<8>>;
enum class EPick { Near, Far, Weak, Strong, Shields, Line, Fan, Burning, Poisoned, Frozen, Rooted, Slowed };

FVector Center(const FVMFoe& F)
{
    return F.Pos+FVector(0,0,(F.Type==0?42:100)*F.Size());
}

bool Lit(const FVMFoe& F){return F.Burn>0 && (F.ElementMarks&1);}
void Cut(float& Timer,float Seconds){Timer=FMath::Max(0.f,Timer-Seconds);}
void Grant(float& Timer,float Seconds){Timer=FMath::Max(Timer,Seconds);}
void Reload(AVMPilot& P,int Percent)
{
    const int Limit=P.Kit.MaxAmmo();
    P.Kit.Ammo=FMath::Min(Limit,P.Kit.Ammo+(Limit*Percent+99)/100);
}

void Hold(FVMFoe& F,float Seconds,bool Root=false)
{
    if(F.ControlLock>0) return;
    float& Timer=Root?F.RootTime:F.Freeze;
    Grant(Timer,Seconds*(F.Boss?.25f:1.f));
    F.ControlLock=Timer+(F.Boss?6.f:2.5f);
    if(!Root) F.Interrupt();
}

void Pull(FVMFoe& F,FVector To)
{
    if(F.Boss || F.Vaulting() || F.Perch!=INDEX_NONE) return;
    const FVector Delta=To-F.Pos;
    if(Delta.Size2D()>120.) F.RecoilTravel=Delta.GetSafeNormal2D()*FMath::Min(400.,Delta.Size2D()-120.);
}

struct FCast
{
    AVMPilot& P;
    AVMState& S;
    const FVector Here,At;
    int Contact;
    uint32 Color;
    bool Mastered;
    int Power(int Base,int Max) const {return Mastered?Max:Base;}

    // Sort a bounded target list before any damage changes the order. For a
    // punch aimed down a slope, project the shockwave along the terrain.
    FList Find(FVector From,int Metres,int Limit,EPick Pick=EPick::Near) const
    {
        FList Result;
        double Scores[8]={};
        check(Limit>0 && Limit<=int(UE_ARRAY_COUNT(Scores)));
        const double RangeSq=FMath::Square(100.*Metres);
        const FVector Forward=(At-Here).GetSafeNormal2D();
        for(int I=0;I<S.Foes.Num();++I)
        {
            const auto& F=S.Foes[I];
            if(F.HP<=0) continue;
            const FVector To=Center(F),Delta=To-From;
            const double D=Delta.SizeSquared();
            if(D>RangeSq) continue;
            double Score=D;
            switch(Pick)
            {
            case EPick::Far: Score=-D; break;
            case EPick::Weak: Score=F.HP+F.Shield; break;
            case EPick::Strong: Score=-F.HP-F.Shield; break;
            case EPick::Shields: if(F.Shield<=0) Score+=RangeSq+1; break;
            case EPick::Line:
                if((Delta|Forward)<0 || (Delta-Forward*(Delta|Forward)).SizeSquared2D()>120.*120.) continue;
                break;
            case EPick::Fan:
                if(I!=Contact && (Delta|Forward)<.71*Delta.Size2D()) continue;
                break;
            case EPick::Burning: if(!Lit(F)) continue; break;
            case EPick::Poisoned: if(F.Burn<=0 || !(F.ElementMarks&2)) continue; break;
            case EPick::Frozen: if(F.Freeze<=0) continue; break;
            case EPick::Rooted: if(!F.RootTime) continue; break;
            case EPick::Slowed: if(F.Slow<=0 && F.Freeze<=0) continue; break;
            default: break;
            }
            int Slot=0;
            while(Slot<Result.Num() && Scores[Slot]<=Score) ++Slot;
            if(Slot>=Limit || !S.Clear(From,To)) continue;
            if(Result.Num()==Limit) Result.Pop(EAllowShrinking::No);
            for(int J=Result.Num();J>Slot;--J) Scores[J]=Scores[J-1];
            Scores[Slot]=Score;
            Result.Insert(I,Slot);
        }
        return Result;
    }

    void Hit(FVector From,int I,float Damage,int Element) const
    {
        const FVector To=Center(S.Foes[I]);
        if(FVector::DistSquared(From,To)>2500.) S.FX(From,To,Color,0,-1);
        S.DamageFoe(I,Damage,Element,&P);
    }
    // A chain may reach behind a corner only by walking connected, visible
    // links. Even a lethal first strike can conduct to a different enemy.
    void Chain(int Count,int Metres,float Damage,int Element,bool Shatter=false) const
    {
        FList Visited;
        FVector From=At;
        for(int N=0;N<Count;++N)
        {
            int Next=INDEX_NONE;
            for(int I:Find(From,Metres,Count))
                if(!Visited.Contains(I)){Next=I; break;}
            if(Next==INDEX_NONE) break;
            Visited.Add(Next);
            Hit(From,Next,Damage*(Shatter && S.Foes[Next].Freeze>0?2:1),Element);
            From=Center(S.Foes[Next]);
        }
    }
    template<typename T>
    void Squad(T Benefit) const
    {
        Benefit(P);
        for(auto* Ally:S.Team())
        {
            if(Ally==&P || Ally->Kit.HP<=0) continue;
            const auto To=Ally->Origin();
            if(FVector::DistSquared(Here,To)>1000000. || !S.Clear(Here,To)) continue;
            Benefit(*Ally);
            S.FX(Here,To,Color,0,-1);
        }
    }
};

// Two options per VMFollow move. Keep both ranks of the player-facing
// description and their combat implementation together.
struct FBranch
{
    FInfo Normal,Master;
    void (*Run)(const FCast&);
    constexpr FBranch(const TCHAR* Name,VMFollow::EStyle Style,uint32 Color,
        const TCHAR* Start,const TCHAR* Final,void (*Fn)(const FCast&)):
        Normal{Name,Start,Style,Color},Master{Name,Final,Style,Color},Run(Fn){}
};

constexpr FBranch Branches[]={

    // Vanguard / Ramjet
    {TEXT("Battering ram"),VMFollow::Impact,0xFFA455,
        TEXT("Pierce 5 enemies in a 12 m line for 180 kinetic damage."),
        TEXT("Pierce 5 enemies in a 12 m line for 260 kinetic damage."),
        [](const FCast& C){
            for(int I:C.Find(C.Here,12,5,EPick::Line))
                C.Hit(C.Here,I,C.Power(180,260),VM::Kinetic);
        }},
    {TEXT("Lockdown"),VMFollow::Frost,0x82E5FF,
        TEXT("Root up to 6 foes within 6 m of the impact for 2 s."),
        TEXT("Root up to 6 foes within 6 m of the impact for 3 s."),
        [](const FCast& C){
            for(int I:C.Find(C.At,6,6)) Hold(C.S.Foes[I],C.Power(2,3),true);
        }},

    // Vanguard / Retort
    {TEXT("Static tax"),VMFollow::Chain,0xFFCB59,
        TEXT("Shock 4 foes in 8 m for 115. Double against shields."),
        TEXT("Shock 4 foes in 8 m for 165. Double against shields."),
        [](const FCast& C){
            for(int I:C.Find(C.Here,8,4,EPick::Shields))
                C.Hit(C.Here,I,C.Power(115,165)*(C.S.Foes[I].Shield>0?2:1),VM::Shock);
        }},
    {TEXT("Shield relay"),VMFollow::Shield,0x6ADEFF,
        TEXT("Guard pilots in 10 m for 2 s and refill 25% of their magazines."),
        TEXT("Guard pilots in 10 m for 3 s and refill 40% of their magazines."),
        [](const FCast& C){
            C.Squad([&](AVMPilot& A){
                Grant(A.Guard,C.Power(2,3));
                Reload(A,C.Power(25,40));
            });
        }},

    // Mender / Triage
    {TEXT("Inoculation"),VMFollow::Wave,0xC2FA66,
        TEXT("Poison 5 foes in 7 m for 95. Each hit cuts ordnance cooldown by 1 s."),
        TEXT("Poison 5 foes in 7 m for 145. Each hit cuts ordnance cooldown by 1 s."),
        [](const FCast& C){
            for(int I:C.Find(C.Here,7,5))
            {
                C.Hit(C.Here,I,C.Power(95,145),VM::Toxic);
                Cut(C.P.Grenade,1);
            }
        }},
    {TEXT("Rally cry"),VMFollow::Heal,0x66FFD0,
        TEXT("Pilots in 10 m gain 18 shield and 27% speed for 3 s."),
        TEXT("Pilots in 10 m gain 30 shield and 27% speed for 5 s."),
        [](const FCast& C){
            C.Squad([&](AVMPilot& A){
                A.Kit.Shield(C.Power(18,30));
                Grant(A.Rush,C.Power(3,5));
            });
        }},

    // Mender / Adrenaline
    {TEXT("Vital drain"),VMFollow::Vortex,0xFF7299,
        TEXT("Poison the weakest foe near the hit for 240. Give 12 shield in 10 m."),
        TEXT("Poison the weakest foe near the hit for 365. Give 20 shield in 10 m."),
        [](const FCast& C){
            for(int I:C.Find(C.At,9,1,EPick::Weak))
            {
                C.Hit(C.At,I,C.Power(240,365),VM::Toxic);
                C.Squad([&](AVMPilot& A){A.Kit.Shield(C.Power(12,20));});
            }
        }},
    {TEXT("Field supplies"),VMFollow::Heal,0x79E9FF,
        TEXT("Restore stamina and cut ordnance cooldowns by 4 s in 10 m."),
        TEXT("Restore stamina and cut ordnance cooldowns by 6 s in 10 m."),
        [](const FCast& C){
            C.Squad([&](AVMPilot& A){
                A.Energy=1;
                Cut(A.Grenade,C.Power(4,6));
            });
        }},

    // Strider / Tailwind
    {TEXT("Live current"),VMFollow::Chain,0xFFE887,
        TEXT("Arc 160 shock damage to 3 foes, jumping up to 6 m per hit."),
        TEXT("Arc 160 shock damage to 5 foes, jumping up to 6 m per hit."),
        [](const FCast& C){
            C.Chain(C.Power(3,5),6,160,VM::Shock);
        }},
    {TEXT("Updraft"),VMFollow::Vortex,0x73EDFF,
        TEXT("Pull 5 foes within 7 m to the hit and slow them for 2 s."),
        TEXT("Pull 5 foes within 7 m to the hit and slow them for 3 s."),
        [](const FCast& C){
            for(int I:C.Find(C.At,7,5))
            {
                auto& F=C.S.Foes[I];
                Pull(F,C.At);
                Grant(F.Slow,C.Power(2,3));
                F.ElementMarks=(F.ElementMarks&~12)|8;
            }
        }},

    // Strider / Crosswind
    {TEXT("Sky strike"),VMFollow::Chain,0xFFCE68,
        TEXT("Strike the farthest foe within 20 m for 275 shock damage."),
        TEXT("Strike the farthest foe within 20 m for 425 shock damage."),
        [](const FCast& C){
            for(int I:C.Find(C.Here,20,1,EPick::Far)) C.Hit(C.Here,I,C.Power(275,425),VM::Shock);
        }},
    {TEXT("Gust ride"),VMFollow::Wave,0x76F2D6,
        TEXT("Refresh dash and stamina. Run 27% faster for 3 s."),
        TEXT("Refresh dash and stamina. Run 27% faster for 5 s."),
        [](const FCast& C){
            C.P.DashCooldown=0;
            C.P.Energy=1;
            Grant(C.P.Rush,C.Power(3,5));
        }},

    // Pyre / Flashpoint
    {TEXT("Firestorm"),VMFollow::Flame,0xFF763D,
        TEXT("Deal 85 fire damage to 5 foes in 7 m. Double on burning foes."),
        TEXT("Deal 135 fire damage to 5 foes in 7 m. Double on burning foes."),
        [](const FCast& C){
            for(int I:C.Find(C.At,7,5))
                C.Hit(C.At,I,C.Power(85,135)*(Lit(C.S.Foes[I])?2:1),VM::Heat);
        }},
    {TEXT("Cinder cage"),VMFollow::Shield,0xFFF085,
        TEXT("Root 5 burning foes in 7 m for 2 s. Gain 4 shield per target."),
        TEXT("Root 5 burning foes in 7 m for 3 s. Gain 6 shield per target."),
        [](const FCast& C){
            for(int I:C.Find(C.At,7,5,EPick::Burning))
            {
                Hold(C.S.Foes[I],C.Power(2,3),true);
                C.P.Kit.Shield(C.Power(4,6));
            }
        }},

    // Pyre / Bellows
    {TEXT("Kindling"),VMFollow::Flame,0xFF543A,
        TEXT("Hit the 3 farthest foes within 16 m for 155 fire damage."),
        TEXT("Hit the 3 farthest foes within 16 m for 235 fire damage."),
        [](const FCast& C){
            for(int I:C.Find(C.Here,16,3,EPick::Far))
                C.Hit(C.Here,I,C.Power(155,235),VM::Heat);
        }},
    {TEXT("Heat exchanger"),VMFollow::Heal,0xF9C87F,
        TEXT("Each burning foe in 8 m restores 10% ammo and 1 s ordnance. Max 5."),
        TEXT("Each burning foe in 8 m restores 16% ammo and 1 s ordnance. Max 5."),
        [](const FCast& C){
            const int N=C.Find(C.Here,8,5,EPick::Burning).Num();
            Reload(C.P,N*C.Power(10,16));
            Cut(C.P.Grenade,N);
        }},

    // Catalyst / Long Orbit
    {TEXT("Tidal crush"),VMFollow::Vortex,0xCE82FF,
        TEXT("Blast 6 foes in 7 m for 95 void. Double against rooted foes."),
        TEXT("Blast 6 foes in 7 m for 145 void. Double against rooted foes."),
        [](const FCast& C){
            for(int I:C.Find(C.At,7,6))
                C.Hit(C.At,I,C.Power(95,145)*(C.S.Foes[I].RootTime>0?2:1),VM::Void);
        }},
    {TEXT("Gravity feed"),VMFollow::Shield,0x72E1FF,
        TEXT("Rooted foes in 7 m grant 4 shield and load 8% ammo each. Max 6."),
        TEXT("Rooted foes in 7 m grant 6 shield and load 12% ammo each. Max 6."),
        [](const FCast& C){
            const int N=C.Find(C.At,7,6,EPick::Rooted).Num();
            C.P.Kit.Shield(N*C.Power(4,6));
            Reload(C.P,N*C.Power(8,12));
        }},

    // Catalyst / Reclaimer
    {TEXT("Rift drag"),VMFollow::Vortex,0xE488FF,
        TEXT("Pull 5 foes in 9 m to the hit for 120 void damage."),
        TEXT("Pull 5 foes in 9 m to the hit for 185 void damage."),
        [](const FCast& C){
            for(int I:C.Find(C.At,9,5))
            {
                Pull(C.S.Foes[I],C.At);
                C.Hit(C.At,I,C.Power(120,185),VM::Void);
            }
        }},
    {TEXT("Life conduit"),VMFollow::Heal,0x63EFBF,
        TEXT("Pilots in 10 m gain 4 shield per slowed foe near the hit. Max 5."),
        TEXT("Pilots in 10 m gain 6 shield per slowed foe near the hit. Max 5."),
        [](const FCast& C){
            const int N=C.Find(C.At,6,5,EPick::Slowed).Num();
            if(N) C.Squad([&](AVMPilot& A){A.Kit.Shield(N*C.Power(4,6));});
        }},

    // Aegis / Repulsor
    {TEXT("Shell shock"),VMFollow::Impact,0xFF9886,
        TEXT("Hit 6 foes in 8 m for 95 kinetic damage. Double if stunned."),
        TEXT("Hit 6 foes in 8 m for 155 kinetic damage. Double if stunned."),
        [](const FCast& C){
            for(int I:C.Find(C.Here,8,6))
                C.Hit(C.Here,I,C.Power(95,155)*(C.S.Foes[I].Freeze>0?2:1),VM::Kinetic);
        }},
    {TEXT("Damping field"),VMFollow::Shield,0x61CFFF,
        TEXT("Each stunned foe in 8 m grants 4 shield. Refresh your dash. Max 5."),
        TEXT("Each stunned foe in 8 m grants 7 shield. Refresh your dash. Max 5."),
        [](const FCast& C){
            const int N=C.Find(C.Here,8,5,EPick::Frozen).Num();
            C.P.Kit.Shield(N*C.Power(4,7));
            C.P.DashCooldown=0;
        }},

    // Aegis / Borrowed Light
    {TEXT("Prism cannon"),VMFollow::Chain,0xFFF58B,
        TEXT("Zap the toughest foe in 12 m for 300 shock. Reload 25%."),
        TEXT("Zap the toughest foe in 12 m for 475 shock. Reload 25%."),
        [](const FCast& C){
            for(int I:C.Find(C.Here,12,1,EPick::Strong))
                C.Hit(C.Here,I,C.Power(300,475),VM::Shock);
            Reload(C.P,25);
        }},
    {TEXT("Power reserve"),VMFollow::Heal,0x76F5C3,
        TEXT("Refill 35% ammo and cut ordnance cooldowns by 3 s in 10 m."),
        TEXT("Refill 55% ammo and cut ordnance cooldowns by 5 s in 10 m."),
        [](const FCast& C){
            C.Squad([&](AVMPilot& A){
                Reload(A,C.Power(35,55));
                Cut(A.Grenade,C.Power(3,5));
            });
        }},

    // Sentinel / Grid Fault
    {TEXT("Spark gap"),VMFollow::Chain,0xFFE855,
        TEXT("Strike 3 foes in 12 m for 155 shock, targeting shields first."),
        TEXT("Strike 5 foes in 12 m for 155 shock, targeting shields first."),
        [](const FCast& C){
            for(int I:C.Find(C.At,12,C.Power(3,5),EPick::Shields))
                C.Hit(C.At,I,155,VM::Shock);
        }},
    {TEXT("Arc trap"),VMFollow::Frost,0x67DDFF,
        TEXT("Stun the 4 foes nearest your hit for 1.5 s within 8 m."),
        TEXT("Stun the 4 foes nearest your hit for 2.5 s within 8 m."),
        [](const FCast& C){
            for(int I:C.Find(C.At,8,4)) Hold(C.S.Foes[I],C.Mastered?2.5f:1.5f);
        }},

    // Sentinel / Surge Return
    {TEXT("Polarity"),VMFollow::Vortex,0xE79AFE,
        TEXT("Drag 4 enemies within 9 m toward you for 130 shock damage."),
        TEXT("Drag 4 enemies within 9 m toward you for 205 shock damage."),
        [](const FCast& C){
            for(int I:C.Find(C.Here,9,4))
            {
                Pull(C.S.Foes[I],C.Here);
                C.Hit(C.Here,I,C.Power(130,205),VM::Shock);
            }
        }},
    {TEXT("Arc battery"),VMFollow::Shield,0xFFF296,
        TEXT("Each foe in 8 m gives pilots in 10 m 6% ammo and 1 s ordnance. Max 4."),
        TEXT("Each foe in 8 m gives pilots in 10 m 10% ammo and 1 s ordnance. Max 4."),
        [](const FCast& C){
            const int N=C.Find(C.Here,8,4).Num();
            if(N) C.Squad([&](AVMPilot& A){
                Reload(A,N*C.Power(6,10));
                Cut(A.Grenade,N);
            });
        }},

    // Rime / Brittle
    {TEXT("Shard lance"),VMFollow::Frost,0x84D8FF,
        TEXT("Pierce 5 foes in a 10 m line for 100 cold. Double if slowed."),
        TEXT("Pierce 5 foes in a 10 m line for 155 cold. Double if slowed."),
        [](const FCast& C){
            for(int I:C.Find(C.Here,10,5,EPick::Line))
                C.Hit(C.Here,I,C.Power(100,155)*(C.S.Foes[I].Slow>0?2:1),VM::Cold);
        }},
    {TEXT("Snowdrift"),VMFollow::Wave,0xC8AEFF,
        TEXT("Freeze 5 foes within 6 m of the impact for 1.5 s. Restore stamina."),
        TEXT("Freeze 5 foes within 6 m of the impact for 2.5 s. Restore stamina."),
        [](const FCast& C){
            for(int I:C.Find(C.At,6,5)) Hold(C.S.Foes[I],C.Mastered?2.5f:1.5f);
            C.P.Energy=1;
        }},

    // Rime / Cold Snap
    {TEXT("Hailstones"),VMFollow::Frost,0x96DEFF,
        TEXT("Strike 6 frozen foes in 8 m for 155 cold. Gain 3 shield per hit."),
        TEXT("Strike 6 frozen foes in 8 m for 235 cold. Gain 3 shield per hit."),
        [](const FCast& C){
            for(int I:C.Find(C.Here,8,6,EPick::Frozen))
            {
                C.Hit(C.Here,I,C.Power(155,235),VM::Cold);
                C.P.Kit.Shield(3);
            }
        }},
    {TEXT("Ice vault"),VMFollow::Shield,0xC9ACFF,
        TEXT("Gain 2 s of guard. Each frozen foe in 8 m cuts ordnance by 1 s. Max 5."),
        TEXT("Gain 3 s of guard. Each frozen foe in 8 m cuts ordnance by 1 s. Max 5."),
        [](const FCast& C){
            Grant(C.P.Guard,C.Power(2,3));
            Cut(C.P.Grenade,C.Find(C.Here,8,5,EPick::Frozen).Num());
        }},

    // Vesper / Hollow Point
    {TEXT("Rift fan"),VMFollow::Vortex,0xC897FF,
        TEXT("Spray a 9 m cone beyond the hit for 155 void damage to 5 foes."),
        TEXT("Spray a 9 m cone beyond the hit for 235 void damage to 5 foes."),
        [](const FCast& C){
            for(int I:C.Find(C.At,9,5,EPick::Fan))
                C.Hit(C.At,I,C.Power(155,235),VM::Void);
        }},
    {TEXT("Shade step"),VMFollow::Shield,0x7FE7FA,
        TEXT("Gain 2 s of guard and sprint 27% faster for 4 s. Refresh dash."),
        TEXT("Gain 3 s of guard and sprint 27% faster for 6 s. Refresh dash."),
        [](const FCast& C){
            Grant(C.P.Guard,C.Power(2,3));
            Grant(C.P.Rush,C.Power(4,6));
            C.P.DashCooldown=0;
        }},

    // Vesper / Veil
    {TEXT("Shadow fang"),VMFollow::Impact,0xE483FF,
        TEXT("Deal 300 void to the weakest foe in 10 m. A kill loads 50%."),
        TEXT("Deal 465 void to the weakest foe in 10 m. A kill loads 50%."),
        [](const FCast& C){
            for(int I:C.Find(C.Here,10,1,EPick::Weak))
            {
                C.Hit(C.Here,I,C.Power(300,465),VM::Void);
                if(C.S.Foes[I].HP<=0) Reload(C.P,50);
            }
        }},
    {TEXT("Vanish"),VMFollow::Vortex,0x759BFF,
        TEXT("Stun up to 6 nearby foes for 1.5 s within 7 m. Refill stamina."),
        TEXT("Stun up to 6 nearby foes for 2.5 s within 7 m. Refill stamina."),
        [](const FCast& C){
            for(int I:C.Find(C.Here,7,6)) Hold(C.S.Foes[I],C.Mastered?2.5f:1.5f);
            C.P.Energy=1;
        }},

    // Vector / Wide Arc
    {TEXT("Crosscut"),VMFollow::Impact,0xFFAB72,
        TEXT("Strike the toughest foe in 6 m for 285 shock. Restore 40% ammo."),
        TEXT("Strike the toughest foe in 6 m for 445 shock. Restore 40% ammo."),
        [](const FCast& C){
            for(int I:C.Find(C.Here,6,1,EPick::Strong))
                C.Hit(C.Here,I,C.Power(285,445),VM::Shock);
            Reload(C.P,40);
        }},
    {TEXT("Magnetic grip"),VMFollow::Vortex,0x8AA8FF,
        TEXT("Pull 6 enemies in 8 m toward you and root them for 2 s."),
        TEXT("Pull 6 enemies in 8 m toward you and root them for 3 s."),
        [](const FCast& C){
            for(int I:C.Find(C.Here,8,6))
            {
                Pull(C.S.Foes[I],C.Here);
                Hold(C.S.Foes[I],C.Power(2,3),true);
            }
        }},

    // Vector / Flourish
    {TEXT("Blade dance"),VMFollow::Flame,0xFF7458,
        TEXT("Ignite up to 3 foes in 7 m for 165 fire. Each hit cuts dash by 1 s."),
        TEXT("Ignite up to 5 foes in 7 m for 165 fire. Each hit cuts dash by 1 s."),
        [](const FCast& C){
            for(int I:C.Find(C.At,7,C.Power(3,5)))
            {
                C.Hit(C.At,I,165,VM::Heat);
                Cut(C.P.DashCooldown,1);
            }
        }},
    {TEXT("Time slice"),VMFollow::Wave,0x66ECFF,
        TEXT("Cut your active cooldown by 3 s. Run 27% faster for 3 s."),
        TEXT("Cut your active cooldown by 5 s. Run 27% faster for 5 s."),
        [](const FCast& C){
            Cut(C.P.Skill,C.Power(3,5));
            Grant(C.P.Rush,C.Power(3,5));
        }},

    // Warden / Shared Roots
    {TEXT("Nettle swarm"),VMFollow::Wave,0xCFFD5D,
        TEXT("Poison 5 foes near the hit for 90 in 6 m. Double if rooted."),
        TEXT("Poison 5 foes near the hit for 145 in 6 m. Double if rooted."),
        [](const FCast& C){
            for(int I:C.Find(C.At,6,5))
                C.Hit(C.At,I,C.Power(90,145)*(C.S.Foes[I].RootTime>0?2:1),VM::Toxic);
        }},
    {TEXT("Forest chorus"),VMFollow::Heal,0x68F0BB,
        TEXT("Give pilots in 10 m 35% more damage for 3 s and refill stamina."),
        TEXT("Give pilots in 10 m 35% more damage for 5 s and refill stamina."),
        [](const FCast& C){
            C.Squad([&](AVMPilot& A){
                Grant(A.Buff,C.Power(3,5));
                A.Energy=1;
            });
        }},

    // Warden / Spore Ring
    {TEXT("Blight trail"),VMFollow::Chain,0xCBF064,
        TEXT("Spread 140 toxin to 4 foes, jumping up to 10 m per hit."),
        TEXT("Spread 215 toxin to 4 foes, jumping up to 10 m per hit."),
        [](const FCast& C){
            C.Chain(4,10,C.Power(140,215),VM::Toxic);
        }},
    {TEXT("Antidote"),VMFollow::Heal,0x72E5D8,
        TEXT("Pilots in 10 m gain 4 shield per poisoned foe in 7 m. Max 5."),
        TEXT("Pilots in 10 m gain 7 shield per poisoned foe in 7 m. Max 5."),
        [](const FCast& C){
            const int N=C.Find(C.Here,7,5,EPick::Poisoned).Num();
            if(N) C.Squad([&](AVMPilot& A){A.Kit.Shield(N*C.Power(4,7));});
        }},

    // Harrier / Standoff
    {TEXT("Dead reckoning"),VMFollow::Impact,0xFF9753,
        TEXT("Hit again for 265 kinetic. If it died, hit a foe within 12 m."),
        TEXT("Hit again for 390 kinetic. If it died, hit a foe within 12 m."),
        [](const FCast& C){
            if(C.S.Foes.IsValidIndex(C.Contact) && C.S.Foes[C.Contact].HP>0)
                C.Hit(C.At,C.Contact,C.Power(265,390),VM::Kinetic);
            else for(int I:C.Find(C.At,12,1)) C.Hit(C.At,I,C.Power(265,390),VM::Kinetic);
        }},
    {TEXT("Perch"),VMFollow::Shield,0xA7C5FF,
        TEXT("Load 40% ammo. Refresh dash and gain 1.5 s of guard."),
        TEXT("Load 65% ammo. Refresh dash and gain 2.5 s of guard."),
        [](const FCast& C){
            Reload(C.P,C.Power(40,65));
            C.P.DashCooldown=0;
            Grant(C.P.Guard,C.Mastered?2.5f:1.5f);
        }},

    // Harrier / Rangefinder
    {TEXT("Hunt leader"),VMFollow::Impact,0xFF975C,
        TEXT("Deal 250 kinetic to the toughest foe in 35 m. Double beyond 12 m."),
        TEXT("Deal 390 kinetic to the toughest foe in 35 m. Double beyond 12 m."),
        [](const FCast& C){
            for(int I:C.Find(C.Here,35,1,EPick::Strong))
            {
                const bool Far=FVector::DistSquared(C.Here,Center(C.S.Foes[I]))>1200.*1200.;
                C.Hit(C.Here,I,C.Power(250,390)*(Far?2:1),VM::Kinetic);
            }
        }},
    {TEXT("Cover fire"),VMFollow::Frost,0xBBD6FF,
        TEXT("Freeze 4 pursuers in 9 m for 2 s. Each cuts dash cooldown by 1 s."),
        TEXT("Freeze 4 pursuers in 9 m for 3 s. Each cuts dash cooldown by 1 s."),
        [](const FCast& C){
            for(int I:C.Find(C.Here,9,4))
            {
                Hold(C.S.Foes[I],C.Power(2,3));
                Cut(C.P.DashCooldown,1);
            }
        }},

    // Relay / Mesh Link
    {TEXT("Group discharge"),VMFollow::Chain,0xFFD560,
        TEXT("Each pilot in 10 m shocks a foe within 9 m for 210 damage."),
        TEXT("Each pilot in 10 m shocks a foe within 9 m for 320 damage."),
        [](const FCast& C){
            C.Squad([&](AVMPilot& A){
                const FVector From=A.Origin();
                for(int I:C.Find(From,9,1)) C.Hit(From,I,C.Power(210,320),VM::Shock);
            });
        }},
    {TEXT("Lifeline dash"),VMFollow::Shield,0x84FFCE,
        TEXT("Refresh dash and grant 1.5 s of guard to pilots within 10 m."),
        TEXT("Refresh dash and grant 2.5 s of guard to pilots within 10 m."),
        [](const FCast& C){
            C.Squad([&](AVMPilot& A){
                A.DashCooldown=0;
                Grant(A.Guard,C.Mastered?2.5f:1.5f);
            });
        }},

    // Relay / Whiteout
    {TEXT("Storm front"),VMFollow::Frost,0x7AC9FF,
        TEXT("Chain 110 shock across 5 foes in 7 m jumps. Double if frozen."),
        TEXT("Chain 170 shock across 5 foes in 7 m jumps. Double if frozen."),
        [](const FCast& C){
            C.Chain(5,7,C.Power(110,170),VM::Shock,true);
        }},
    {TEXT("Frost bridge"),VMFollow::Heal,0x6CF9C2,
        TEXT("Frozen foes near the hit refill 8% ammo per pilot in 10 m. Max 5."),
        TEXT("Frozen foes near the hit refill 12% ammo per pilot in 10 m. Max 5."),
        [](const FCast& C){
            const int N=C.Find(C.At,7,5,EPick::Frozen).Num();
            if(N) C.Squad([&](AVMPilot& A){Reload(A,N*C.Power(8,12));});
        }},

    // Bastion / Last Stand
    {TEXT("Vendetta"),VMFollow::Flame,0xFF8647,
        TEXT("Burn 4 foes in 8 m for 110 plus 1 damage per missing HP."),
        TEXT("Burn 4 foes in 8 m for 170 plus 1 damage per missing HP."),
        [](const FCast& C){
            const float Damage=C.Power(110,170)+FMath::Max(0.f,C.P.Kit.MaxHP()-C.P.Kit.HP);
            for(int I:C.Find(C.Here,8,4)) C.Hit(C.Here,I,Damage,VM::Heat);
        }},
    {TEXT("Hold the line"),VMFollow::Shield,0xFCE074,
        TEXT("Guard pilots in 10 m for 2 s. Below half HP, gain 24 shield."),
        TEXT("Guard pilots in 10 m for 3 s. Below half HP, gain 40 shield."),
        [](const FCast& C){
            C.Squad([&](AVMPilot& A){
                Grant(A.Guard,C.Power(2,3));
                if(A.Kit.HP<A.Kit.MaxHP()*.5f) A.Kit.Shield(C.Power(24,40));
            });
        }},

    // Bastion / Redline
    {TEXT("Furnace roar"),VMFollow::Flame,0xFF725B,
        TEXT("Burn 6 foes in 6 m for 120. Double below 25% magazine capacity."),
        TEXT("Burn 6 foes in 6 m for 185. Double below 25% magazine capacity."),
        [](const FCast& C){
            const bool Low=C.P.Kit.Ammo*4<C.P.Kit.MaxAmmo();
            for(int I:C.Find(C.Here,6,6))
                C.Hit(C.Here,I,C.Power(120,185)*(Low?2:1),VM::Heat);
        }},
    {TEXT("Furnace heart"),VMFollow::Heal,0xFEE98E,
        TEXT("Burning foes in 8 m grant 5 shield and cut active by 1 s. Max 4."),
        TEXT("Burning foes in 8 m grant 8 shield and cut active by 1 s. Max 4."),
        [](const FCast& C){
            const int N=C.Find(C.Here,8,4,EPick::Burning).Num();
            C.P.Kit.Shield(N*C.Power(5,8));
            Cut(C.P.Skill,N);
        }},
};
static_assert(UE_ARRAY_COUNT(Branches)==2*VMFollow::Count);
}

const FInfo& Info(int32 Id,int32 Option,int32 Rank)
{
    static constexpr FInfo None{TEXT(""),TEXT(""),VMFollow::Impact,0xFFFFFF};
    if(Id<0 || Id>=VMFollow::Count || Option<1 || Option>2 || Rank<2 || Rank>3) return None;
    const auto& Branch=Branches[2*Id+Option-1];
    return Rank==3?Branch.Master:Branch.Normal;
}

void Apply(AVMPilot& P,int32 Id,FVector At,int32 Contact)
{
    if(!P.HasAuthority() || !P.State || P.State->Run.Stage!=VM::Fight || P.Kit.HP<=0 ||
        Id<0 || Id>=VMFollow::Count || Id!=VMFollow::IdFor(P.Kit)) return;
    const int Option=Choice(P.Kit);
    if(Option<1 || Option>2) return;
    const auto Action=VMFollow::Info(Id).Action;
    if((Action==VMFollow::Shot || Action==VMFollow::Eye || Action==VMFollow::Melee) &&
        !P.State->Foes.IsValidIndex(Contact)) return;
    const auto& Branch=Branches[2*Id+Option-1];
    TGuardValue<bool> Secondary(P.Proc,true);
    Branch.Run({P,*P.State,P.Origin(),At,Contact,Branch.Normal.Color,P.Kit.Rank==3});
}
}
