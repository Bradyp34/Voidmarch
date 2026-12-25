#include "VMGame.h"
#include "VMMasteryPractice.h"
#include "VMAwaken.h"
#include "VMAwakenArt.h"
#include "VMMasteryArt.h"
#include "VMEvadeArt.h"
#include "VMRelic.h"
#include "VMRupture.h"
#include "VMPair.h"
#include "VMReaction.h"
#include "VMFollow.h"
#include "VMCrown.h"
#include "VMFieldAudio.h"
#include "VMRange.h"
#include "VMWeaponTraitFX.h"
#include "VMLinkFX.h"
#include "VMRedlineTour.h"
#include "VMRedlineFX.h"
#include "VMScore.h"
#include "VMEcho.h"
#include "VMGate.h"
#include "VMEchoArt.h"
#include "VMJunction.h"
#include "VMJunctionArt.h"
#include "VMConversion.h"
#include "VMConversionArt.h"
#include "VMEncounter.h"
#include "VMArchive.h"
#include "VMSquadView.h"
#include "VMPressure.h"
#include "VMVisit.h"
#include "VMReward.h"
#include "VMImpact.h"
#include "VMCheckpoint.h"
#include "VMObjective.h"
#include "VMArena.h"
#include "VMEconomy.h"
#include "VMesh.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundWave.h"
#include "EngineUtils.h"
#include "Async/Async.h"
#include "Engine/NetConnection.h"

// Only immutable CPU data crosses threads. Dropping this handle on a
// transition discards the old result, even if its worker finishes later.
struct FVMRoomMesh
{
    TFuture<TArray<FVMesh>> Job;
    TArray<FVMesh> Parts;
    explicit FVMRoomMesh(const FVMLevel& Level,int32 Seed,int32 World)
    {
        Job=Async(EAsyncExecution::ThreadPool,[Level,Seed,World]()
        {
            TArray<FVMesh> Result;
            FVMesh Art;
            Art.BatchInto(Result);
            Level.BuildArt(Seed,World,Art);
            Art.FlushBatch();
            return Result;
        });
    }
    bool Upload(AActor* Arena)
    {
        if(Job.IsValid())
        {
            if(!Job.IsReady()) return false;
            Parts=Job.Consume();
        }
        if(!Parts.IsEmpty()) Parts.Pop(EAllowShrinking::No).Attach(Arena->GetRootComponent());
        return Parts.IsEmpty();
    }
};

