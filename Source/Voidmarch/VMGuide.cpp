#include "VMGuide.h"
#include "VMExtras.h"
#include "VMArmory.h"
#include "VMMelee.h"

namespace VMGuide
{
namespace
{
bool Valid(int Book,int Slot)
{
    return Book>=0 && Book<int(UE_ARRAY_COUNT(VM::ArchiveRows)) && Slot>=0 && Slot<VM::ArchiveRows[Book];
}

FEntry OperatorCard(int Id)
{
    // The Archive shows the stock abilities. The roster handles variants.
    constexpr const TCHAR* Actions[]={
        TEXT("Blast nearby enemies back and stagger them."),
        TEXT("Give standing squad members 50 shield for 8s."),
        TEXT("Refill ammo, stamina and ordnance. Boost for 7s."),
        TEXT("Ignite foes. Refill stamina and boost for 5s."),
        TEXT("Cut ordnance cooldown 1.5s per hit, up to 6s."),
        TEXT("Guard all standing squad members for 6s."),
        TEXT("Arc lightning through up to four enemies."),
        TEXT("Aim a cryo blast to slow enemies for 2.8s."),
        TEXT("Pull enemies close and gain 1.8s of guard."),
        TEXT("Strike ahead with shock and boost for 4s."),
        TEXT("Poison foes. Give the squad 44 shield for 8s."),
        TEXT("Reload. Aimed shots pierce for 8s except blasts."),
        TEXT("Freeze foes for 2.25s. Bosses thaw in 0.32s."),
        TEXT("Blast nearby foes and guard the squad for 3s.")
    };
    constexpr const TCHAR* Passives[]={
        TEXT("Take 16% less damage."),
        TEXT("Start each fight with 15 shield for 8s."),
        TEXT("Recover 50% stamina per second."),
        TEXT("Incendiary hits deal 35% more damage."),
        TEXT("Void hits cut tactical cooldown 0.45s."),
        TEXT("Take 16% less damage."),
        TEXT("Shock deals 3.5x damage to shields."),
        TEXT("Cryo slows last 2.8s."),
        TEXT("Void kills grant 1.8s of guard."),
        TEXT("Melee kills refill your magazine."),
        TEXT("Gain 3 shield on each kill."),
        TEXT("Reduce weapon spread by 28%."),
        TEXT("Kills refill your stamina."),
        TEXT("Take 16% less damage.")
    };
    static_assert(UE_ARRAY_COUNT(Actions)==UE_ARRAY_COUNT(VM::Ops));
    static_assert(UE_ARRAY_COUNT(Passives)==UE_ARRAY_COUNT(VM::Ops));
    const auto& Op=VM::Ops[Id];
    return {FString::Printf(TEXT("%.0f HP  /  %.0f%% speed  /  %s (19s)"),Op.HP,Op.Speed*100,Op.Skill),
        Actions[Id],FString::Printf(TEXT("%s / %s"),Op.Trait,Passives[Id])};
}

FEntry GunCard(int Id)
{
    constexpr const TCHAR* Use[]={
        TEXT("Aim down sights for a precise stream of fire."),
        TEXT("Close the gap to land all nine burning pellets."),
        TEXT("Line up shielded foes for a piercing shot."),
        TEXT("A center needle hit splashes toxin over 1.7 m."),
        TEXT("Sweep the beam through a line of enemies."),
        TEXT("Fire at the floor to ignite a group within 3.2 m."),
        TEXT("Strip shields up close with ten shock pellets."),
        TEXT("Pierce a whole row and slow each target."),
        TEXT("Hit with the center dart to chill nearby foes."),
        TEXT("Punch through a line with one heavy void round."),
        TEXT("Slow a charging group with ten cryo pellets."),
        TEXT("Spread poison at close range with eight pellets."),
        TEXT("Fire two void rounds for the cost of one."),
        TEXT("Aim for weak spots on distant shielded targets."),
        TEXT("Sustain rapid shock fire with a 48-round mag."),
        TEXT("Land all four void rounds by firing up close."),
        TEXT("Overlap five shock blasts to strip shields."),
        TEXT("Three cryo rounds per shot slow a moving pack."),
        TEXT("Hold a lane with 90 rounds between reloads."),
        TEXT("Rapid volleys. Center hits splash poison."),
        TEXT("Quick reloads keep the poison on your target."),
        TEXT("Spray three rounds at once to ignite a group."),
        TEXT("Hit the ground for a heavy 3.2 m kinetic blast."),
        TEXT("Pierce shielded lines with a heavy shock round.")
    };
    static_assert(UE_ARRAY_COUNT(Use)==UE_ARRAY_COUNT(VM::Guns));
    const auto& Gun=VM::Guns[Id];
    const TCHAR* Unit=Gun.Family==5?TEXT("blast damage"):TEXT("damage");
    const FString Damage=Gun.Lanes>1?
        FString::Printf(TEXT("%d x %.0f %s"),Gun.Lanes,Gun.Impact,Unit):
        FString::Printf(TEXT("%.0f %s"),Gun.Impact,Unit);
    return {FString::Printf(TEXT("%s  /  %s  /  %s"),VM::Elements[Gun.Element],VM::Families[Gun.Family],*Damage),
        Use[Id],FString::Printf(TEXT("%d rounds  /  %.0f RPM  /  %.2fs reload"),Gun.Clip,60./Gun.Period,Gun.Load)};
}

FEntry BladeCard(int Id)
{
    const auto& Blade=VMMelee::Stats[Id];
    constexpr const TCHAR* Use[]={
        TEXT("Close the gap and strike in quick succession."),
        TEXT("Swing into the middle of a tight group."),
        TEXT("Strike shielded enemies from spear range."),
        TEXT("Slow an approaching enemy with a cryo strike."),
        TEXT("Cut into shields with a close void strike.")
    };
    static_assert(UE_ARRAY_COUNT(Use)==UE_ARRAY_COUNT(VM::Blades));
    return {FString::Printf(TEXT("%s melee  /  %.0f damage  /  %.2fs swing"),
            VM::Elements[Blade.Element],Blade.Damage,Blade.Interval),
        Use[Id],FString::Printf(TEXT("%.2f m to impact  /  %.2f m radius"),Blade.Reach*.01,Blade.Radius*.01)};
}

struct FCopy { const TCHAR* A; const TCHAR* B; const TCHAR* C; };
constexpr FCopy Ordnance[]={
    {TEXT("Kinetic grenade  /  204 damage  /  9s cooldown"),
        TEXT("Bank it off walls or hit a target directly."),TEXT("The fuse detonates a 4.28 m blast.")},
    {TEXT("Shock grenade  /  165 damage  /  9s cooldown"),
        TEXT("Detonates on contact in a 4.95 m radius."),TEXT("Shock deals 2.1x damage to shields.")},
    {TEXT("Fire spell  /  172 damage  /  9s cooldown"),
        TEXT("Ignite enemies within 5.31 m of your target."),TEXT("Burning lasts 2.6s.")},
    {TEXT("Cryo spell  /  136 damage  /  9s cooldown"),
        TEXT("Chill enemies within 5.2 m of your target."),TEXT("Slows movement for 1.45s.")},
    {TEXT("Toxin spell  /  144 damage  /  9s cooldown"),
        TEXT("Poison enemies within a 5.72 m radius."),TEXT("Deals extra damage to armored enemies.")},
    {TEXT("Void spell  /  104 damage  /  9s cooldown"),
        TEXT("Pull enemies toward a point within 18.5 m."),TEXT("The pull reaches 6.45 m from the center.")},
    {TEXT("Void spell  /  85 damage  /  9s cooldown"),
        TEXT("Gather spread-out enemies in a 7.36 m radius."),TEXT("A wide field trades damage for reach.")},
    {TEXT("Shield spell  /  36 shield  /  18s cooldown"),
        TEXT("Protect all standing pilots for 8 seconds."),TEXT("Shields stack to 75. New shields refresh the timer.")},
    {TEXT("Cryo grenade  /  132 damage  /  9s cooldown"),
        TEXT("Freeze foes within 4.6 m on contact for 1.6s."),TEXT("Bosses thaw in 0.28s.")},
    {TEXT("Void grenade  /  120 damage  /  9s cooldown"),
        TEXT("Bounce it off walls to reach behind cover."),TEXT("The blast draws enemies in from 6.7 m.")},
    {TEXT("Shock spell  /  292 damage  /  9s cooldown"),
        TEXT("Focus lightning in a tight 2.6 m radius."),TEXT("Shock deals 2.1x damage to shields.")},
    {TEXT("Fire spell  /  124 damage  /  9s cooldown"),
        TEXT("Ignite enemies in a 6.3 m radius."),TEXT("A burning target boosts the whole blast by 65%.")}
};
static_assert(UE_ARRAY_COUNT(Ordnance)==UE_ARRAY_COUNT(VM::Powers));

constexpr FCopy Augments[]={
    {TEXT("Start each expedition with 45 salvage."),TEXT("Spend it on upgrades or mystery relics."),
        TEXT("Resuming keeps your existing salvage.")},
    {TEXT("Start with 12% more weapon damage."),TEXT("Applies to both gunfire and melee attacks."),
        TEXT("The bonus stays when you change weapons.")},
    {TEXT("Start with 20% more magazine capacity."),TEXT("Carry more rounds between reloads."),
        TEXT("Capacity scales with the gun you equip.")},
    {TEXT("Start with 25% more ordnance damage."),TEXT("Grenades and attack spells gain blast radius."),
        TEXT("Shield spells keep their normal strength.")}
};
static_assert(UE_ARRAY_COUNT(Augments)==UE_ARRAY_COUNT(VM::Augments));
constexpr const TCHAR* Finishes[]={
    TEXT("Warm brass accents on your armor and gun."),
    TEXT("Glacial turquoise on your armor and gun."),
    TEXT("Violet accents on your armor and gun.")
};
static_assert(UE_ARRAY_COUNT(Finishes)+1==UE_ARRAY_COUNT(VM::Coats));
}

FString Title(int Book,int Slot)
{
    if(!Valid(Book,Slot)) return {};
    FString Name=VM::UnlockName(Book,Slot);
    if(Book==3)
    {
        int Cut;
        if(Name.FindChar('/',Cut)) return Name.Left(Cut).TrimEnd();
    }
    return Name;
}

FEntry Equipment(int Panel,int Id)
{
    if(Id<0) return {};
    if(Panel==VMArmory::Gun && Id<int(UE_ARRAY_COUNT(VM::Guns))) return GunCard(Id);
    if(Panel==VMArmory::Blade && Id<int(UE_ARRAY_COUNT(VM::Blades))) return BladeCard(Id);
    if(Panel!=VMArmory::Ordnance || Id>=int(UE_ARRAY_COUNT(Ordnance))) return {};
    const auto& Row=Ordnance[Id];
    return {Row.A,Row.B,Row.C};
}

FEntry Describe(int Book,int Slot)
{
    if(!Valid(Book,Slot)) return {};
    if(Book==0) return OperatorCard(Slot+2);
    if(Book==1) return GunCard(VM::GunId(Slot));
    if(Book==2 && Slot<3) return BladeCard(Slot+2);
    if(Book==4) return {Finishes[Slot],TEXT("Cosmetic only. Combat stats stay the same."),
        TEXT("Choose Factory to restore the original colors.")};
    const auto& Row=Book==3?Augments[Slot]:Ordnance[VM::PowerIndex(Slot)];
    return {Row.A,Row.B,Row.C};
}

bool Test()
{
    TSet<FString> Titles;
    for(int Book=0;Book<int(UE_ARRAY_COUNT(VM::ArchiveRows));++Book)
    for(int Slot=0;Slot<VM::ArchiveRows[Book];++Slot)
    {
        const FString Name=Title(Book,Slot);
        if(Name.IsEmpty() || Titles.Contains(Name) || !VM::UnlockName(Book,Slot).StartsWith(Name)) return false;
        Titles.Add(Name);
        const FEntry Row=Describe(Book,Slot);
        for(const FString* Line:{&Row.A,&Row.B,&Row.C})
            if(Line->IsEmpty() || Line->Len()>52 || Line->Contains(TEXT(":"))) return false;
    }
    return Title(2,9)==VM::Powers[8] && Describe(2,9).A.Contains(TEXT("Cryo grenade")) &&
        Title(0,-1).IsEmpty() && Describe(1,VM::ArchiveRows[1]).A.IsEmpty();
}
}
