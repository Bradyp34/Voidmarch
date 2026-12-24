#include "VMReport.h"
#include "VMGame.h"
#include "VMArena.h"
#include "VMBeast.h"
#include "VMCrown.h"
#include "VMMove.h"
#include "VMVisit.h"

namespace VMThreatDetail
{
// Match the name above the enemy, including the elite name on ordinary hits.
// FVMFoe::Name indexes the model tables directly for unmodified enemies.
static FString SourceName(const FVMRun& R,const FVMFoe& F)
{
    if(F.Crown>=0 && F.Crown<VMCrown::Count)
        return FString(VMCrown::Info(F.Crown).Name)+TEXT(" elite");
    if(F.Type<0 || F.Type>2 || F.Variant<0 || F.Variant>=18 || F.Breed>=VMBeast::Count)
        return F.Boss?TEXT("Boss"):TEXT("Enemy");
    return F.Name(R.Destination());
}

// Keep tips paired with the attack that hit, even when a boss borrows
// another creature's move. Only the boss adds side blasts to these two.
struct FTip
{
    VMNav::EMove Move;
    const TCHAR* Advice;
    const TCHAR* Boss=nullptr;
};
constexpr FTip Tips[]={
    {VMNav::Bite,     TEXT("Back away as soon as the enemy stops chasing you.")},
    {VMNav::Slam,     TEXT("Dash away from the enemy before it hits the ground.")},
    {VMNav::Dart,     TEXT("Change direction as the bolt leaves the caster.")},
    {VMNav::Leap,     TEXT("Sidestep as the enemy jumps toward you."),
                      TEXT("Dash back from the landing spot to miss both side blasts.")},
    {VMNav::Rush,     TEXT("Dodge sideways as the enemy starts its charge."),
                      TEXT("Sidestep the charge, then move away from the side blasts.")},
    {VMNav::Quake,    TEXT("Move behind the enemy to avoid all three shockwaves.")},
    {VMNav::Volley,   TEXT("Back away from the fan of three shots.")},
    {VMNav::Gravity,  TEXT("Dash out of the pull before the blast.")},
    {VMNav::Star,     TEXT("Dash diagonally between the four outer blasts.")},
    {VMNav::Trail,    TEXT("Dodge sideways to clear the whole line of blasts.")},
    {VMNav::Lance,    TEXT("Move sideways as the enemy fires its fast shot.")},
    {VMNav::Scatter,  TEXT("Strafe to avoid the shots landing in front and behind.")},
    {VMNav::Vault,    TEXT("Move away from the landing spot as the enemy climbs up.")},
    {VMNav::Scissor,  TEXT("Back out of reach until both claws have swung.")},
    {VMNav::Erupt,    TEXT("Run at least 5 m from the enemy to clear both blasts.")},
    {VMNav::Sting,    TEXT("Dodge sideways to avoid both stings in a row.")},
    {VMNav::WingCut,  TEXT("Back away as it dives to avoid the wide slash.")},
    {VMNav::Drill,    TEXT("Step sideways as the first blast breaks the ground.")},
    {VMNav::Undertow, TEXT("Dash away as soon as you feel the pull.")},
    {VMNav::Stampede, TEXT("Dodge sideways early and stay clear of the charge's end.")},
    {VMNav::Furnace,  TEXT("Move sideways to escape the row of fire blasts.")},
    {VMNav::Rail,     TEXT("Step off the marked line before the beam fires.")},
    {VMNav::Garden,   TEXT("Keep moving until the three outer seeds explode.")},
    {VMNav::Stitch,   TEXT("Move straight back to clear both diagonal cuts.")},
    {VMNav::Pollinate,TEXT("Dodge the spore, then take out the healer first.")},
    {VMNav::Briars,   TEXT("Move toward the enemy to escape the thorn hedge.")},
    {VMNav::Moonfall, TEXT("Move forward or back to escape the falling crescent.")},
    {VMNav::SunLanes, TEXT("Sidestep into a gap between the fire trails.")},
    {VMNav::IceFan,   TEXT("Dash toward the shooter before the ice spreads out.")},
    {VMNav::RailCross,TEXT("Step off the diagonal rails. Keep moving past the center.")},
    {VMNav::RuneSeal, TEXT("Escape through a corner before the seal closes.")},
    {VMNav::RiftTide, TEXT("Dash diagonally out of the pull.")},
    {VMNav::Caldera,  TEXT("Run away from the landing zone of the lava bombs.")},
    {VMNav::TarWave,  TEXT("Step to the side to get clear of the advancing waves.")},
    {VMNav::StormFork,TEXT("Strafe away from the fork before it branches.")}
};
static_assert(UE_ARRAY_COUNT(Tips)==VMNav::MoveCount);
static_assert([]{
    for(int32 I=0;I<VMNav::MoveCount;++I)
        if(Tips[I].Move!=I) return false;
    return true;
}());
}