namespace
{
AActor* Layer(UWorld* World)
{
    AActor* A=World->SpawnActor<AActor>();
    auto* Root=NewObject<USceneComponent>(A);
    A->SetRootComponent(Root);
    Root->RegisterComponent();
    return A;
}
void RemoveLayer(TWeakObjectPtr<AActor>& LayerActor)
{
    if(LayerActor.IsValid()) LayerActor->Destroy();
    LayerActor.Reset();
}

#if !UE_BUILD_SHIPPING
// A stationary, off-axis shot during the loopback test distinguishes the real
// guest camera ray from both world-forward and a horizontal actor-forward ray.
const FRotator SquadAim(-14,12,0);
void CheckObserverShot(const AVMState* State,const AVMPilot* Guest)
{
    const FVector Muzzle=Guest->Body.Muzzle();
    const FVector Offset=SquadAim.UnrotateVector(Muzzle-Guest->Origin());
    const bool Shouldered=Guest->Scoped && !Guest->Sprinting && Guest->Weapon.Muzzle().IsNearlyZero()
        && Offset.X>60 && Offset.X<95 && FMath::Abs(Offset.Y)<10 && Offset.Z>-20 && Offset.Z<-8;
    // Check the same endpoint as the tracer, plus the actual contact batch.
    for(const auto& E:State->Effects)
    {
        auto* Start=E.Actor.Get();
        if(!Start || !Start->GetActorLocation().Equals(Muzzle,.25) || !State->ImpactPool) continue;
        const FVector Shot=E.TrailEnd-Guest->Origin();
        const FVector Axis=SquadAim.Vector();
        // Allow quantization of the RPC's normalized direction and impact.
        if(Shouldered && (Shot|Axis)>150 && (Shot^Axis).Size()<.25+Shot.Size()*.0001)
        {
            UE_LOG(LogTemp,Display,TEXT("VM VIEW PASS host saw scoped guest, shoulder muzzle tracer and camera-ray impact"));
            return;
        }
    }
    UE_LOG(LogTemp,Error,TEXT("VM VIEW FAIL host scoped=%d muzzle offset=%s effects=%d"),
        int32(Guest->Scoped),*Offset.ToString(),State->Effects.Num());
}
#endif
}
#if !UE_BUILD_SHIPPING
void VMCheckObserverTrail(AVMState& State,const AVMPilot& Guest)
{
    if(!VM::NetCheck() || !State.HasAuthority() || State.Run.Stage!=VM::Fight ||
        State.AmbientClock<=0 || Guest.IsLocallyControlled() || Guest.Kit.Shots!=1 ||
        FParse::Param(FCommandLine::Get(),TEXT("VMPlanetTest"))) return;
    CheckObserverShot(&State,&Guest);
    State.AmbientClock=0;
}
#endif
AVMMode::AVMMode()
{
    DefaultPawnClass=AVMPilot::StaticClass();
    GameStateClass=AVMState::StaticClass();
    HUDClass=AVMHUD::StaticClass();
}
FString AVMMode::PreLoginCheck(const FString& Options) const
{
    auto* S=GetGameState<AVMState>();
    if(S && S->Run.Stage!=VM::Base) return TEXT("Squad already deployed");
    if(S && S->PlayerArray.Num()>=4) return TEXT("Squad full");
    return FString();
}
void AVMMode::PreLogin(const FString& Options,const FString& Address,const FUniqueNetIdRepl& UniqueId,FString& ErrorMessage)
{
    Super::PreLogin(Options,Address,UniqueId,ErrorMessage);
    if(ErrorMessage.IsEmpty()) ErrorMessage=PreLoginCheck(Options);
    auto* S=GetGameState<AVMState>();
    if(ErrorMessage.IsEmpty() && (!S || !S->Lobby.Admit(Address,Options,false)))
    {
        const bool Private=S && S->Lobby.Mode==FVMLobby::Private;
        if(Private) UE_LOG(LogTemp,Display,TEXT("VM LOBBY rejected private admission"));
        ErrorMessage=Private?TEXT("Private lobby requires an invite"):TEXT("Lobby unavailable");
    }
}
APlayerController* AVMMode::Login(UPlayer* NewPlayer,ENetRole InRemoteRole,const FString& Portal,
    const FString& Options,const FUniqueNetIdRepl& UniqueId,FString& ErrorMessage)
{
    if(auto* Remote=Cast<UNetConnection>(NewPlayer))
    {
        auto* S=GetGameState<AVMState>();
        ErrorMessage=PreLoginCheck(Options);
        if(ErrorMessage.IsEmpty() && (!S || !S->Lobby.Admit(Remote->LowLevelGetRemoteAddress(),Options,true)))
            ErrorMessage=TEXT("Lobby changed. Please rejoin.");
        if(!ErrorMessage.IsEmpty()) return nullptr;
    }
    return Super::Login(NewPlayer,InRemoteRole,Portal,Options,UniqueId,ErrorMessage);
}
void AVMMode::RestartPlayer(AController* Player)
{
    Super::RestartPlayer(Player);
    if(Player && Player->GetPawn() && !Player->IsLocalController()) Guests.Add(Player);
    auto* S=GetGameState<AVMState>();
    if(S && S->Seen>=0 && Player)
        if(auto* P=Cast<AVMPilot>(Player->GetPawn())) S->Place(P,FMath::Max(0,S->Team().Num()-1));
}
void AVMMode::Logout(AController* Exiting)
{
    Super::Logout(Exiting);
    // PawnLeavingGame destroys a remote pawn before Logout. Consume its
    // controller registration once, even if the pawn is already unreachable.
    if(!Guests.Remove(Exiting) || GetWorld()->bIsTearingDown || IsEngineExitRequested()) return;
    auto* S=GetGameState<AVMState>();
    if(!S || S->Run.Stage<VM::Fight || S->Run.Stage>VM::Gate) return;
    const auto Remaining=S->Team();
    int32 Cancelled=0;
    for(auto* P:Remaining)
    {
        if(!Remaining.Contains(P->Rescue.Get()) && (P->Revive>0 || !P->Rescue.IsExplicitlyNull()))
        {
            P->Rescue.Reset();
            P->Revive=0;
            P->ForceNetUpdate();
            ++Cancelled;
        }
        P->Tell(FString::Printf(TEXT("Guest left   /   %d in squad"),Remaining.Num()),6);
    }
    VMJunction::Recount(*S);
    // Reward and gate checks read Team() directly. The next ordinary save
    // commits these survivors without banking partial combat or unpaid loot.
    UE_LOG(LogTemp,Display,TEXT("VM GUEST LEFT crew=%d stage=%d cancelled=%d"),Remaining.Num(),S->Run.Stage,Cancelled);
}
AVMState::AVMState()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.bStartWithTickEnabled=true;
    SetNetUpdateFrequency(30);
}
void AVMState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AVMState,Run);
    DOREPLIFETIME(AVMState,GateCloses);
    DOREPLIFETIME(AVMState,Drops);
    DOREPLIFETIME(AVMState,Foes);
    DOREPLIFETIME(AVMState,History);
}
TArray<AVMPilot*> AVMState::Team() const
{
    TArray<AVMPilot*> Result;
    for(TActorIterator<AVMPilot> It(GetWorld());It;++It)
        if(!HasAuthority() || It->GetController()) Result.Add(*It);
    return Result;
}
void AVMState::BeginPlay()
{
    Super::BeginPlay();
    Lobby.Begin(*this);
    VMPair::LoadSounds(*this);
    if(GetNetMode()!=NM_DedicatedServer)
        for(const TCHAR* Cue:{TEXT("Arm"),TEXT("Release")})
            LinkSounds.Add(LoadObject<USoundWave>(nullptr,*FString::Printf(TEXT("/Game/Audio/Links/%s.%s"),Cue,Cue)));
    if(GetNetMode()!=NM_DedicatedServer)
        for(const TCHAR* Cue:{TEXT("Bind"),TEXT("Pulse"),TEXT("Bloom"),TEXT("Rend")})
            AwakeSounds.Add(LoadObject<USoundWave>(nullptr,*FString::Printf(TEXT("/Game/Audio/Awaken/%s.%s"),Cue,Cue)));
    if(GetNetMode()!=NM_DedicatedServer)
        for(const TCHAR* Cue:{TEXT("Deflect"),TEXT("Lift"),TEXT("Snap")})
            EvadeSounds.Add(LoadObject<USoundWave>(nullptr,*FString::Printf(TEXT("/Game/Audio/Evade/%s.%s"),Cue,Cue)));
    if(GetNetMode()!=NM_DedicatedServer)
        for(const TCHAR* Cue:{TEXT("Bolt"),TEXT("Step"),TEXT("Link")})
            MasterySounds.Add(LoadObject<USoundWave>(nullptr,*FString::Printf(TEXT("/Game/Audio/Mastery/%s.%s"),Cue,Cue)));
    if(GetNetMode()!=NM_DedicatedServer)
        for(const TCHAR* Cue:{TEXT("Gather"),TEXT("Break"),TEXT("Sunder")})
            RuptureSounds.Add(LoadObject<USoundWave>(nullptr,*FString::Printf(TEXT("/Game/Audio/Ruptures/%s.%s"),Cue,Cue)));
    if(GetNetMode()!=NM_DedicatedServer)
        for(const TCHAR* Cue:{TEXT("Pounce"),TEXT("Crush"),TEXT("Lock"),TEXT("Shatter"),TEXT("Plate"),TEXT("Low")})
            FieldSounds.Add(LoadObject<USoundWave>(nullptr,*FString::Printf(TEXT("/Game/Audio/Field/%s.%s"),Cue,Cue)));
    if(GetNetMode()!=NM_DedicatedServer)
        for(const TCHAR* Cue:{TEXT("Charge"),TEXT("Crack"),TEXT("Claim")})
            CrownSounds.Add(LoadObject<USoundWave>(nullptr,*FString::Printf(TEXT("/Game/Audio/Crowns/%s.%s"),Cue,Cue)));
    if(GetNetMode()!=NM_DedicatedServer)
        for(const TCHAR* Cue:{TEXT("Drive"),TEXT("Ward"),TEXT("Quake"),TEXT("Splinter"),TEXT("Surge"),TEXT("Mantle")})
            FollowSounds.Add(LoadObject<USoundWave>(nullptr,*FString::Printf(TEXT("/Game/Audio/ClassMoves/%s.%s"),Cue,Cue)));
    if(GetNetMode()!=NM_DedicatedServer)
        for(int I=0;I<VMReaction::Count;++I)
        {
            const TCHAR* Cue=VMReaction::Name(I);
            ReactionSounds.Add(LoadObject<USoundWave>(nullptr,*FString::Printf(TEXT("/Game/Audio/Reactions/%s.%s"),Cue,Cue)));
        }
#if !UE_BUILD_SHIPPING
    Test=FParse::Param(FCommandLine::Get(),TEXT("VMVerify"));
#endif
    for(auto Name:{TEXT("Pulse"),TEXT("Split"),TEXT("Rail"),TEXT("Spore"),TEXT("Rift"),TEXT("Cinder"),TEXT("Click"),TEXT("Confirm"),TEXT("Alert"),TEXT("Hit"),TEXT("Break"),TEXT("Blast"),TEXT("Step"),TEXT("Rise"),TEXT("Rack"),TEXT("Snarl")})
        Audio.Add(LoadObject<USoundWave>(nullptr,*FString::Printf(TEXT("/Game/Audio/%s.%s"),Name,Name)));
    if(HasAuthority())
    {
        if(!Test && !VMObjective::Tour(this) && !VM::NetCheck())
            Profile=VMCheckpoint::Load(SaveNotice);
        if(!Profile) Profile=NewObject<UVMProfile>(this);
        if(!SaveNotice.IsEmpty()) UE_LOG(LogTemp,Warning,TEXT("VM SAVE %s"),*SaveNotice);
        Run=Profile->Account;
        VMArchive::Restore(Run);
        if(VMObjective::Tour(this))
        {
            // Temporary access in the isolated practice profile only.
            Run.Furthest=5;
            Run.Unlocked=(1<<UE_ARRAY_COUNT(VM::Ops))-1;
            Run.GunMask=(1<<UE_ARRAY_COUNT(VM::Guns))-1;
            Run.BladeMask=(1<<UE_ARRAY_COUNT(VM::Blades))-1;
            Run.PowerMask=(1<<UE_ARRAY_COUNT(VM::Powers))-1;
            Run.Passives=Run.Tactics=Run.Mastery=Run.Unlocked;
            Run.PerkMask=15;
        }
        History=Profile->Debriefs;
        EnterBase();
    }
}
void AVMState::EndPlay(const EEndPlayReason::Type Reason)
{
    VMFieldAudio::Reset(*this);
    VMWeaponTraitFX::Reset(*this);
    VMLinkFX::Reset(*this);
    VMRedlineFX::Reset(*this);
    VMAwaken::Reset(*this);
    VMEvade::Reset(*this);
    VMMastery::Reset(*this);
    BladeFX.Reset();
    VMScore::Stop(*this);
    Lobby.Stop(*this);
    Super::EndPlay(Reason);
}
void AVMState::Sound(int32 Id,float Volume,float Pitch)
{
    if(!Audio.IsValidIndex(Id) || !Audio[Id]) return;
    auto* P=Cast<AVMPilot>(UGameplayStatics::GetPlayerPawn(this,0));
    UGameplayStatics::PlaySound2D(this,Audio[Id],Volume*(P?P->Volume:.7f),Pitch);
}
bool AVMState::Save(bool bSnapshot)
{
    if(!Profile) return false;
    // Practice visits must never create a suspended campaign, even in memory.
    if(VMObjective::Tour(this)) return true;
    if(Run.Stage!=VM::Base)
        for(auto* Pilot:Team()) VMArchive::Observe(Pilot->Progress(),Pilot->Kit);
    for(auto* Pilot:Team()) Pilot->SyncArchive();
    if(bSnapshot) Snapshot();
    Profile->Account=Run;
    Profile->Debriefs=History;
    if(Test || VM::NetCheck()) return true;
    if(VMCheckpoint::Save(Profile,SaveNotice)) return true;
    UE_LOG(LogTemp,Warning,TEXT("VM SAVE %s"),*SaveNotice);
    for(auto* P:Team()) P->Tell(SaveNotice,6);
    return false;
}
void AVMState::Place(AVMPilot* P,int32 Index)
{
    P->Cargo=INDEX_NONE;
    const int32 Offset[]={0,-1,1,2};
    if(P->IsLocallyControlled() && P->Participant.IsEmpty()) P->Participant=TEXT("Captain");
    if(Run.Stage==VM::Base && Profile) P->Kit.Coat=P->SelectedCoat();
    P->FeatTime=0;
    P->GetCharacterMovement()->StopMovementImmediately();
    P->SetActorLocationAndRotation(Level.Start+FVector(0,Offset[Index%4]*90,92),FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
    P->DeploymentPoint=P->GetActorLocation();
    P->JunctionBallot=0;
    P->GateBallot=0;
    P->GateEcho=INDEX_NONE;
    P->LastGrowth.Reset();
    P->Evade={}; P->EvadeFlash=0; P->EvadeId=INDEX_NONE;
    P->LastMastery.Reset();
    P->MasteryFlash=0; P->MasteryLast=INDEX_NONE;
    P->EchoTimers.Reset();
    P->Combo={};
    P->Follow={};
    P->FollowReceipt=INDEX_NONE;
    VMHit::Reset(*P);
    VMWeaponTrait::Reset(*P);
    P->LinkCharge={};
    VMRedline::Reset(*P);
    if(Run.Leg<=1) P->RedlineBursts=P->RedlineDamage=P->RedlineAbsorbed=0;
    VMReport::Clear(*P);
    VMCore::Reset(*P);
    VMBlade::Reset(*P);
    P->AwakeTime=P->AwakeFlash=0;
    P->AwakeLast=INDEX_NONE;
    P->CrownUntil=P->CrownFlash=0;
    P->CrownReceipt=P->CrownSerial=INDEX_NONE;
    P->NextReaction=0;
    VMConversion::Reset(*P);
    P->Kit.EchoProgress=0;
    P->Kit.EchoUntil=0;
    P->Kit.EchoSeconds=0;
    if(!Run.TrialRoom()) P->Kit.EchoTrial=INDEX_NONE;
    P->FaceStart();
    P->ResetDash();
    P->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    P->Reload=P->Swing=P->ThrowTime=P->TacticalTime=P->Revive=P->FireTimer=0;
    P->PendingSpell=INDEX_NONE;
    P->Rescue.Reset();
    P->Kit.Claimed=false;
    P->Kit.Ammo=P->Kit.MaxAmmo();
    P->Energy=1; P->Rush=0;
    P->Guard=1.5f;
    P->Sprinting=P->Scoped=false;
    P->Kit.ClearBarrier();
    if(Run.Stage==VM::Base || Run.Leg==1)
    {
        P->Skill=P->Grenade=P->Buff=0;
        P->Kit.HP=P->Kit.MaxHP();
    }
    if(P->Kit.HP<=0) P->Kit.HP=P->Kit.MaxHP()*.45f;
}
void AVMState::EnterBase()
{
    Run.Junction=0;
    Run.ResetEncounter();
    Drops.Reset();
    Run.Countdown=0;
    Run.Stage=VM::Base;
    Run.World=-1;
    Run.Leg=0;
    Run.Remaining=Run.Kills=Run.Elapsed=0;
    Run.Serial++;
    Run.Route=1;
    Run.ChoiceBits=0;
    Foes.Reset();
    Rebuild();
    int32 I=0;
    for(auto* P:Team())
    {
        int32 Op=P->Kit.Op,Perk=P->Kit.Perk,Alt=P->Kit.Alt,Trait=P->Kit.Trait;
        const auto& Access=P->Progress();
        if(!(Access.Unlocked&(1<<Op))) Op=0;
        if(Perk>=0 && !(Access.PerkMask&(1<<Perk))) Perk=-1;
        if(!(Access.Tactics&(1<<Op))) Alt=0;
        if(!(Access.Passives&(1<<Op))) Trait=0;
        P->Kit=FVMKit();
        P->Kit.Perk=Perk;
        P->Kit.Alt=Alt;
        P->Kit.Trait=Trait;
        P->Kit.Op=Op;
        P->Kit.Gun=VM::Ops[Op].Gun;
        P->Kit.Blade=VM::Ops[Op].Blade;
        P->Kit.Power=VM::Ops[Op].Power;
        Place(P,I++);
    }
}
void AVMState::Launch(int32 World,bool bResume,bool Replace)
{
    if(!HasAuthority() || Run.Stage!=VM::Base) return;
    if(bResume){Resume();return;}
    if(World<0 || World>5 || (World!=0 && !VMObjective::Tour(this))) return;
    if(Run.CanResume && !Replace) return;
    TSet<FString> Known;
    for(auto* P:Team())
    {
        if(P->Participant.IsEmpty() || Known.Contains(P->Participant))
        {
            for(auto* A:Team()) A->Tell(TEXT("Waiting for distinct crew profiles"),6);
            return;
        }
        Known.Add(P->Participant);
    }
    {
        if(Run.CanResume) Run.Settle(false);
        Run.CanResume=false;
        Run.Pushes=Run.Stake=Run.Settled=Run.Forfeit=0;
        Run.PriorKills=Run.PriorSeconds=Run.ChoiceBits=0;
        Run.ClearedHere=false;
        Run.NextWorld=0;
        Run.World=World;
        Run.Seed=VMVisit::NewSeed(Run);
        Run.VisitVersion=VMObjective::Tour(this)?0:FVMRun::CurrentVisit;
        Run.Itinerary=0;
#if !UE_BUILD_SHIPPING
        FParse::Value(FCommandLine::Get(),TEXT("VMSeed="),Run.Seed);
#endif
        if(Run.VisitVersion>=7) Run.Itinerary=VMTravel::Roll(Run.Seed);
        RunClock=0;
        Run.Kills=Run.Elapsed=0;
        for(auto* P:Team())
        {
            auto& K=P->Kit;
            K.Money=(K.Perk==0 || (P->IsLocallyControlled() && Run.Banked==0))?45:0;
            if(K.Perk==1) K.Damage+=.12f;
            if(K.Perk==2) K.Mag+=.2f;
            if(K.Perk==3) K.Payload+=.25f;
        }
        if(VMRange::Enabled(*this)) VMRange::Start(*this);
        else if(VMMastery::Practice(*this)) VMMastery::Prepare(*this,World);
        else if(VMAwaken::Practice(*this))
        {
            Run.VisitVersion=FVMRun::CurrentVisit;
            Run.Itinerary=VMTravel::Roll(Run.Seed);
            Run.ChoiceBits=2<<2;
            SetRoom(4,3,false);
            Pending=OpeningBudget=Run.Remaining=0;
            Run.Stage=VM::Gate;
            for(auto* P:Team())
            {
                P->Kit.Relics=VMRelic::FullMask;
                P->Kit.Awakened=2*World+1;
                P->Kit.Claimed=true;
                P->Kit.Money=200;
                P->SetActorLocation(Level.Stations[2]-FVector(148,0,-92),false,nullptr,ETeleportType::TeleportPhysics);
            }
            ForceNetUpdate();
        }
        else if(VMRupture::Practice(*this))
        {
            Run.VisitVersion=FVMRun::CurrentVisit;
            Run.Itinerary=VMTravel::Roll(Run.Seed);
            Run.ChoiceBits=(2<<2)|(2<<8);
            SetRoom(6,3,false);
            Pending=OpeningBudget=Run.Remaining=1;
        }
        else if(VMCrown::Practice(*this))
        {
            Run.VisitVersion=6;
            Run.ChoiceBits=2<<8;
            // Use the real route deck in the dedicated practice profile.
            Run.Seed=100000;
            while(Run.Seed<101000 && VMCrown::Offer(Run,5,1)!=World) ++Run.Seed;
            SetRoom(5,1,false);
        }
        else if(VMFollow::Practice(*this))
        {
            for(auto* P:Team())
            {
                P->Kit.Path=World%2;
                P->Kit.Evolution=World/2;
                P->Kit.Rank=P->Kit.Evolution?3:1;
            }
            SetRoom(2,1);
        }
        else if(VMRedlineTour::Practice(*this))
        {
            for(auto* P:Team()) VMRedlineTour::Equip(P->Kit,World);
            SetRoom(2,1,false);
        }
        else if(VMLink::Practice(*this))
        {
            for(auto* P:Team()) VMLink::Equip(P->Kit,World);
            SetRoom(2,1);
        }
        else if(VMReaction::Practice(*this))
        {
            for(auto* P:Team()) VMReaction::Equip(P->Kit,World);
            SetRoom(2,1);
        }
        else if(VMPair::Practice(*this))
        {
            // Drop into an objective with two legal sockets. The standalone
            // tour never reads a campaign save and never writes a checkpoint.
            for(auto* P:Team())
                P->Kit.Surges=P->Kit.SurgeBank=3<<(2*VMPair::PracticePair(World));
            SetRoom(6,1);
        }
        else SetRoom(VMObjective::Tour(this)?2:1,1);
    }
}
void AVMState::SetRoom(int32 Leg,int32 Route,bool NewCheckpoint)
{
    GateCloses=0;
    Run.Leg=Leg;
    Run.Route=Route;
    Run.Serial++;
    Drops.Reset();
    Run.Countdown=0;
    Run.WaveBand=0;
    Run.FightStart=-1;
    FightAge=LastPose=0;
    Run.ResetEncounter();
    Run.Stage=VM::Fight;
    Dice.Initialize(Run.Layout());
    Foes.Reset();
    int32 Allies=FMath::Max(0,Team().Num()-1);
    Pending=VMPressure::EnemyCount(Run,Allies);
    Run.Remaining=Pending;
    OpeningBudget=Pending;
    WaveClock=0;
    SpawnIndex=0;
    Rebuild();
    int32 I=0;
    for(auto* P:Team()) Place(P,I++);
    if(!Run.Cache() && Level.Spawns.Num()>2)
    {
        FVMDrop Crate;
        Crate.Cost=VMEconomy::Crate(Run);
        Crate.Seed=Run.Layout();
        int32 Slot=1+Dice.RandRange(0,Level.Spawns.Num()-2);
        // A field cache must never hide a mission target. Preserve the RNG stream.
        const auto Nodes=VMObjective::Nodes(this);
        for(int32 Attempt=1;Attempt<Level.Spawns.Num();++Attempt)
        {
            if(!Nodes.ContainsByPredicate([&](const auto& N){return FVector::Dist2D(N.Pos,Level.Spawns[Slot])<N.Radius+125;})) break;
            Slot=1+Slot%(Level.Spawns.Num()-1);
        }
        AddDrop(Crate,Level.Spawns[Slot]);
    }
    if(!VMObjective::Tour(this) && Run.Destination()>=0)
        for(auto* Pilot:Team()) Pilot->Progress().Visited|=1<<Run.Destination();
    if(NewCheckpoint) Save(true);
    Sound(13,.45f);
    ForceNetUpdate();
    UE_LOG(LogTemp,Display,TEXT("VM DEPLOY planet=%d seed=%d leg=%d layout=%d obstacles=%d threats=%d destination=%s"),Run.World,Run.Seed,Run.Leg,Run.Layout(),Level.Solids.Num(),Pending,Run.PlaceName());
}
void AVMState::Rebuild()
{
    VMFieldAudio::Reset(*this);
    VMWeaponTraitFX::Reset(*this);
    VMLinkFX::Reset(*this);
    VMRedlineFX::Reset(*this);
    VMAwaken::Reset(*this);
    VMEvade::Reset(*this);
    VMMastery::Reset(*this);
    RoomMesh.Reset();
    VMArena::Clear(this);
    RuptureView.Reset();
    VMObjective::Clear(this);
    JunctionView.Reset();
    ConversionView.Reset();
    for(auto& Shot:Thrown) RemoveLayer(Shot.Visual);
    Thrown.Reset();
    for(auto& Pair:FieldModels) RemoveLayer(Pair.Value);
    FieldModels.Reset();
    for(auto& Part:Puppets) RemoveLayer(Part.Actor);
    Puppets.Reset();
    for(auto& Effect:Effects) RemoveLayer(Effect.Actor);
    for(auto& Cue:Markers) RemoveLayer(Cue.Actor);
    Markers.Reset();
    VMImpact::Clear(this);
    Effects.Reset();
    RemoveLayer(Arena); RemoveLayer(Lighting); RemoveLayer(Props);
    Arena=Layer(GetWorld());
    FVMesh Art;
    Level=FVMLevel();
    Level.Leg=Run.Leg; Level.Route=Run.Route;
    Level.VisitPlan=VMVisit::Plan(Run);
    Level.LongRoute=Run.VisitVersion>=3;
    Level.JunctionPath=VMJunction::Eligible(Run);
    bool Stream=Run.World>=0 && FApp::CanEverRender();
#if !UE_BUILD_SHIPPING
    // Accelerated fixture drivers can skip the countdown in one frame.
    if(Test && !FParse::Param(FCommandLine::Get(),TEXT("VMPerf"))) Stream=false;
#endif
    Level.Generate(Run.Layout(),Run.Destination(),Stream?nullptr:&Art);
    if(Stream) RoomMesh=MakeShared<FVMRoomMesh>(Level,Run.Layout(),Run.Destination());
    else Art.Attach(Arena->GetRootComponent());
    // Character movement refers to the floor by network ID. Use the replicated
    // game state as the outer and derive component names from replicated data.
    TInlineComponentArray<UBoxComponent*> OldColliders(this);
    for(UBoxComponent* C:OldColliders) C->DestroyComponent();
    int32 Collider=0;
    auto Block=[&](const FBox& B,FRotator Rotation=FRotator::ZeroRotator){
        FName Key(*FString::Printf(TEXT("Surface_%d_%d"),Run.Serial,Collider++));
        auto* Box=NewObject<UBoxComponent>(this,Key);
        Box->SetNetAddressable();
        Box->SetMobility(EComponentMobility::Static);
        Box->SetCanEverAffectNavigation(false);
        Box->SetGenerateOverlapEvents(false);
        Box->InitBoxExtent(B.GetExtent());
        Box->SetCollisionProfileName(TEXT("BlockAll"));
        Box->SetRelativeLocationAndRotation(B.GetCenter(),Rotation);
        Box->RegisterComponent();
    };
    Block(FBox(FVector(Level.Bounds.Min.X-200,Level.Bounds.Min.Y-200,-100),FVector(Level.Bounds.Max.X+200,Level.Bounds.Max.Y+200,0)));
    for(const auto& B:Level.Solids) Block(B);
    for(const auto& B:Level.Roofs) Block(B);
    for(const auto& G:Level.Grades) Block(G.Box,G.Rotation);
    Lighting=Layer(GetWorld());
    Light();
    Seen=Run.Serial;
    Displayed=-1;
}
FVMOffer AVMState::Offer(int32 Slot) const
{
    FRandomStream R(int32(uint32(Run.Layout())+17u));
    TArray<int32> List;
    for(int I=0;I<int32(UE_ARRAY_COUNT(VM::Guns));I++) if(Run.GunAllowed(I)) List.Add(I);
    for(int I=0;I<List.Num();I++) List.Swap(I,R.RandRange(I,List.Num()-1));
    int32 ID=List[Slot%List.Num()];
    return {ID,1+(ID+Run.Leg)%5,VMPressure::GunTier(Run)};
}
void AVMState::Grant()
{
    auto Proofs=[](const AVMPilot& Pilot)
    {
        const auto& A=Pilot.Progress();
        const int Bit=1<<Pilot.Kit.Op;
        return int(bool(A.Mastery&Bit))+int(bool(A.TraitMastery&Bit));
    };
    TMap<AVMPilot*,int> Before;
    if(Run.Boss()) for(auto* Pilot:Team()) Before.Add(Pilot,Proofs(*Pilot));
    VMArchive::OnClear(*this);
    if(Run.FinalBoss()) SecureWorld();
    Run.Stage=VM::Reward;
    for(auto* Pilot:Team()) VMConversion::Reset(*Pilot);
    Run.GridTime=-1;
    Run.GridStrike=0;
    Run.GridPoint=FVector::ZeroVector;
    // Boss points are paid on the gate transition, outside reward previews.
    for(auto* P:Team())
    {
        if(P->Kit.HP<=0) P->Kit.HP=35;
        P->Kit.ClearBarrier();
        P->Kit.Credit(VMEconomy::ClearPay(Run));
        if(VMEcho::Settle(*P)) continue;
        if(Run.Boss() && Proofs(*P)>Before.FindRef(P))
        {
            P->Tell(TEXT("Operator challenge complete   /   Visit the Armory"),13);
            continue;
        }
        P->Tell(VMVisit::Patrol(Run)!=VMVisit::EPatrol::None?
            FString::Printf(TEXT("Patrol cleared   /   +%d bonus salvage"),VMVisit::Bounty):
            FString(TEXT("Area clear   /   Recover the cache")),13);
    }
}
void AVMState::Finish(bool Win,bool Pushing)
{
    if(!HasAuthority() || Run.Stage<VM::Fight || Run.Stage>VM::Gate) return;
    if(Win && (Run.Stage!=VM::Gate || !Run.Departure())) return;
    if(Pushing && (!Win || Run.World>=5 || Run.World>=Run.Furthest || VMObjective::Tour(this))) return;
    VMEconomy::Record(this,Win);
    Run.TotalKills+=Run.Kills;
    Run.Best=FMath::Max(Run.Best,Run.PriorKills+Run.Kills);
    for(auto* P:Team())
    {
        Run.LifetimeDamage+=P->Kit.DamageDone;
        Run.LifetimeRevives+=P->Kit.Rescues;
    }
    RecordDebrief(Win,Pushing);
    if(Pushing)
    {
        Run.Stake=Run.Payout();
        ++Run.Pushes;
        Run.PriorKills+=Run.Kills;
        Run.PriorSeconds+=Run.Elapsed;
        Run.Kills=Run.Elapsed=Run.ChoiceBits=0;
        RunClock=0;
        Run.ClearedHere=false;
        ++Run.World;
        // Keep each player's rolls, class, upgrades, relics, prices and
        // salvage. SetRoom handles refills and snapshots the next landing.
        for(auto* P:Team())
        {
            auto& K=P->Kit;
            K.Frags=K.Shots=K.WeakHits=K.DamageDone=K.DamageTaken=K.Rescues=0;
            K.Earned=K.FieldSpent=K.ShopSpent=K.Downs=0;
            K.Output={};
            K.BladeKills=K.AirCritKills=K.PrecisionKills=K.HeatKills=K.SkillFeats=K.TraitFeats=0;
        }
        SetRoom(1,1);
        return;
    }
    Run.Stage=Win?VM::Extracted:VM::Lost;
    for(auto* Pilot:Team())
    {
        VMConversion::Reset(*Pilot);
        Pilot->Kit.Conversion=VMConversion::Stock;
    }
    if(Win) ++Run.Victories;
    Run.Settle(Win);
    for(auto* P:Team()) if(!P->IsLocallyControlled()) P->Progress().Points+=Run.Settled;
    Run.CanResume=false;
    Run.SavedWorld=-1; Run.SavedLeg=Run.SavedCount=0;
    Profile->Checkpoint=FVMRun();
    Profile->Crew.Reset(); Profile->Kits.Reset(); Profile->Timers.Reset();
    Profile->Field.Reset(); Profile->Inventory=FVMKit();
    Save(false);
    ForceNetUpdate();
    Sound(Win?13:8);
}
void AVMState::Tick(float Dt)
{
    Super::Tick(Dt);
    if(HasAuthority()) Lobby.HostTick(*this);
    if(Run.Serial<=0) return;
    if(HasAuthority() && (Run.Stage==VM::Gate || GateCloses>0)) VMGate::Tick(*this);
    if(Seen!=Run.Serial) Rebuild();
    if(RoomMesh && Arena.IsValid() && RoomMesh->Upload(Arena.Get())) RoomMesh.Reset();
    FieldTick();
    if(Displayed!=Run.Stage)
    {
        RemoveLayer(Props);
        Props=Layer(GetWorld());
        RefreshProps();
        Displayed=Run.Stage;
    }
    VMEchoArt::Tick(*this,Dt);
    if(TraitEffects || LinkEffects || RedlineEffects)
    {
        const auto* Local=GetNetMode()==NM_Standalone?Cast<AVMPilot>(UGameplayStatics::GetPlayerPawn(this,0)):nullptr;
        VMWeaponTraitFX::Tick(*this,Local && Local->Screen!=VM::None?0.f:Dt);
        VMLinkFX::Tick(*this,Local && Local->Screen!=VM::None?0.f:Dt);
        VMRedlineFX::Tick(*this,Local && Local->Screen!=VM::None?0.f:Dt);
    }
    VMJunctionArt::Tick(*this,Dt);
    if(VMRange::Active(*this)) VMRange::Tick(*this,Dt);
    else if(HasAuthority() && Run.Stage>=VM::Fight && Run.Stage<=VM::Gate)
    {
        bool Paused=false,Alive=false,Claimed=true,Discovered=false;
        auto T=Team();
        for(auto* P:T)
        {
            if(T.Num()==1 && P->IsLocallyControlled() && P->Screen!=VM::None) Paused=true;
            Alive|=P->Kit.HP>0;
            Discovered|=VMArchive::Observe(P->Progress(),P->Kit);
            if(P->Kit.HP>0) Claimed&=P->Kit.Claimed;
        }
        // Preserve the discovery even if the crew immediately returns to
        // base. The resume point remains the previous safe room boundary.
        if(Discovered)
        {
            Save(false);
            ForceNetUpdate();
        }
        if(!Alive) Finish(false);
        else if(Paused && GetNetMode()!=NM_Standalone)
        {
            // A listen host left alone can pause too. Keep network deadlines
            // aligned while the match is frozen and the UE clock keeps running.
            for(auto* Pilot:T)
            {
                auto& C=Pilot->Combo;
                const float Previous=float(GetServerWorldTimeSeconds())-Dt;
                if(C.Until>Previous) C.Until+=Dt;
                if(Pilot->Follow.Until>Previous) Pilot->Follow.Until+=Dt;
                if(C.ReadyAt>Previous) C.ReadyAt+=Dt;
                if(Pilot->CrownUntil>Previous) Pilot->CrownUntil+=Dt;
                if(Pilot->NextReaction>Previous) Pilot->NextReaction+=Dt;
            }
            const float Last=float(GetServerWorldTimeSeconds())-Dt;
            for(auto& F:Foes)
            {
                if(F.PrimeUntil>Last) F.PrimeUntil+=Dt;
                if(F.ReactAfter>Last) F.ReactAfter+=Dt;
            }
        }
        else if(!Paused)
        {
            if(Run.Stage==VM::Fight && !RoomMesh)
            {
                const bool Opening=Run.WaveBand==0;
                VMEncounter::Advance(Run,Level,T);
                // Mender's passive opens with protection once the squad leaves
                // spawn. Waiting at the entrance never spends the eight seconds.
                if(Opening && Run.WaveBand>0)
                    for(auto* Pilot:T)
                        if(Pilot->Kit.Op==1 && !Pilot->Kit.Trait) Pilot->Kit.Shield(15);
            }
            // Shopping and squad discussions should never raise the next wave's threat.
            if(Run.Stage==VM::Fight && Run.WaveBand>0) RunClock+=Dt;
            Run.Elapsed=int32(RunClock);
            if(Run.Stage==VM::Fight)
            {
                for(auto* Pilot:T)
                {
                    // Let the owner know a window closed even if its estimate
                    // of server time lags. No per-frame countdown replication.
                    if(Pilot->Follow.Id>=0 && VMFollow::Remaining(*Pilot)<=0) Pilot->Follow={};
                    auto& Combo=Pilot->Combo;
                    if(Combo.Need>=0 && (GetNetMode()==NM_Standalone?RunClock:GetServerWorldTimeSeconds())>=Combo.Until)
                    {
                        Combo.Need=INDEX_NONE;
                        Combo.Until=0;
                    }
                    Pilot->FeatTime=FMath::Max(0.f,Pilot->FeatTime-Dt);
                    VMConversion::Step(*Pilot,Dt);
                }
                // Replicate whole seconds only, using the exact deadline even
                // when the first action occurred late in the displayed second.
                for(auto* P:T) if(P->Kit.EchoUntil>0)
                {
                    auto& K=P->Kit;
                    K.EchoSeconds=FMath::Max(0,FMath::CeilToInt(K.EchoUntil-RunClock));
                    if(!K.EchoSeconds)
                    {
                        K.EchoProgress=0;
                        K.EchoUntil=0;
                    }
                }
                if(Run.Countdown>0) Run.Countdown=FMath::Max(0.f,Run.Countdown-FMath::Min(Dt,.1f));
                else if(Run.WaveBand>0)
                {
                    if(Run.Hold())
                    {
                        VMObjective::Step(this,Dt);
                        VMEncounter::Secure(*this);
                    }
                    if(Run.FightStart<0) Run.FightStart=float(GetServerWorldTimeSeconds())-Dt;
                    FightAge+=Dt;
                    Simulate(FMath::Min(Dt,.075f));
                    if(Run.Boss())
                    {
                        VMJunction::Step(*this,Dt);
                        VMArena::Step(this,Dt);
                    }
                    VMEvade::Resolve(*this);
                }
                if(Run.Remaining<=0 && (!Run.Hold() || Run.Charge>=1)) Grant();
            }
            else if(Run.Stage==VM::Reward && Claimed)
            {
                Run.Stage=VM::Gate;
                for(auto* Pilot:T)
                {
                    auto& Account=Pilot->Progress();
                    Account.Earn(Run.ClearXP());
                    // At the final boss there is no following room transition
                    // to pay the bonus. Bank it once, before saving the gate.
                    if(Run.FinalBoss() && Run.Departure()) Account.Points+=2;
                }
                Save(true);
            }
        }
    }
    if(!Thrown.IsEmpty())
    {
        const auto Pilots=Team();
        const bool Frozen=GetNetMode()==NM_Standalone && Pilots.Num()==1 && Pilots[0]->Screen!=VM::None;
        if(!Frozen) Flight(Dt);
    }
    Visuals(Dt);
    if(GetNetMode()!=NM_DedicatedServer)
    {
        VMCore::Visuals(*this,Dt);
        VMBlade::Visuals(*this,Dt);
        VMAwaken::Draw(*this,Dt);
        VMEvade::Draw(*this,Dt);
        VMMastery::Draw(*this,Dt);
    }
    VMObjective::Render(this,Dt);
    VMArena::Visuals(this,Dt);
#if !UE_BUILD_SHIPPING
    static const bool bSquadCheck=VM::NetCheck();
    static const bool Planets=bSquadCheck && FParse::Param(FCommandLine::Get(),TEXT("VMPlanetTest"));
#endif
    for(int32 I=Effects.Num()-1;I>=0;I--)
    {
        auto& E=Effects[I];
        E.Time+=Dt;
        if(E.Time>=E.Life || !E.Actor.IsValid()){RemoveLayer(E.Actor); Effects.RemoveAtSwap(I); continue;}
        if(E.Radial) E.Actor->SetActorScale3D(FVector(.1f+.9f*FMath::Sqrt(E.Time/E.Life)));
    }
    VMAbility::Advance(this,Dt);
    VMImpact::Tick(this,Dt);
    VMConversionArt::Tick(*this,Dt);
#if !UE_BUILD_SHIPPING
    if(Test && HasAuthority()) Verify(Dt);
    static const bool ExpeditionCheck=FParse::Param(FCommandLine::Get(),TEXT("VMExpeditionCheck"));
    if(ExpeditionCheck)
    {
        extern void VMExpeditionCheck(AVMState*);
        VMExpeditionCheck(this);
        return;
    }
    static const bool DisconnectCheck=FParse::Param(FCommandLine::Get(),TEXT("VMDisconnectCheck"));
    if(DisconnectCheck)
    {
        extern void VMDisconnectCheck(AVMState*);
        VMDisconnectCheck(this);
        return;
    }
    if(bSquadCheck && FParse::Param(FCommandLine::Get(),TEXT("VMFinishCheck")))
    {
        extern void VMFinishCheck(AVMState*);
        VMFinishCheck(this);
        return;
    }
    if(Planets)
    {
        extern void VMPlanetTest(AVMState*,float);
        VMPlanetTest(this,Dt);
        return;
    }
    static const bool Four=FParse::Param(FCommandLine::Get(),TEXT("VMFourCheck"));
    if(bSquadCheck && Four) { VMAbility::NetReview(this,Dt); return; }
    if(bSquadCheck)
    {
        if(AmbientClock==5)
        {
            extern void VMEchoNetCheck(AVMState&);
            VMEchoNetCheck(*this);
            return;
        }
        // Inspect the other player's replicated kit after rejoining at the gate.
        if(!HasAuthority() && Run.Stage==VM::Gate && Run.Leg==3 && AmbientClock==0)
        {
            for(auto* Local:Team()) if(Local->IsLocallyControlled() && Local->LastRoom==Run.Serial)
            {
                const auto Crew=VMSquadView::Roster(*Local);
                if(Crew.Num()!=2 || Crew[0]->Kit.Relics!=32 || Crew[1]->Kit.Relics!=17) continue;
                Local->Menu(VM::Pause);
                Local->Choose(VM::InspectSquad);
                Local->Choose(1);
                if(Local->Screen==VM::Squad && Local->Selected==1 && Crew[1]->Kit.Gun==1 && Crew[1]->Kit.Path==0 &&
                    Crew[1]->Kit.Money==137 && Crew[0]->Kit.Gun==2 && VMSquadView::Test(*Local))
                {
                    UE_LOG(LogTemp,Display,TEXT("VM INSPECT PASS guest selected host with distinct gun, path and relics"));
                }
                else { UE_LOG(LogTemp,Error,TEXT("VM INSPECT FAIL wrong kit")); }
                AmbientClock=5;
            }
        }
        // Have each peer pick a different branch through its own menu.
        // The host must observe both claims before banking the checkpoint.
        if(Run.Stage==VM::Reward && Run.Leg==3)
        {
            const int Branch=HasAuthority()?0:1;
            for(auto* P:Team())
            {
                if(!P->IsLocallyControlled() || P->Kit.Claimed || P->LastRoom!=Run.Serial ||
                   P->Kit.Op!=(Branch?3:0) || !P->Near(0) || P->Screen==VM::Loot) continue;
                const auto Hand=VMReward::Deal(Run,P->Kit);
                for(int I=0;I<3;++I) if(Hand[I].Kind==VMReward::EKind::Path && Hand[I].Id==Branch)
                {
                    P->Menu(VM::Loot);
                    P->Choose(I);
                    break;
                }
            }
        }
        // The guest reaches step 4 after observing its ordnance cooldown.
        // The negative timer belongs to the host's setup for the boss chest.
        if(!HasAuthority() && Run.Stage==VM::Gate && Run.Leg==3 && AmbientClock==4)
        {
            for(auto* P:Team()) if(P->IsLocallyControlled() && P->Kit.Op==3 && P->Kit.Path==1 && P->Kit.Rank==1)
            {
                UE_LOG(LogTemp,Display,TEXT("VM CACHE PASS guest received Pyre branch"));
                AmbientClock=0;
            }
        }
        if(HasAuthority() && AmbientClock<0 && Run.Stage==VM::Fight && Team().Num()==2)
        {
            AmbientClock-=Dt;
            if(AmbientClock<-2.8f)
            {
                for(auto* Member:Team()) if(!Member->IsLocallyControlled())
                {
                    const double Offset=FVector::Dist2D(Member->GetActorLocation(),Level.Start);
                    if(Member->DashCooldown>0 && Offset>225)
                    {
                        UE_LOG(LogTemp,Display,TEXT("VM DASH PASS host observed guest movement and cooldown offset=%.1f"),Offset);
                    }
                    else { UE_LOG(LogTemp,Error,TEXT("VM DASH FAIL guest offset=%.1f remaining=%.2f"),Offset,Member->DashCooldown); }
                }
                SetRoom(3,3,false);
                Pending=Run.Remaining=0;
                Run.Countdown=0;
                Grant();
                for(auto* P:Team())
                {
                    const bool Host=P->IsLocallyControlled();
                    P->Kit.Op=Host?0:3;
                    P->SetActorLocation(Level.Stations[0]+FVector(-155,Host?64:-64,92));
                    P->ForceNetUpdate();
                }
                AmbientClock=-1;
            }
        }
        if(HasAuthority() && AmbientClock<0 && Run.Stage==VM::Gate && Team().Num()==2)
        {
            AmbientClock=0;
            const auto Players=Team();
            AVMPilot* Host=Players[0]->IsLocallyControlled()?Players[0]:Players[1];
            AVMPilot* Guest=Players[0]==Host?Players[1]:Players[0];
            if(Host->Kit.Path!=0 || Guest->Kit.Path!=1 || Host->Kit.Rank!=1 || Guest->Kit.Rank!=1)
            { UE_LOG(LogTemp,Error,TEXT("VM CACHE FAIL mismatched personal choices")); }
            else { UE_LOG(LogTemp,Display,TEXT("VM CACHE PASS host observed distinct choices")); }
            Host->Kit.Relics=17; Host->Kit.Gun=1; Host->Kit.Money=137;
            Guest->Kit.Relics=32; Guest->Kit.Gun=2; Guest->Kit.Money=19;
            Guest->Kit.Ammo=3; Guest->Kit.Mod=4; Guest->Skill=12.f;
            Run.Stage=VM::Gate;
            Save(true);
            EnterBase();
            // Reorder the save and add an absent third member. Exercise both
            // rejection and a successful two-person continuation over LAN.
            Profile->Crew.Swap(0,1); Profile->Kits.Swap(0,1); Profile->Timers.Swap(0,1);
            Profile->Crew.Add(TEXT("absent")); Profile->Kits.AddDefaulted(); Profile->Timers.Add(FVector::ZeroVector);
            TArray<int32> Slots;
            const FString Original=Guest->Participant;
            Guest->Participant=TEXT("newcomer");
            const bool Rejected=!MatchCrew(Slots);
            Guest->Participant=Original;
            Host->SetActorLocation(Level.Stations[3]+FVector(-147,0,92));
            Launch(0,true);
            if(Host->Screen==VM::ReviewCrew) Host->Choose(1);
            if(Rejected && Run.Stage==VM::Gate && Profile->Crew.Num()==2 && !Profile->Crew.Contains(TEXT("absent")) &&
                Host->Kit.Path==0 && Host->Kit.Rank==1 && Guest->Kit.Path==1 && Guest->Kit.Rank==1 &&
                Host->Kit.Relics==17 && Host->Kit.Gun==1 && Host->Kit.Money==137 &&
                Guest->Kit.Relics==32 && Guest->Kit.Gun==2 && Guest->Kit.Money==19 &&
                Guest->Kit.Ammo==3 && Guest->Kit.Mod==4 && Guest->Skill==12.f)
            {
                UE_LOG(LogTemp,Display,TEXT("VM CREW PASS rejected newcomer, restored both kits by ID, removed absent profile"));
                Guest->Scoped=false;
                AmbientClock=5;
            }
            else { UE_LOG(LogTemp,Error,TEXT("VM CREW FAIL resume")); }
        }
        if(HasAuthority() && Run.Stage==VM::Base && Team().Num()==2)
        {
            AmbientClock+=Dt;
            if(AmbientClock>1.2f) Launch(0,false);
        }
        if(Run.Stage==VM::Fight)
        {
            for(auto* P:Team())
            {
                // The squad replay deliberately starts the room with the guest.
                if(!HasAuthority() && P->IsLocallyControlled() && Run.WaveBand==0)
                    P->AddMovementInput(FVector::ForwardVector);
                if(HasAuthority()) P->Guard=60;
                if(HasAuthority() && !P->IsLocallyControlled() && P->Grenade>0 && AmbientClock==0)
                {
                    UE_LOG(LogTemp,Display,TEXT("VM SQUAD PASS host received client ordnance in layout %d"),Run.Layout());
                    AmbientClock=-1;
                }
                if(!HasAuthority() && P->IsLocallyControlled() && Run.Countdown<3 && P->GetController())
                {
                    if(AmbientClock==0)
                    {
                        P->Auto=true;
                        P->GetController()->SetControlRotation(SquadAim);
                        P->WantsScope=true;
                        P->Stance(false,true);
                        AmbientClock=1;
                    }
                    else if(AmbientClock==1 && !Foes.IsEmpty() && P->Scoped && P->Aim>=1)
                    {
                        const FVector Axis=P->Eye->GetForwardVector();
                        const FVector Rear=P->Weapon.Sight()-P->Origin();
                        const FVector Front=P->Weapon.SightFront()-P->Origin();
                        if(!Axis.Equals(SquadAim.Vector(),.0001) || (Rear|Axis)<=0 || ((Front-Rear)|Axis)<1
                            || (Rear^Axis).Size()>=.01 || (Front^Axis).Size()>=.01)
                        {
                            UE_LOG(LogTemp,Error,TEXT("VM VIEW FAIL guest axis=%s rear=%s front=%s"),
                                *Axis.ToString(),*Rear.ToString(),*Front.ToString());
                            AmbientClock=-1;
                            continue;
                        }
                        P->Act(0,0,Axis);
                        AmbientClock=2;
                    }
                    else if(AmbientClock==2 && P->Kit.Shots==1 && P->Kit.Ammo==P->Kit.MaxAmmo()-1 &&
                        VMImpact::Quads(this)>0)
                    {
                        UE_LOG(LogTemp,Display,TEXT("VM VIEW PASS guest aligned both sights and received one confirmed shot"));
                        P->Act(3,0,FVector::ForwardVector);
                        AmbientClock=3;
                    }
                    else if(AmbientClock==3 && P->Grenade>0 && P->GetMovementBase()!=nullptr)
                    {
                        UE_LOG(LogTemp,Display,TEXT("VM SQUAD PASS client grounded, received wave and cooldown in layout %d"),Run.Layout());
                        if(!P->TryDash(0,-1)) { UE_LOG(LogTemp,Error,TEXT("VM DASH FAIL guest could not initiate dash")); }
                        AmbientClock=4;
                    }
                }
            }
        }
    }
#endif
}
void AVMState::FX_Implementation(FVector_NetQuantize10 A,FVector_NetQuantize10 B,int32 Tint,float Radius,int32 Cue)
{
    if(Cue>=0 && !VMFieldAudio::Effect(*this,B,Cue)) Sound(Cue,.44f,FMath::FRandRange(.89f,1.08f));
    FVMesh M;
    const uint32 C=uint32(Tint)|0xff000000u;
    if(Radius>0)
    {
        for(int I=0;I<24;I++)
        {
            FVector D=FVector::ForwardVector.RotateAngleAxis(15*I,FVector::UpVector);
            if(I%3) M.Tube(D*Radius,D.RotateAngleAxis(15,FVector::UpVector)*Radius,2,1,C,4);
            if(I%2==0) M.Tube(D*Radius*.36,D*Radius*.81+FVector(0,0,FMath::FRandRange(.04f,.8f)*Radius),2.6f,.1f,C,4);
        }
    }
    else
    {
        if(FVector::DistSquared(A,B)>225) M.Tube((A-B)*.88,FVector::ZeroVector,.47,.95,C,5);
        for(int I=0;I<6;I++) M.Tube(FVector::ZeroVector,FMath::VRand()*FMath::RandRange(8,32),1.4,0,C,4);
    }
    AActor* V=Layer(GetWorld());
    V->SetActorLocation(B);
    M.Attach(V->GetRootComponent(),false);
    Effects.Add(FVMEffect{V,Radius>0?.28f:.065f,0,Radius>0});
}
