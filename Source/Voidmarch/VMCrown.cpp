#include "VMCrown.h"
#include "VMFieldAudio.h"
#include "VMGame.h"
#include "VMObjective.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"

namespace VMCrown
{
namespace
{
constexpr FInfo Crowns[]={
    {TEXT("Ember"),0xFF783D,340,TEXT("Drops a fire blast at your feet."),
        TEXT("Your kills burn foes within 5 m for 140 damage."),Kill,3},
    {TEXT("Storm"),0xFFE25C,380,TEXT("Lightning strikes the same spot twice."),
        TEXT("Eye shots shock 3 more foes for 110 damage."),Eye,2},
    {TEXT("Rime"),0x6FDEFF,420,TEXT("A frost blast delays your next dash."),
        TEXT("Dash to freeze enemies within 7 m for 2 s."),Dash,4},
    {TEXT("Briar"),0x9AF15D,900,TEXT("Restores 25% health to nearby foes."),
        TEXT("Melee hits grant 14 shield and poison nearby foes."),Melee,3},
    {TEXT("Eclipse"),0xC397FF,1100,TEXT("Speeds up nearby foes for 5 s."),
        TEXT("Grenades and spells boost speed and cut active cooldown by 4 s."),Cast,5},
    {TEXT("Bastion"),0xFFAC64,850,TEXT("Gives nearby foes a 25% shield."),
        TEXT("Finish a reload for 1.6 s of guard and 3 s of Overdrive."),Reload,6}
};
static_assert(UE_ARRAY_COUNT(Crowns)==Count);
}
const FInfo& Info(int32 Id){return Crowns[FMath::Clamp(Id,0,int32(Count)-1)];}

int32 Offer(const FVMRun& R,int32 Leg,int32 Route)
{
    if(R.VisitVersion<5 || R.World<0 || R.World>5 || Leg>R.RoomCount() || (Leg!=5 && Leg!=9) || (Route!=1 && Route!=2)) return INDEX_NONE;
    // One hunt per planet now. Deal all six powers on either difficulty
    // without repeats, preserving the old two-hunt deck on longer saves.
    int32 Deck[]={Ember,Storm,Rime,Briar,Eclipse,Bastion};
    FRandomStream Roll(int32(uint32(R.Seed)^0x31e89d03u^(uint32(R.ShortVisit()?0:R.World/3)*0x61c88647u)));
    for(int32 I=Count-1;I>0;--I) Swap(Deck[I],Deck[Roll.RandRange(0,I)]);
    if(R.ShortVisit()) return Deck[(R.World+3*(Route-1))%Count];
    return Deck[(2*(R.World%3)+int(Leg==9)+3*(Route-1))%Count];
}

int32 Active(const AVMState& S)
{
    const auto& R=S.Run;
    if(R.VisitVersion<5 || R.Stage<VM::Fight || R.Stage>VM::Gate || R.Leg<5 || R.Leg>R.RoomCount()) return INDEX_NONE;
    // A checkpoint can represent an untouched assault, a cleared gate or
    // the following three fights. No partial kill is ever persisted.
    const int First=R.Leg<9?5:9;
    if(R.Leg==First && R.Stage==VM::Fight)
    {
        for(const auto& F:S.Foes) if(F.Crown>=0 && F.Crown<Count && F.HP<=0) return F.Crown;
        return INDEX_NONE;
    }
    const int Route=R.Leg==First?R.Route:((R.ChoiceBits>>(2*(First-1)))&3)-1;
    return Offer(R,First,Route);
}

bool Practice(const AVMState& S)
{
    static const bool Enabled=FParse::Param(FCommandLine::Get(),TEXT("VMCrownTour"));
    return Enabled && VMObjective::Tour(&S);
}

float Now(const AVMState& S)
{
    return S.GetNetMode()==NM_Standalone?S.RunClock:float(S.GetServerWorldTimeSeconds());
}

void Equip(const FVMRun& R,FVMFoe& F,int32 Index)
{
    // Upgrade one original combatant. Never add encounters or promote
    // a boss, a summoned enemy, or a second member of the same wave.
    if(Index!=2 || F.Boss || F.Reinforcement || F.HP<=0 || F.Crown>=0) return;
    F.Crown=Offer(R,R.Leg,R.Route);
    if(F.Crown<0) return;
    const float Scale=R.Route==2?2.35f:1.85f;
    F.MaxHP=F.HP=F.MaxHP*(F.Type==0?1.25f:1.f)*Scale;
    F.MaxShield*=1.3f;
    F.Shield=F.MaxShield;
    F.CrownRest=.12f;
    F.Wait=FMath::Max(F.Wait,1.65f);
}
}

void AVMState::CrownFX_Implementation(int32 Id,int32 Event,FVector_NetQuantize10 At,AVMPilot* Pilot,int32 Room)
{
    if(Room!=Run.Serial || Id<0 || Id>=VMCrown::Count || Event<0 || Event>VMCrown::Frosted ||
        GetNetMode()==NM_DedicatedServer || At.ContainsNaN()) return;
    const auto& Spec=VMCrown::Info(Id);
    const bool LocalPilot=IsValid(Pilot) && Pilot->IsLocallyControlled();
    if(Event==VMCrown::Frosted)
    {
        if(LocalPilot && !HasAuthority()) Pilot->DashCooldown=FMath::Max(2.f,Pilot->DashCooldown);
        return;
    }
    if(Event==VMCrown::Proc && IsValid(Pilot))
    {
        Pilot->CrownReceipt=Id;
        Pilot->CrownSerial=Room;
        Pilot->CrownFlash=GetWorld()->GetTimeSeconds()+1.45f;
#if !UE_BUILD_SHIPPING
        ++Pilot->CrownBursts;
#endif
    }
    auto* Listener=Cast<AVMPilot>(UGameplayStatics::GetPlayerPawn(this,0));
    if(!Listener) return;
    if(Event==VMCrown::Taken)
    {
        Listener->CrownReceipt=Id;
        Listener->CrownSerial=Room;
        Listener->CrownFlash=GetWorld()->GetTimeSeconds()+3.f;
    }
    // Visuals run locally on receipt. Never fan a second RPC out of a multicast.
    if(Event==VMCrown::Release || Event==VMCrown::Shatter || Event==VMCrown::Taken || Event==VMCrown::Proc)
    {
        const float Radius=Event==VMCrown::Release?FMath::Min(Spec.Radius,420.f):Event==VMCrown::Proc?132.f:182.f;
        FX_Implementation(At,At,Spec.Tint,Radius,-1);
    }
    if(Event==VMCrown::Prepare){VMFieldAudio::Crown(*this,At);return;}
    const int Cue=Event==VMCrown::Shatter?1:Event==VMCrown::Taken?2:-1;
    if(Listener->Volume<=0 || !CrownSounds.IsValidIndex(Cue) || !CrownSounds[Cue]) return;
    const float Near=1.f-FMath::Clamp(float(FVector::Dist(Listener->Origin(),At))/3600.f,0.f,1.f);
    const float Gain=Event==VMCrown::Taken?.56f:LocalPilot?.65f:.55f*Near;
    if(Gain>0) UGameplayStatics::PlaySound2D(this,CrownSounds[Cue],Gain*Listener->Volume);
}