FVMThreat FVMThreat::Enemy(const FVMRun& R,const FVMFoe& F)
{
    const FString Name=VMThreatDetail::SourceName(R,F);
    if(F.Pattern<0 || F.Pattern>=VMNav::MoveCount)
        return {Name,TEXT("Attack"),TEXT("Move behind solid cover to break line of sight.")};
    const auto& Tip=VMThreatDetail::Tips[F.Pattern];
    return {Name,F.SkillName(),F.Boss && Tip.Boss?Tip.Boss:Tip.Advice};
}

FVMThreat FVMThreat::Arena(const FVMRun& R)
{
    // The alternate on Mars changes the safe action from crouch to jump.
    // Both meteor patterns leave the first impact's center safe on beat two.
    static constexpr const TCHAR* Tips[][2]={
        {TEXT("Move outside all the thorn circles before they bloom."),
         TEXT("Dash across the row of thorns to clear the wall.")},
        {TEXT("Jump just before the circle erupts."),
         TEXT("Jump just before the wave hits or leave the marked lane.")},
        {TEXT("Crouch or put solid cover between you and the boss."),
         TEXT("Jump as the dust wave hits or hide behind solid cover.")},
        {TEXT("Stand in the hollow center or outside the ice ring."),
         TEXT("Follow the green arrows into the center of either ring.")},
        {TEXT("Leave the first circle, then return to the green ring."),
         TEXT("Avoid all three meteors, then enter the green ring.")},
        {TEXT("Move diagonally out of both arms of the cross."),
         TEXT("Stand in the gaps between the three parallel beams.")},
        {TEXT("Leave the first circle, then dash back into its green eye."),
         TEXT("Sidestep the rifts again when the cross turns.")},
        {TEXT("Stand between the central vent and its outer craters."),
         TEXT("Jump over the low sulfur wave or leave the split lane.")},
        {TEXT("Crouch beneath the spore cloud or move upwind."),
         TEXT("Run into a green pocket or away from the water.")},
        {TEXT("Leave the first lane, then move between the two bolts."),
         TEXT("Get clear of both forks. The second turns sideways.")}
    };
    static_assert(UE_ARRAY_COUNT(Tips)==VMTravel::Count);
    const int32 Id=R.Destination();
    if(Id<0 || Id>=VMTravel::Count || R.Leg<0 || R.Leg>=12)
        return {TEXT("Arena"),TEXT("Hazard"),TEXT("Move off the marked ground before the blast.")};
    return {FString(R.PlaceName())+TEXT(" arena"),VMArena::AttackTitle(R),
        Tips[Id][VMVisit::AlternateBoss(R)?1:0]};
}

FVMThreat FVMThreat::Crown(const FVMRun& R,const FVMFoe& F)
{
    const FString Name=VMThreatDetail::SourceName(R,F);
    switch(F.Crown)
    {
    case VMCrown::Ember:
        return {Name,TEXT("Fire blast"),TEXT("Leave the circle or shoot the elite's eye to stop the cast.")};
    case VMCrown::Storm:
        return {Name,TEXT("Double lightning"),TEXT("Stay out of the circle until lightning strikes twice.")};
    case VMCrown::Rime:
        return {Name,TEXT("Frost blast"),TEXT("Sprint out of the circle before the frost delays your dash.")};
    default:
        return {Name,TEXT("Elite attack"),TEXT("Shoot the elite's eye while it casts to stun it.")};
    }
}

FVMThreat FVMThreat::Junction()
{
    return {TEXT("Power junction"),TEXT("Overload"),
        TEXT("Lure enemies into the circle, then get everyone out.")};
}
