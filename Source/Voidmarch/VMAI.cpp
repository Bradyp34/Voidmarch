#include "VMGame.h"
#include "VMFieldAudio.h"
#include "VMRange.h"
#include "VMCrown.h"
#include "VMVisit.h"
#include "VMPressure.h"
#include "VMEncounter.h"
#include "VMesh.h"
#include "VMNav.h"
#include "VMMove.h"
#include "VMBeast.h"
#include "VMFamily.h"
#include "VMRupture.h"
#include "VMRuptureArt.h"
#include "Kismet/GameplayStatics.h"
#include "VMObjective.h"
#include "VMMantle.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"

namespace VMNav
{
    // Test wall footprints for movement, full slabs for sight and projectiles.
    template<int32 Axes>
    double HitBoxes(const TArray<FBox>& Solids,FVector A,FVector D,double Limit,double Margin,FVector* Normal=nullptr)
    {
        double Best = Limit;
        for (const FBox& B : Solids)
        {
            double Lo=0, Hi=Best;
            int32 Face=INDEX_NONE;
            for (int32 Axis=0; Axis<Axes; ++Axis)
            {
                const double Min=B.Min[Axis]-Margin-A[Axis];
                const double Max=B.Max[Axis]+Margin-A[Axis];
                if (FMath::Abs(D[Axis])<1.e-9)
                {
                    if (Min>0 || Max<0) { Hi=-1; break; }
                }
                else
                {
                    double NearT=Min/D[Axis], FarT=Max/D[Axis];
                    if (NearT>FarT) Swap(NearT,FarT);
                    if (NearT>=Lo) { Lo=NearT; Face=Axis; }
                    Hi=FMath::Min(Hi,FarT);
                    if (Hi<Lo) break;
                }
            }
            if (Hi>=Lo && Hi>1.e-6 && Lo<Best)
            {
                Best=Lo;
                if (Normal)
                {
                    *Normal=FVector::ZeroVector;
                    if (Face!=INDEX_NONE) (*Normal)[Face]=D[Face]>0?-1.:1.;
                    else *Normal=-D.GetSafeNormal();
                }
                if (Best<=0) break;
            }
        }
        return Best;
    }

    bool Walkable(const FVMLevel& Level,FVector A,FVector B,float Clearance)
    {
        return HitBoxes<2>(Level.Solids,A,B-A,1,Clearance)>=1.-1.e-6;
    }
    FVector Ground(const FVMLevel& Level,FVector P)
    {
        P.Z=Level.Floor(P);
        return P;
    }
    constexpr float Heights[] = {44,105,125};
    constexpr float Avoid[] = {36,53,40};
    constexpr float Radius[] = {118,255,185};
    constexpr float Cadence[] = {1.02f,1.12f,1.05f};
    constexpr float Rest[] = {.68f,1.05f,.90f};
    constexpr float Damage[] = {14,27,18};
    constexpr float Speed[] = {408,232,275};
    // Even a light opening enemy can take two Pulse rifle weak hits.
    // Keep shields separate so switching to shock still pays off.
    constexpr float HP[] = {118,302,158};
    constexpr int32 Light[] = {0xFF6238,0xFFA325,0xAEFF52};

    // Resolve separation pushes and gravity-well pulls against walls as
    // well as normal movement. Smallest correction allows wall sliding.
    FVector Project(FVector P,const FVMLevel& Level,float Extent)
    {
        for (const FBox& B : Level.Solids)
        {
            const double L=B.Min.X-Extent-P.X, R=B.Max.X+Extent-P.X;
            const double D=B.Min.Y-Extent-P.Y, U=B.Max.Y+Extent-P.Y;
            if (L>=0 || D>=0 || R<=0 || U<=0) continue;
            const double X=-L<R ? L : R, Y=-D<U ? D : U;
            if (FMath::Abs(X)<FMath::Abs(Y)) P.X+=X;
            else P.Y+=Y;
        }
        return Ground(Level,P);
    }
    FVector Advance(const FVMLevel& Level,FVector P,FVector Step,float Extent)
    {
        // Preserve ground speed up and down slopes. Actual feet placement
        // follows the destination patch even when crossing a ramp seam.
        const FVector Normal=Level.FloorNormal(P);
        if (Normal.Z>.01 && Normal.Z<.99999)
        {
            const double Height=-(Step|Normal)/Normal.Z;
            Step=FVector(Step.X,Step.Y,Height).GetClampedToMaxSize(Step.Size());
        }
        return Project(P+Step,Level,Extent);
    }
    FVector StanceNormal(const FVMLevel& Level,FVector P,double Span)
    {
        // Sample the ground under opposite feet. A creature crossing the
        // crest then pitches continuously instead of snapping upright.
        const FVector X(Span,0,0),Y(0,Span,0);
        return FVector(Level.Floor(P-X)-Level.Floor(P+X),Level.Floor(P-Y)-Level.Floor(P+Y),2*Span).GetSafeNormal();
    }
    constexpr const TCHAR* MoveNames[]={
        TEXT("Bite"),TEXT("Ground slam"),TEXT("Spore bolt"),TEXT("Pounce"),
        TEXT("Charge"),TEXT("Fault line"),TEXT("Fan volley"),TEXT("Gravity well"),
        TEXT("Starfall"),TEXT("Rupture"),TEXT("Javelin"),TEXT("Crossfire"),TEXT("Vault strike"),
        TEXT("Pincer sweep"),TEXT("Flare bloom"),TEXT("Twin sting"),TEXT("Wing slash"),
        TEXT("Bore line"),TEXT("Undertow"),TEXT("Stampede"),TEXT("Fire walk"),
        TEXT("Prism ray"),TEXT("Seed rain"),TEXT("Cross stitch"),TEXT("Pollen burst"),
        TEXT("Thorn hedge"),TEXT("Moonfall"),TEXT("Sun lanes"),TEXT("Rime fan"),TEXT("Cross rails"),
        TEXT("Rune seal"),TEXT("Tidal rift"),TEXT("Caldera"),TEXT("Tar surge"),TEXT("Forked lightning")
    };
    static_assert(UE_ARRAY_COUNT(MoveNames)==MoveCount);
    constexpr float Reach[]={310,340,1070,810,1060,910,1150,1290,2750,2310,1990,2150,
        1490,2470,1850,2410,2160,2210,1680,2450,1960,2260};
    constexpr float Strength[]={.82f,.90f,.73f,1.06f,.74f,.84f,1.f,.64f,1.42f,.62f,.71f,.73f,
        .68f,.65f,.82f,.66f,.70f,.76f,.77f,.66f,.78f,.68f};
    static_assert(UE_ARRAY_COUNT(Reach)==MoveCount-Scissor && UE_ARRAY_COUNT(Strength)==MoveCount-Scissor);

    static int32 Accent(const FVMFoe& F)
    {
        if(const auto* Clan=VMFamily::Find(F.Family)) return Clan->Light;
        return F.Breed?VMBeast::Info(F.Breed).Light:Light[F.Type];
    }
    constexpr int32 Signature[]={
        Leap, Quake, Volley, Rush, Gravity, Gravity, Trail, Rush, Star, Gravity, Trail, Scatter
    };
    // Keep one shooter and one closer in the opening pair, even on boss
    // adds. The total ranged share then varies with the chosen difficulty.
    static bool CasterSlot(const FVMRun& Run,int32 Index)
    {
        const int32 Rank=VMPressure::Difficulty(Run);
        const bool OneInThree=(Run.Cache() && !Run.VisitVersion) || (Run.ShortVisit() && Rank==0);
        const int32 Size=OneInThree?3:Rank==1?2:5;
        const int32 Offset=Index-int32(Run.Boss());
        const int32 Slot=Offset%Size;
        FRandomStream Group(int32(uint32(Run.Layout())^((uint32(Offset/Size)+1u)*0x914ac3b7u)));
        if (Slot<2) return Slot==Group.RandRange(0,1);
        if (OneInThree) return false;
        return (Slot==Group.RandRange(2,4))!=(Rank==2);
    }

    // Authored opening pairs make a habitat recognizable. The mobile or
    // heavy lead and their partner enter in seeded order. Later arrivals
    // mix in visitors, without granting a second healer to a looping wave.
    static void SetBreed(FVMFoe& F,const FVMRun& Run,int32 Slot,bool Escort,int32 Pick)
    {
        using namespace VMBeast;
        struct FPack { EBreed Light,Heavy,Rear,Flanker,Crusher,Support; };
        constexpr FPack Habitat[]={
            {Stinger, Bellmaw,Seedmother, Razorwing,Ironhorn,Lifebloom}, // Earth
            {Hookjaw, Borer,  Glassray,   Razorwing,Ironhorn,Loom},      // Luna
            {Firepod, Borer,  Seedmother, Ironhorn, Kilnback,Loom},     // Mars
            {Stinger, Bellmaw,Glassray,   Razorwing,Kilnback,Lifebloom}, // Europa
            {Firepod, Borer,  Glassray,   Ironhorn, Razorwing,Loom},     // Belt
            {Hookjaw, Bellmaw,Seedmother, Kilnback, Ironhorn,Lifebloom}, // Ruins
            {Hookjaw, Bellmaw,Glassray,   Razorwing,Kilnback,Loom},      // Deimos
            {Firepod, Borer,  Seedmother, Razorwing,Kilnback,Lifebloom}, // Io
            {Stinger, Borer,  Seedmother, Ironhorn, Kilnback,Lifebloom}, // Titan
            {Stinger, Bellmaw,Glassray,   Ironhorn, Razorwing,Loom}      // Neptune
        };
        static_assert(UE_ARRAY_COUNT(Habitat)==VMTravel::Count);
        const auto& Local=Habitat[FMath::Clamp(Run.Destination(),0,VMTravel::Count-1)];
        const int32 Rank=VMPressure::Difficulty(Run);
        const int32 Arrival=Slot-int32(Run.Boss());
        if(Rank==0)
        {
            // Basic attacks and pincer sweeps. No healers or area denial.
            if(F.Type==0 && Pick<40) F.Breed=Hookjaw;
            return;
        }
        if(!Escort && Arrival<2 && Run.Leg>1)
        {
            if(F.Type==2) F.Breed=Rank==2?Local.Support:Local.Rear;
            else if(Rank==2) F.Breed=Pick<50?Local.Flanker:Local.Crusher;
            else F.Breed=Pick<50?Local.Light:Local.Heavy;
            F.Type=(F.Breed-1)/4;
            return;
        }
        if(Run.World==0 && Run.Leg==1 && !Slot) return;
        // Keep the role the patrol contract or caster quota assigned.
        // Use a separate stream so the mix cannot shift spawn locations.
        FRandomStream Deck(int32(uint32(Run.Layout())^((uint32(Slot)+1u)*0x9701fa27u)));
        const int32 Pool=Run.Branched()?VMTravel::Count:int32(UE_ARRAY_COUNT(VM::Worlds));
        const auto& Visitor=Habitat[Deck.RandRange(0,Pool-1)];
        const auto& Pack=Deck.RandRange(0,2)==0?Visitor:Local;
        if(Rank==2 && Deck.RandRange(0,1))
        {
            F.Breed=F.Type==2?Loom:F.Type==0?Razorwing:Pick<50?Kilnback:Ironhorn;
        }
        else F.Breed=F.Type==2?Pack.Rear:F.Type==0?Pack.Light:Pack.Heavy;
    }

    FVMFoe MakeFoe(const FVMRun& Run,int32 Index,int32 Allies,bool Boss,FRandomStream& Roll,bool Tour)
    {
        // Insert the optional escort after the opening pair. Offset the
        // remaining slots so the original wave keeps every role and roll.
        const auto Patrol=VMVisit::Patrol(Run);
        const bool Contract=Patrol!=VMVisit::EPatrol::None && Index>=2;
        const bool Escort=Contract && Index<2+VMVisit::Escorts;
        const int32 Slot=Contract && !Escort?Index-VMVisit::Escorts:Index;
        const uint32 Key=uint32(Slot)+(Escort?0x80000000u:0u);
        Roll.Initialize(int32(uint32(Run.Layout()) ^ (Key+1u)*0x86e19975u));
        FVMFoe F;
        F.Boss=Boss;
        F.Family=Run.Branched()?VMFamily::At(Run.Destination()):0;
        F.Variant=Roll.RandRange(0,17);
        const int32 Pick=Roll.RandRange(0,99);
        if (Boss)
        {
            const int32 ID=VMVisit::BossIndex(Run);
            if(const auto* Clan=VMFamily::Find(F.Family))
            {
                const auto& Leader=Clan->Leaders[ID&1];
                F.Type=Leader.Body;
                F.Variant=Leader.Mantle+4*Roll.RandRange(0,3);
            }
            else
            {
                F.Type=ID%3;
                F.Variant=ID/3+4*Roll.RandRange(0,3);
            }
        }
        else if (Run.Leg==1 && Index<4)
        {
            // Each opening pair still has one shooter and one closer.
            constexpr int32 Intro[][4]={{0,2,1,2},{2,0,2,1},{1,2,2,0},{2,1,0,2}};
            F.Type=Intro[Run.VisitVersion?VMVisit::Draw(Run,0x77fa8bu)%4:0][Index];
        }
        else if(Escort) F.Type=Patrol==VMVisit::EPatrol::IronGuard?1:2;
        else if (CasterSlot(Run,Slot)) F.Type=2;
        else
        {
            const int32 Rank=VMPressure::Difficulty(Run);
            F.Type=Pick<(Rank==0?76:Rank==2?45:62)?0:1;
        }

        // Planet tour uses the legacy objective schedule. It still previews
        // new breeds without changing the schedule of a saved expedition.
        if(!Boss && Run.ShortVisit()) SetBreed(F,Run,Slot,Escort,Pick);
        else if(!Boss && (Run.VisitVersion>=3 || Tour) && !(Run.Leg==1 && Run.World==0 && Index==0))
        {
            // Independent deck per role. Each pair of arrival slots advances
            // by one in a seeded direction. A patrol gets all four specialists.
            FRandomStream Deck(int32(uint32(Run.Layout())^((F.Type+1u)*0x9701fa27u)));
            const int32 Offset=Deck.RandRange(0,3),Step=Deck.RandRange(0,1)?3:1;
            const int32 Pair=Escort?Slot-2:(Slot-int32(Run.Boss()))/2;
            F.Breed=1+4*F.Type+((Offset+Step*Pair)&3);
        }
        // A native fighting alongside the specialists makes even basic
        // landings reveal the area's silhouette and local attack. Preserve
        // the authored leading pair, patrol contract and Hard support cap.
        if(!Boss && F.Family && !Escort && (Run.Leg==1 || Slot-int32(Run.Boss())>=2) &&
           (Slot-int32(Run.Boss()))%4==2) F.Breed=VMBeast::Native;
        const float Base=Boss?(F.Type==1?2250.f:1900.f):HP[F.Type]*VMBeast::Info(F.Breed).HP;
        F.MaxHP=F.HP=Base*VMPressure::HealthScale(Run,Allies,Boss)*(.94f+.024f*(F.Variant%6));
        if (F.Type==2) F.Shield=F.MaxShield=F.MaxHP*(Boss?.20f:.35f);
        F.Wait=Boss?1.32f:F.Type==2?1.12f:1.22f;
        return F;
    }


    // A healer commits to a visible, wounded ally during the tell. The
    // slot generation prevents a replacement summon inheriting the heal.
    static bool AidLine(const AVMState& State,const FVMFoe& Medic,const FVMFoe& Other)
    {
        if(&Other==&Medic || Other.Boss || Other.Breed==VMBeast::Lifebloom ||
           Other.HP<=0 || Other.HP>=Other.MaxHP || Other.Arrival<1) return false;
        const FVector A=Medic.Pos+FVector(0,0,Heights[Medic.Type]);
        const FVector B=Other.Pos+FVector(0,0,Heights[Other.Type]);
        return FVector::DistSquared(A,B)<=1150*1150 && State.Clear(A,B,2);
    }

    void MarkPatient(const AVMState& State,FVMFoe& Medic)
    {
        Medic.AidTarget=INDEX_NONE;
        float Lowest=1;
        for(int32 I=0;I<State.Foes.Num();++I)
        {
            const FVMFoe& Other=State.Foes[I];
            if(Other.HP>=Other.MaxHP*Lowest || !AidLine(State,Medic,Other)) continue;
            Lowest=Other.HP/Other.MaxHP;
            Medic.AidTarget=I;
            Medic.AidGeneration=Other.Reinforcement;
        }
    }

    void Mend(AVMState& State,FVMFoe& Medic)
    {
        const int32 Slot=Medic.AidTarget;
        Medic.AidTarget=INDEX_NONE;
        if(!State.Foes.IsValidIndex(Slot)) return;
        FVMFoe& Patient=State.Foes[Slot];
        if(Patient.Reinforcement!=Medic.AidGeneration || !AidLine(State,Medic,Patient)) return;
        Patient.HP=FMath::Min(Patient.MaxHP,Patient.HP+.18f*Patient.MaxHP);
        const FVector To=Patient.Pos+FVector(0,0,Heights[Patient.Type]);
        State.FX(Medic.Pos+FVector(0,0,Heights[Medic.Type]),To,Accent(Medic),0,-1);
        State.FX(To,To,Accent(Medic),74,-1);
    }

    bool Shoots(int32 Pattern)
    {
        return Pattern==Dart || Pattern==Volley || Pattern==Star || Pattern==Lance || Pattern==Scatter ||
            Pattern==Sting || Pattern==Furnace || Pattern==Garden || Pattern==Pollinate ||
            Pattern==Moonfall || Pattern==IceFan || Pattern==Caldera;
    }

    // Start each planet with a single visible arrival. Subsequent packs
    // overlap, with a short opening to reposition between groups.
    float SpawnDelay(const FVMRun& Run,int32 Spawned,int32 Allies)
    {
        if (Run.Leg==1 && Spawned==1) return 1.30f;
        if (Run.Boss() && Spawned==1) return 1.46f;
        if (Run.Cache() && !Run.VisitVersion) return .85f;
        if(Run.ShortVisit())
        {
            // Different breathing room between packs even during the boss.
            // The attack telegraph itself still has the full reaction window.
            struct FWave { int32 Group; float Spacing, RestTime; };
            constexpr FWave Waves[]={{3,.76f,1.64f},{4,.56f,1.12f},{5,.36f,.68f}};
            const auto& Wave=Waves[VMPressure::Difficulty(Run)];
            return FMath::Max(.31f,(Spawned%Wave.Group?Wave.Spacing:Wave.RestTime)/VMPressure::Pace(Run,Allies));
        }
        const bool Hard=VMPressure::Hard(Run);
        const bool Assault=Hard || Run.Boss();
        const bool Easy=VMPressure::Difficulty(Run)==0;
        const int32 Pack=Assault?5:Easy?3:4;
        const float Gap=Hard && Run.VisitVersion?.38f:Assault?.46f:Easy?.68f:.56f;
        const float Pause=Hard && Run.VisitVersion?.74f:Assault?.96f:Easy?1.52f:1.24f;
        return FMath::Max(.22f,(Spawned%Pack==0?Pause:Gap)/VMPressure::Pace(Run,Allies));
    }

    // Aim once when the tell appears. The marked point will stay fixed,
    // so reversing a strafe or taking cover still beats a predicted shot.
    FVector LeadShot(const AVMState& State,FVector Muzzle,FVector Feet,FVector Velocity)
    {
        Velocity.Z=0;
        const FVector Ahead=Feet+(.95*Velocity).GetClampedToMaxSize(540.);
        if (!Walkable(State.Level,Feet,Ahead,34)) return Feet;
        const FVector Spot=Ground(State.Level,Ahead);
        return State.Clear(Muzzle,Spot+FVector(0,0,14),2)?Spot:Feet;
    }

    int32 Choose(const FVMFoe& F,float Distance,bool ChargingLane)
    {
        const int32 Skin=F.Variant%6;
        const int32 Principal=F.Type==0 ? Bite : F.Type==1 ? Slam : Dart;
        if(const auto* Clan=VMFamily::Find(F.Family))
        {
            // Each destination teaches a move through an ordinary local
            // combatant. Leaders lead with it, then chain their own attacks.
            const int32 Talent=Clan->Talent;
            if(F.Boss)
            {
                const auto& Leader=Clan->Leaders[VMFamily::Second(*Clan,F.Type)?1:0];
                const int32 Turn=F.Sequence%3;
                if(Turn==0) return Talent;
                const int32 Move=Turn==1?Leader.Follow:F.Phase()?Leader.Enraged:Principal;
                const bool Charge=Move==Rush || Move==Leap || Move==Stampede || Move==WingCut;
                // Never let a chosen charge or a short finisher pin a boss
                // behind cover. Leave a gap for a melee leader to pursue.
                if(Charge && !ChargingLane) return Distance>970?Trail:Quake;
                if(Move>=Scissor && Distance>=Reach[Move-Scissor]) return F.Type==2?Volley:Trail;
                return Move;
            }
            if(F.Type==Clan->Bearer && F.Breed!=VMBeast::Lifebloom &&
               F.Sequence%4==1 && Distance<Reach[Talent-Scissor]) return Talent;
        }
        if(!F.Boss && F.Breed && F.Breed<VMBeast::Count)
        {
            // A stinger or mortar closes in after a volley. Other specialists
            // weave a basic blow between signatures when already in reach.
            const int32 Skill=Scissor+F.Breed-1;
            if((Skill==WingCut || Skill==Stampede) && !ChargingLane) return Principal;
            if(F.Sequence%2 && ((F.Type!=2 && Distance<F.Range()*.96f) ||
                Skill==Sting || Skill==Furnace || Skill==Pollinate || Skill==Garden)) return Principal;
            return Skill;
        }
        if (F.Boss)
        {
            const int32 Special=Signature[F.Type+3*(F.Variant%4)];
            // Melee bosses can open a phase by breaking a distant
            // firing position before the player burns through their HP.
            if (F.Sequence==0 && F.Type!=2 && Distance>1440 && Special!=Gravity)
                return F.Phase()==2 ? Star : Trail;
            if (F.Sequence%3==0 && (ChargingLane || (Special!=Rush && Special!=Leap))) return Special;
            if (F.Phase()>0 && F.Sequence%3==2)
                return F.Type==2 ? Star : F.Type==1 ? Quake : ChargingLane ? Leap : Trail;
            if (F.Phase()==2 && Distance>800) return F.Type==2 ? Scatter : Trail;
        }
        if (F.Type==0 && Distance>245 && ChargingLane && (Skin==1 || Skin==4 || F.Boss))
            return Leap;
        if (F.Type==1 && Distance>320)
        {
            if (Skin==2 || Skin==3) return Quake;
            if (ChargingLane && (Skin==0 || Skin==5 || F.Boss)) return Rush;
        }
        if (F.Type==2 && F.Sequence%2==0)
            return Skin==0 || Skin==4 ? Volley : Skin==3 ? Lance : Skin==5 ? Scatter : Dart;
        return Principal;
    }

    FVector LaunchPoint(const FVMFoe& F)
    {
        const FVector Along=(F.Target-F.Source).GetSafeNormal2D();
        return F.Source+(FVector(0,0,Heights[F.Type])+Along*36)*F.Size();
    }
    FVector Orb(const FVMFoe& F,const FVMStrike& Shot,float Progress)
    {
        const float U=FMath::Clamp((Progress-LaunchTime)/(Shot.At-LaunchTime),0.f,1.f);
        const float Loft=F.Pattern==Lance || F.Pattern==Sting?0:F.Pattern==Star || F.Pattern==Furnace ||
            F.Pattern==Garden || F.Pattern==Caldera ? 260 : F.Pattern==Moonfall ? 180 : 69;
        return FMath::Lerp(LaunchPoint(F),Shot.B+FVector(0,0,14),U)+FVector(0,0,4*Loft*U*(1-U));
    }

    bool GroundCue(const FVMFoe& F)
    {
        // Save the ground for attacks whose shape matters to the dodge.
        // Everyday attacks use animation, visible bolts and the HUD arc.
        switch(F.Pattern)
        {
        case Briars: case SunLanes: case RailCross: case RuneSeal:
        case RiftTide: case TarWave: case StormFork: return true;
        case Drill: case Undertow: case Erupt: case Stitch: return F.Boss;
        case Rail: case Stampede: return true;
        case Quake: case Trail: case Star: case Gravity: case Leap: case Rush: return F.Boss;
        default: return false;
        }
    }

    bool Threatens(const AVMState& State,const FVMFoe& F,const FVMStrike& Zone,FVector Player,float* Until)
    {
        const bool Projectile=Shoots(F.Pattern);
        // Guests use the server rate. A frozen or pre-launch bolt cannot
        // enter its late window just because the reticle crosses its path.
        const bool Moving=F.AttackRate>0 && (!Projectile || F.Attack>=LaunchTime);
        if(Until) *Until=Moving?(Zone.At-F.Attack)/F.AttackRate:FLT_MAX;
        if(Projectile)
        {
            // A bolt can be intercepted before its marked landing point.
            // Sample the actual arc above the nearest point in plan view.
            const float Start=FMath::Max(LaunchTime,F.Attack);
            const FVector Current=Orb(F,Zone,Start);
            const FVector Path=Zone.B-Current;
            const double U=FMath::Clamp(FVector::DotProduct(Player-Current,FVector(Path.X,Path.Y,0))/
                                        FMath::Max(1.,Path.SizeSquared2D()),0.,1.);
            const FVector At=Orb(F,Zone,FMath::Lerp(Start,Zone.At,float(U)));
            if(FVector::DistSquared2D(Player,At)<42*42 && FMath::Abs(Player.Z-At.Z)<89 &&
               State.Clear(Current,Player))
            {
                if(Until && Moving) *Until*=float(U);
                return true;
            }
            const FVector Impact=Zone.B+FVector(0,0,14);
            const double Height=Player.Z-Impact.Z;
            return FVector::DistSquared2D(Player,Impact)<=Zone.Radius*Zone.Radius &&
                   Height>=-120 && Height<=190+45*(F.Size()-1) && State.Clear(Impact,Player);
        }
        if(FVector::DistSquared2D(Player,Zone.Closest(Player))>Zone.Radius*Zone.Radius) return false;
        const double Height=Player.Z-(F.Vaulting() || F.Perch!=INDEX_NONE?Zone.B.Z:State.Level.Floor(Player));
        if(Height< -120 || Height>190+45*(F.Size()-1)) return false;
        if(F.Pattern==Bite && FVector::Dist2D(Player,F.Pos)>F.Range()*1.35f) return false;
        return State.Clear(F.Pos+FVector(0,0,Heights[F.Type]*F.Size()),Player);
    }

    // Each portal is built in its summon's local dimensions and frozen
    // in world space. A separate iris opens and collapses at every arrival.
    UProceduralMeshComponent* MakeGate(USceneComponent* Scene,const FVMFoe& F)
    {
        FVMesh M;
        const uint32 C=0xff000000u|(F.Boss && !F.Family ? 0xFF3F1C : Accent(F));
        auto Arc=[](float A,float GateSize)
        {
            return FVector(0,FMath::Cos(A),FMath::Sin(A))*GateSize;
        };
        for(int32 I=0; I<40; ++I)
        {
            const float A=UE_TWO_PI*I/40;
            const float B=UE_TWO_PI*(I+1)/40;
            const FVector P=Arc(A,1),Q=Arc(B,1);
            M.Tube(P,Q,.051f,.051f,0x2C193F,5);
            M.Tube(P*.948,Q*.948,.025f,.025f,C,5);
            M.Tri(FVector(-.20,0,0),P*.93,Q*.93,0x1B102B);
            M.Tri(FVector(-.20,0,0),Q*.93,P*.93,0x1B102B);
            if(I%4!=0) M.Tube(P*1.07,Q*1.07,.014f,.014f,C,5);
            if(I%5==0)
            {
                M.Tube(P*.85,P*1.13,.041f,.055f,0x49345B,5);
                M.Tube(P*1.1,P*1.19,.036f,.003f,C,4);
            }
            if(I%2==0) M.Tube(P*.93,Arc(B,.68f)+FVector(-.05,0,0),.017f,.001f,C,4);
        }
        UProceduralMeshComponent* Gate=M.Attach(Scene,false);
        Gate->SetAbsolute(true,true,true);
        const FRotator Facing(0,F.Yaw,0);
        const float Lift=F.Type==0?62.f:F.Type==1?115.f:112.f;
        Gate->SetWorldLocationAndRotation(F.Pos+Facing.RotateVector(FVector(-63,0,Lift)*F.Size()),Facing);
        return Gate;
    }

    void RenderAttacks(FVMPuppet& Puppet,const FVMFoe& F,const FVMLevel& Level)
    {
        USceneComponent* Scene=Puppet.Actor->GetRootComponent();
        if(F.Arrival<1)
        {
            if(!Puppet.Gate.IsValid()) Puppet.Gate=MakeGate(Scene,F);
            const float Grow=.025f+.975f*FMath::SmoothStep(0.f,.21f,F.Arrival)*(1-FMath::SmoothStep(.58f,1.f,F.Arrival));
            const float W=F.Type==0?78.f:F.Type==1?111.f:98.f;
            const float H=F.Type==0?62.f:F.Type==1?115.f:112.f;
            Puppet.Gate->SetWorldScale3D(FVector(W*Grow,W*Grow,H*FMath::Sqrt(Grow))*F.Size());
        }
        else if(Puppet.Gate.IsValid())
        {
            Puppet.Gate->DestroyComponent();
            Puppet.Gate.Reset();
        }
        FVMStrikes Shots;
        if (F.Attack>=LaunchTime && Shoots(F.Pattern)) Shots=F.Strikes(&Level);
        for (int32 I=0; I<5; ++I)
        {
            auto& OrbMesh=Puppet.Orbs[I];
            if (Shots.IsValidIndex(I) && F.Attack<Shots[I].At && !(F.Spent & (1<<I)))
            {
                if (!OrbMesh.IsValid())
                {
                    FVMesh M;
                    const uint32 Tint=F.Boss && !F.Family ? 0xFFFF3D24 : (0xFF000000u|Accent(F));
                    M.Oval(FVector::ZeroVector,FVector(16,11,11),Tint);
                    M.Oval(FVector(9,0,0),FVector(10,9,9),0xFFFFF6BD);
                    for (int32 J=0; J<4; ++J)
                    {
                        const FVector Offset=FVector(0,10,0).RotateAngleAxis(J*90,FVector::ForwardVector);
                        M.Tube(Offset,FVector(-60-J*6,0,0)+Offset*.5,4,.1f,Tint,6);
                    }
                    OrbMesh=M.Attach(Scene,false);
                    OrbMesh->SetAbsolute(true,true,true);
                }
                OrbMesh->SetVisibility(true);
                const FVector Here=Orb(F,Shots[I],F.Attack);
                const FRotator Look=(Here-Orb(F,Shots[I],F.Attack-.005f)).Rotation();
                OrbMesh->SetWorldTransform(FTransform(Look,Here,FVector(F.Size())));
            }
            else if (OrbMesh.IsValid() && OrbMesh->IsVisible()) OrbMesh->SetVisibility(false);
        }
    }
}

FString FVMFoe::Name(int32 World) const
{
    if(const auto* Clan=VMFamily::Find(Family))
    {
        if(Boss) return Clan->Leaders[VMFamily::Second(*Clan,Type)?1:0].Name;
        if(Breed) return FString::Printf(TEXT("%s %s"),Clan->Prefix,VMBeast::Info(Breed).Name);
        return Clan->Names[FMath::Clamp(Type,0,2)];
    }
    if (Boss) return VM::Bosses[Type+3*(Variant%4)];
    if (Breed) return VMBeast::Info(Breed).Name;
    static const TCHAR* Region[][6]={
        {TEXT("Tunnel"),TEXT("Mire"),TEXT("Briar"),TEXT("Root"),TEXT("Canebrake"),TEXT("Fen")},
        {TEXT("Crater"),TEXT("Eclipse"),TEXT("Lunar"),TEXT("Basalt"),TEXT("Crescent"),TEXT("Dust")},
        {TEXT("Sirocco"),TEXT("Cinder"),TEXT("Duneplate"),TEXT("Rust"),TEXT("Ash"),TEXT("Mesa")},
        {TEXT("Rimeglass"),TEXT("Glacier"),TEXT("Brine"),TEXT("Shiver"),TEXT("Whiteout"),TEXT("Floe")},
        {TEXT("Orbit"),TEXT("Ion"),TEXT("Cobalt"),TEXT("Alloy"),TEXT("Debris"),TEXT("Solar")},
        {TEXT("Null"),TEXT("Eclipse"),TEXT("Rift"),TEXT("Void"),TEXT("Dusk"),TEXT("Chasm")}
    };
    static const TCHAR* Form[][3]={
        {TEXT("Skitter"),TEXT("Prowler"),TEXT("Scourge")},
        {TEXT("Bulwark"),TEXT("Breaker"),TEXT("Warden")},
        {TEXT("Caster"),TEXT("Harrier"),TEXT("Lens")}
    };
    return FString::Printf(TEXT("%s %s"),Region[FMath::Clamp(World,0,5)][Variant%6],Form[Type][Variant/6]);
}

const TCHAR* FVMFoe::SkillName() const
{
    return VMNav::MoveNames[Pattern];
}

FVMStrikes FVMFoe::Strikes(const FVMLevel* Level) const
{
    using namespace VMNav;
    FVMStrikes Out;
    const FVector Along=(Target-Source).GetSafeNormal2D(UE_SMALL_NUMBER,FVector::ForwardVector);
    const FVector Across(-Along.Y,Along.X,0);
    auto Disk=[&](FVector P,float R,float When=.75f){Out.Add(FVMStrike{P,P,R,When});};
    // All geometry is derived from the replicated commitment. It must not
    // change halfway through a strike if a boss crosses an HP threshold.
    const auto* Clan=VMFamily::Find(Family);
    const bool Second=Boss && Clan && VMFamily::Second(*Clan,Type);
    auto Beam=[&](FVector A,FVector B,float Width,float When)
    {
        Out.Add(FVMStrike{A,B,Width,When});
    };
    switch (Pattern)
    {
        case Briars:
            // The middle thorn erupts last. Rush toward the attacker,
            // through the open side of the hedge.
            for(int S:{-1,1})
                Disk(Target+Across*(S*265),118,.55f);
            Disk(Target,132,.78f);
            if(Second) for(int S:{-1,1})
                Disk(Target+Along*272+Across*(S*138),131,.91f);
            break;
        case Moonfall:
            for(int S:{-1,1})
                Disk(Target+Across*(S*240)+Along*98,117,Second?.79f:.55f);
            Disk(Target,132,Second?.58f:.82f);
            if(Second) for(int S:{-1,1})
                Disk(Target+Across*(S*408)+Along*284,105,.92f);
            break;
        case SunLanes:
            // The central track burns, then the flanking tracks. There is
            // space for a standing player between adjacent lanes.
            for(int I=-1;I<=1;++I)
            {
                const FVector At=Target+Across*(I*342);
                Beam(At-Along*483,At+Along*429,76.f,((I==0)!=Second)?.60f:.85f);
            }
            break;
        case IceFan:
            Disk(Target,119,.57f);
            for(int S:{-1,1})
            {
                Disk(Target+Along*245+Across*(196*S),121,.73f);
                if(Second) Disk(Target+Along*476+Across*(405*S),119,.90f);
            }
            break;
        case RailCross:
            for(int S:{-1,1})
            {
                const FVector D=Along*493+Across*(S*371);
                Beam(Target-D,Target+D,57,S<0?.56f:.75f);
            }
            if(Second) Beam(Target-Along*625,Target+Along*625,72,.93f);
            break;
        case RuneSeal:
            for(int S:{-1,1})
            {
                Disk(Target+Along*(S*328),143,Second?.72f:.52f);
                Disk(Target+Across*(S*328),143,Second?.52f:.72f);
            }
            Disk(Target,152,.92f);
            break;
        case RiftTide:
            Disk(Target,196,.81f);
            for(int S:{-1,1}) Disk(Target+(Second?Along:Across)*(365*S),136,.65f);
            break;
        case Caldera:
            Disk(Target,159,.57f);
            for(int I=0;I<4;++I)
                Disk(Target+Along.RotateAngleAxis((Second?45:0)+90*I,FVector::UpVector)*289,132,.68f+I*.076f);
            break;
        case TarWave:
            for(int I=-1;I<=1;++I)
            {
                const FVector Start=Target+Along*(I*288);
                const FVector Span=Across*(Second?372:259);
                Beam(Start-Span,Start+Span,96,.71f+.19f*I);
            }
            break;
        case StormFork:
            Beam(Target-Along*430,Target,81,.59f);
            for(int S:{-1,1})
            {
                const FVector Branch=Target+Along*360+Across*(236*S);
                Beam(Target,Branch,62,.75f);
                if(Second) Beam(Branch,Branch+Across*(S*358),68,.91f);
            }
            break;
        case Scissor:
            for(int S:{-1,1})
                Out.Add(FVMStrike{Source+Across*(115*S),Target-Across*(117*S)+Along*78,70.f,S<0?.63f:.84f});
            break;
        case Erupt:
            Disk(Source,207,.61f);
            for(int I=0;I<4;++I) Disk(Source+Along.RotateAngleAxis(90*I,FVector::UpVector)*312,137,.89f);
            break;
        case Sting:
            Disk(Target,113,.56f);
            Disk(Target+Along*185,105,.85f);
            break;
        case WingCut:
            Out.Add(FVMStrike{Target-Across*247,Target+Across*247,97,.75f});
            break;
        case Drill:
            for(int I=0;I<4;++I) Disk(Source+Along*(180+258*I),156,.50f+.13f*I);
            break;
        case Undertow:
            Disk(Target,202,.75f);
            break;
        case Stampede:
            Out.Add(FVMStrike{Source,Target,108,.71f});
            for(int S:{-1,1}) Disk(Target+Across*(270*S),129,.92f);
            break;
        case Furnace:
            for(int I=0;I<3;++I) Disk(Target+Along*((I-1)*305),146,.54f+.18f*I);
            break;
        case Rail:
            Out.Add(FVMStrike{Source,Target,66,.78f});
            break;
        case Garden:
            Disk(Target,117,.55f);
            for(int I=0;I<3;++I) Disk(Target+Along.RotateAngleAxis(120*I,FVector::UpVector)*286,132,.85f);
            break;
        case Stitch:
            for(int S:{-1,1})
            {
                const FVector Diagonal=(Along+Across*S)*312;
                Out.Add(FVMStrike{Target-Diagonal,Target+Diagonal,67,S<0?.61f:.86f});
            }
            break;
        case Pollinate: Disk(Target,125,.75f); break;
        case Rush: Out.Add(FVMStrike{Source,Target,86*Size(),.70f}); break;
        case Leap: Disk(Target,136*Size()); break;
        case Vault: Disk(Target,(Type==0?135:166)*Size()); break;
        case Gravity: Disk(Target,265); break;
        case Volley:
            Disk(Target,135,.71f);
            for(int S : {-1,1}) Disk(Target+Across*(235*S),125,.84f);
            break;
        case Lance: Disk(Target,106,.65f); break;
        case Scatter:
            Disk(Target,145,.63f);
            for(int S : {-1,1}) Disk(Target+Along*(214*S),132,.83f);
            break;
        case Star:
            Disk(Target,155,.63f);
            for(int I=0;I<4;++I) Disk(Target+Across.RotateAngleAxis(I*90,FVector::UpVector)*312,148,.86f);
            break;
        case Trail:
            for(int I=0;I<5;++I) Disk(FMath::Lerp(FVector(Source),FVector(Target),.20*(I+1)),157,.49f+.10f*I);
            break;
        case Quake:
            for(int I=-1;I<=1;++I)
                Out.Add(FVMStrike{Source,Source+Along.RotateAngleAxis(I*26,FVector::UpVector)*980,75.f*Size(),.75f});
            break;
        default: Disk(Target,Radius[Type]*Size()); break;
    }
    // A boss landing throws two delayed side blasts. Include both in the
    // original warning, even if the boss loses a phase during the charge.
    if (Boss && (Pattern==Leap || Pattern==Rush) && !Across.IsNearlyZero())
        for (int Side:{-1,1}) Disk(Target+Across*(355*Side),127,.92f);
    // Secondary targets in a volley or a three-way quake can land on
    // different elevations. The HUD and the server use these same points.
    if (Level && Perch==INDEX_NONE && !Vaulting())
    {
        for (FVMStrike& Zone : Out)
        {
            Zone.A.Z=Level->Floor(Zone.A);
            Zone.B.Z=Level->Floor(Zone.B);
        }
    }
    return Out;
}

bool AVMState::Clear(FVector A,FVector B,float Margin) const
{
    const FVector Delta=B-A;
    if (VMNav::HitBoxes<3>(Level.Solids,A,Delta,1,Margin)<1.-1.e-6) return false;
    const double Distance=Delta.Size();
    return Distance<=.01 || Level.GroundTrace(A,Delta/Distance,Distance)>=Distance-.01;
}

float AVMState::Trace(FVector A,FVector D,float Range,FVector* OutNormal) const
{
    D=D.GetSafeNormal();
    if (OutNormal) *OutNormal=FVector::ZeroVector;
    if (Range<=0 || D.IsNearlyZero()) return Range;
    const double Wall=VMNav::HitBoxes<3>(Level.Solids,A,D,Range,0,OutNormal);
    return float(Level.GroundTrace(A,D,Wall,OutNormal));
}

FVector AVMState::Waypoint(FVector From,FVector End,float Clearance) const
{
    // Floor cells sit between obstacles enlarged for shoulder clearance.
    // Stamp rectangles directly instead of tracing once per cell. This
    // runs only when occluded, at a staggered rate per creature.
    const float Sweep=Clearance-.5f;
    if (VMNav::Walkable(Level,From,End,Sweep)) return VMNav::Ground(Level,End);
    constexpr double Cell=70;
    const double Margin=Clearance+4.;
    const FVector Extent=Level.Bounds.GetSize();
    const int32 W=FMath::CeilToInt(Extent.X/Cell), H=FMath::CeilToInt(Extent.Y/Cell);
    if (W<1 || H<1) return End;
    const FVector Origin=Level.Bounds.Min+FVector(Cell*.5,Cell*.5,0);
    constexpr int32 Unseen=-1, Wall=-2;
    TArray<int32> Prev, Queue;
    Prev.Init(Unseen,W*H);
    Queue.Reserve(W*H);
    for (const FBox& B : Level.Solids)
    {
        const int32 X0=FMath::Max(0,FMath::CeilToInt((B.Min.X-Margin-Origin.X)/Cell));
        const int32 Y0=FMath::Max(0,FMath::CeilToInt((B.Min.Y-Margin-Origin.Y)/Cell));
        const int32 X1=FMath::Min(W-1,FMath::FloorToInt((B.Max.X+Margin-Origin.X)/Cell));
        const int32 Y1=FMath::Min(H-1,FMath::FloorToInt((B.Max.Y+Margin-Origin.Y)/Cell));
        for (int32 Y=Y0; Y<=Y1; ++Y)
            for (int32 X=X0; X<=X1; ++X) Prev[Y*W+X]=Wall;
    }
    auto Point=[&](int32 I){return Origin+FVector((I%W)*Cell,(I/W)*Cell,0);};
    int32 Start=INDEX_NONE;
    double Nearest=DBL_MAX;
    for (int32 I=0; I<W*H; ++I)
    {
        if (Prev[I]==Wall) continue;
        const double Error=FVector::DistSquared2D(Point(I),From);
        if (Error<Nearest) { Start=I; Nearest=Error; }
    }
    if (Start==INDEX_NONE) return From;
    Prev[Start]=Start;
    Queue.Add(Start);
    int32 Goal=Start;
    Nearest=DBL_MAX;
    for (int32 Head=0; Head<Queue.Num(); ++Head)
    {
        const int32 At=Queue[Head];
        const double Error=FVector::DistSquared2D(Point(At),End);
        if (Error<Nearest) { Goal=At; Nearest=Error; }
        if (Error<=Cell*Cell*.5) break;
        auto Push=[&](int32 I)
        {
            if (Prev[I]==Unseen) { Prev[I]=At; Queue.Add(I); }
        };
        if (At%W>0) Push(At-1);
        if (At%W<W-1) Push(At+1);
        if (At>=W) Push(At-W);
        if (At<W*(H-1)) Push(At+W);
    }
    // Pull the path taut at the current body's clearance. Reattach the
    // waypoint to the slope once, outside the grid search.
    for (int32 I=Goal; I!=Start; I=Prev[I])
        if (VMNav::Walkable(Level,From,Point(I),Sweep))
            return VMNav::Ground(Level,Point(I));
    return VMNav::Ground(Level,Point(Start));
}

void AVMState::SpawnFoe(bool Boss)
{
    if (Pending<=0 || Level.Spawns.IsEmpty()) return;
    const TArray<AVMPilot*> Party=Team();
    FRandomStream Roll;
    FVMFoe F=VMNav::MakeFoe(Run,SpawnIndex,FMath::Max(0,Party.Num()-1),Boss,Roll,VMObjective::Tour(this));

    if(Boss && VMRupture::Practice(*this))
    {
        // Give a starting gun time to learn both patterns at any depth.
        F.HP=F.MaxHP=5000;
        if(F.Shield>0) F.Shield=F.MaxShield=750;
    }
    const auto Pads=Run.Destination()==0 && Run.Hold() && Run.Charge<1?
        VMObjective::Nodes(this):TArray<VMObjective::FNode>();
    const auto* Pad=Pads.FindByPredicate([](const auto& N){return N.Active;});
    float Best=-FLT_MAX;
    int32 BestPriority=-1;
    FVector Facing=Level.Start;
    double Front=Level.Start.X;
    for(auto* Pilot:Party) if(Pilot->Kit.HP>0) Front=FMath::Max(Front,Pilot->GetActorLocation().X);
    for (int32 I=0; I<Level.Spawns.Num(); ++I)
    {
        if (Boss && I!=0) continue;
        if (I==0 && SpawnIndex!=0) continue;
        if (Level.SpawnMasks.IsValidIndex(I) && !(Level.SpawnMasks[I] & (1<<F.Type))) continue;
        const FVector P=Level.Spawns[I];
        float Distance=FLT_MAX;
        FVector Target=Level.Start;
        for (AVMPilot* Pilot : Party)
        {
            if (Pilot->Kit.HP<=0) continue;
            const float Dist=float(FVector::Dist2D(P,Pilot->GetActorLocation()));
            if (Dist<Distance) { Distance=Dist; Target=Pilot->GetActorLocation(); }
        }
        // A clear portal at least 9.8m from the whole party always beats
        // a close one. Keep a fallback in case the squad has split up.
        const float Jitter=Roll.FRandRange(0,460);
        const bool Safe=Distance>=980;
        if (BestPriority>0 && !Safe) continue;
        float SpawnScore=Jitter-FMath::Abs(Distance-(F.Type==2?1780.f:1260.f))*.62f;
        // Locate each new patrol ahead of the leading player. Preserve
        // flanking lanes and cover safety if the party splits or retreats.
        if(!Run.Hold() && !Boss)
        {
            SpawnScore-=.42f*float(FMath::Abs(P.X-(Front+1250)));
            if(P.X<Front-220) SpawnScore-=1250;
        }
        if (!Safe) SpawnScore-=(980-Distance)*9;
        // A caster needs a shot down to the warning marker, not just
        // a glimpse of the target over a ridge or out of a tunnel.
        const FVector Muzzle=P+FVector(0,0,VMNav::Heights[F.Type]*F.Size());
        if (F.Type==2 && Distance<F.Range()*.96f && Clear(Muzzle,Target,2) &&
            Clear(Muzzle,VMNav::Ground(Level,Target)+FVector(0,0,14),2)) SpawnScore+=1420;
        else if (Clear(Muzzle,Target)) SpawnScore+=230;
        if (SpawnIndex==0 && I==0) SpawnScore+=1700;
        // Score lanes from the pilot's perspective. A second portal in
        // the same firing lane is an easy piercing shot through the pack.
        const FVector Lane=(P-Target).GetSafeNormal2D();
        double Overlap=.5;
        bool Crowded=false;
        for (const FVMFoe& Other : Foes)
        {
            if (Other.HP<=0) continue;
            if (FVector::DistSquared2D(Other.Pos,P)<420*420) { SpawnScore-=2600; Crowded=true; }
            Overlap=FMath::Max(Overlap,Lane|(Other.Pos-Target).GetSafeNormal2D());
        }
        SpawnScore-=float(Overlap-.5)*((Run.ShortVisit()?Run.Danger():Run.Route)==0?880.f:1560.f);
        // Let foes approach a live Earth pad on foot if there is a safe
        // open portal outside it. Never trade away squad clearance or skip
        // a spawn when all eligible portals are occupied or inside the ring.
        int32 Priority=Safe?1:0;
        if(Safe && Pad && !Crowded && FVector::Dist2D(P,Pad->Pos)>Pad->Radius+VMNav::Avoid[F.Type]*F.Size())
            ++Priority;
        if(Priority>BestPriority || (Priority==BestPriority && SpawnScore>Best))
        {
            BestPriority=Priority;
            Best=SpawnScore;
            F.Pos=P;
            Facing=Target;
        }
    }
    VMCrown::Equip(Run,F,SpawnIndex);
    F.Yaw=float((Facing-F.Pos).Rotation().Yaw);
    if(SpawnIndex>=OpeningBudget && Run.Hold())
    {
        // Endless objective pressure has a finite allocation. The identifier
        // makes reuse safe even when a client misses the death replication.
        F.Reinforcement=1+SpawnIndex-OpeningBudget;
        const int32 Slot=Foes.IndexOfByPredicate([](const FVMFoe& Old){return Old.HP<=0;});
        if(Slot!=INDEX_NONE) Foes[Slot]=F;
        else Foes.Add(F);
    }
    else Foes.Add(F);
    ++SpawnIndex;
    --Pending;
#if !UE_BUILD_SHIPPING
    if (Test && !Pending && !F.Reinforcement)
    {
        int32 Casters=0;
        float Health=0;
        for (const FVMFoe& Enemy:Foes)
        {
            Casters+=int32(Enemy.Type==2);
            Health+=Enemy.MaxHP;
        }
        UE_LOG(LogTemp,Display,TEXT("VM ROLES world=%d leg=%d route=%d total=%d casters=%d hp=%.0f"),
            Run.World,Run.Leg,Run.Route,Foes.Num(),Casters,Health);
    }
#endif
    FX(F.Pos,F.Pos+FVector(0,0,42),VMNav::Accent(F),73*F.Size(),Boss?VMFieldAudio::Roar:-1);
}

void AVMState::Simulate(float Dt)
{
    using namespace VMNav;
    const TArray<AVMPilot*> Party=Team();
    const int32 Allies=FMath::Max(0,Party.Num()-1);
    const bool Hard=VMPressure::Hard(Run);
    const bool Aggressive=Hard && Run.VisitVersion;
    const bool Reinforce=Run.Hold() && Run.Charge<1 && Pending==0 && SpawnIndex>0;
    if (Reinforce || (Pending>0 && SpawnIndex<VMEncounter::Released(OpeningBudget,Run.WaveBand)))
    {
        const int32 Active=Run.Remaining-Pending;
        const int32 Cap=VMPressure::ActiveLimit(Run,Allies);
        WaveClock-=Dt;
        if (!Active && SpawnIndex>0 && !Reinforce) WaveClock=FMath::Min(WaveClock,.37f);
        if (WaveClock<=0 && Active<Cap)
        {
            const bool Leader=SpawnIndex==0 && Run.Boss();
            if(Reinforce){++Pending;++Run.Remaining;}
            SpawnFoe(Leader);
            WaveClock=Run.Hold() && Pending==0?
                FMath::Max(.94f,2.55f-.35f*VMPressure::Difficulty(Run)-.10f*Run.World-.14f*Allies):
                SpawnDelay(Run,SpawnIndex,Allies);
        }
    }
    else if(Pending>0) WaveClock=FMath::Max(0.f,WaveClock-Dt);

    for (int32 Index=0;Index<Foes.Num();++Index)
    {
        FVMFoe& F=Foes[Index];
        if (F.HP<=0) continue;
        const int32 T=F.Type;
        const auto& Species=VMBeast::Info(F.Breed);
        const float Scale=F.Size();
        const float Clearance=FMath::Min(70.f,Avoid[T]*Scale);
        if(!F.Vaulting() && F.Perch==INDEX_NONE) F.Pos=Project(F.Pos,Level,Clearance);
        F.JumpRetry=FMath::Max(0.f,F.JumpRetry-Dt);
        F.Wait=FMath::Max(0.f,F.Wait-Dt);
        F.Arrival=FMath::Min(1.f,F.Arrival+Dt/1.12f);
        if(F.Vaulting() || F.Perch!=INDEX_NONE) F.RecoilTravel=FVector::ZeroVector;
        else if(!F.RecoilTravel.IsNearlyZero(2.))
        {
            const FVector Push=F.RecoilTravel*(1.-FMath::Exp(-12.*Dt));
            if(Walkable(Level,F.Pos,F.Pos+Push,Clearance))
            {
                F.Pos=Advance(Level,F.Pos,Push,Clearance);
                F.RecoilTravel-=Push;
            }
            else F.RecoilTravel=FVector::ZeroVector;
            F.PathTime=0;
        }
        F.ControlLock=FMath::Max(0.f,F.ControlLock-Dt);
        if(F.RootTime>0 && F.Vaulting() && F.Attack<=.27f) F.Interrupt();
        F.RootTime=FMath::Max(0.f,F.RootTime-Dt);
        F.CrownHaste=FMath::Max(0.f,F.CrownHaste-Dt);
        // Once announced, a ground strike keeps its clock even if another
        // status effect freezes the caster. A break explicitly cancels it.
        const bool Special=F.Boss && (F.RupturePhase || F.BrokenTime>0);
        const bool Locked=Special && VMRupture::Tick(*this,F,Dt);
        if(F.HP<=0) continue;
        // Freezing movement does not pause poison or fire. Count every
        // interval crossed during a long frame, capped at status expiry.
        if(F.Burn>0 && Dt>0)
        {
            F.BurnTick-=FMath::Min(F.Burn,Dt);
            F.Burn=FMath::Max(0.f,F.Burn-Dt);
            const int32 Element=(F.ElementMarks&3)==1?VM::Heat:VM::Toxic;
            while(F.BurnTick<=UE_KINDA_SMALL_NUMBER && F.HP>0)
            {
                F.BurnTick+=.25f;
                DamageFoe(Index,F.BurnDamage,Element,F.Instigator.Get(),false,true);
            }
            if(F.Burn<=UE_KINDA_SMALL_NUMBER || F.HP<=0)
            {
                F.Burn=F.BurnTick=0;
                F.ElementMarks&=~3;
                F.Instigator.Reset();
            }
            if(F.HP<=0) continue;
        }
        F.AttackRate=0;
        if(F.Freeze>0)
        {
            if(F.CrownCast>0) VMCrown::Tick(*this,F,Dt);
            F.Freeze-=Dt;
            if(!F.Vaulting() || F.Attack<=.27f) continue;
            F.Spent|=1;
        }
        F.Slow=FMath::Max(0.f,F.Slow-Dt);
        if (F.Slow<=0) F.ElementMarks&=~12;
        F.Flinch=FMath::Max(0.f,F.Flinch-6*Dt);
        F.PathTime-=Dt;

        if(VMRange::Active(*this) && !(VMBlade::Practice(*this) && Index==0 && F.Attack>0)) continue;
        if(Locked) continue;
        if(F.Crown>=0)
        {
            VMCrown::Tick(*this,F,Dt);
            if(F.CrownCast>0){F.Speed=0;continue;}
        }
        AVMPilot* Victim=nullptr;
        float Distance=FLT_MAX;
        for (AVMPilot* P : Party)
        {
            if (P->Kit.HP<=0) continue;
            const float D=float(FVector::Dist2D(F.Pos,P->GetActorLocation()));
            if (D<Distance) { Distance=D; Victim=P; }
        }
        if (!Victim) break;
        const FVector Aim=Victim->GetActorLocation();
        FVector Feet=Ground(Level,Aim);
        int32 Support=INDEX_NONE;
        if(T!=2 && Victim->GetCharacterMovement()->IsMovingOnGround())
        {
            const FVector Foot=Aim-FVector(0,0,Victim->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
            if(Foot.Z>Feet.Z+24)
            {
                Support=VMMantle::Support(Level,Foot);
                if(Support!=INDEX_NONE) Feet.Z=Level.Solids[Support].Max.Z;
            }
        }
        const FVector Muzzle=F.Pos+FVector(0,0,Heights[T]*Scale);
        if(F.Arrival<.26f) continue;
        const int32 Phase=F.Phase();
        if (Phase>F.LastPhase)
        {
            F.LastPhase=Phase;
            F.Sequence=0;
            F.Wait=FMath::Min(F.Wait,.18f);
            WaveClock=FMath::Min(WaveClock,.32f);
            if(!F.Family) FX(Muzzle,Muzzle,0xFF401F,177,VMFieldAudio::Roar);
        }
        if(!Special && F.Boss && Phase>F.LastRupture && VMRupture::Tick(*this,F,Dt)) continue;
        const float Tempo=(F.CrownHaste>0?1.35f:1.f)*(1+.12f*Phase)*(F.Slow>0?.62f:1.f)*(Aggressive?1.16f:1.f);
        const bool Visible=Clear(Muzzle,Aim,2);
        const bool CanStrike=Visible && (T!=2 || Clear(Muzzle,Feet+FVector(0,0,14),2));
        const int32 Tint=Phase==2 ? 0xFF2444 : Accent(F);
        FVector Face=Feet-F.Pos;

        if(VMMantle::Plan(Level,F,Feet,Support,Clearance))
        {
            // Lock the landing when the warning appears. Jumping off or
            // dashing away during wind-up leaves the attacker committed.
            F.Pattern=Vault;
            F.AidTarget=INDEX_NONE;
            F.Attack=.001f;
            F.Duration=1.33f;
            F.Spent=0;
            FX(Muzzle,Muzzle,Tint,32*Scale,VMFieldAudio::Pounce);
        }
        if (F.Attack<=0 && F.Wait<=0 && F.Arrival>=1 && CanStrike && Support==F.Perch)
        {
            const bool Open=Walkable(Level,F.Pos,Feet,Clearance-.5f);
            int32 Move=F.Perch!=INDEX_NONE?(T==0?Bite:Slam):Choose(F,Distance,Open);
            // Hard pursuers close an exposed lane rather than chasing a
            // perpetual strafe. Crossfire and fan volleys force direction
            // changes. Preserve the boss's authored move and phase order.
            if(Aggressive && !F.Boss && F.Perch==INDEX_NONE && Move<Scissor)
            {
                if(T==0 && Open && Distance>245 && Distance<650) Move=Leap;
                if(T==1 && Open && Distance>320 && Distance<958 && Move==Slam) Move=Rush;
                if(Move==Dart && (Index+F.Sequence)%3!=0)
                    Move=(Index+F.Sequence)%2?Volley:Scatter;
            }
            float Limit=F.Range()*.96f;
            if(Move==Leap) Limit=F.Boss?1420:650;
            if(Move==Rush) Limit=F.Boss?1420:958;
            if(Move==Quake) Limit=958;
            if(Move==VMNav::Trail) Limit=F.Boss?2280:1210;
            if(Move==Gravity || Move==Star || (Move==Scatter && F.Boss)) Limit=1710*Scale;
            if(Move==Lance) Limit=2350;
            if(Move>=Scissor) Limit=Reach[Move-Scissor];
            if(Distance<Limit)
            {
                F.Target=Move==Slam?FVector(F.Pos):Feet;
                if (Shoots(Move) && Distance>800 && (Hard || F.Boss || (Index+F.Sequence)%2==0))
                    F.Target=LeadShot(*this,Muzzle,Feet,Victim->GetVelocity());
                if(Aggressive && !F.Boss && (Move==Leap || Move==Rush))
                {
                    const FVector Lead=LeadShot(*this,Muzzle,Feet,Victim->GetVelocity()*.50);
                    if(FVector::Dist2D(F.Pos,Lead)<=Limit && Walkable(Level,F.Pos,Lead,Clearance))
                        F.Target=Lead;
                }
                F.Source=F.Pos;
                F.Pattern=Move;
                F.AidTarget=INDEX_NONE;
                if(Move==Pollinate) MarkPatient(*this,F);
                F.Spent=0;
                F.Attack=.001f;
                F.Duration=(Move==Bite || Move==Slam) ? Cadence[T] : Move==Leap ? 1.06f : Move==Rush ? 1.15f : 1.34f;
                if(Move==WingCut || Move==Stampede) F.Duration=1.1f;
                if(Move==Drill || Move==Undertow) F.Duration=1.72f;
                if(Shoots(Move))
                {
                    // Reserve flight time even for the caster's fastest bolt.
                    const float SpeedFactor=Move==Lance ? 1.21f : 1.f;
                    F.Duration=FMath::Clamp(Distance/(1160.f*SpeedFactor),1.11f,2.32f);
                }
                ++F.Sequence;
                // The warning communicates the move, even for a boss using a
                // ranged attack outside its normal archetype.
                const bool Ranged=Shoots(Move) || Move==Rail || Move==Stitch;
                const bool Pouncing=Move==Leap || Move==Bite || Move==WingCut || Move==Scissor;
                FX(Muzzle,Muzzle,Tint,27*Scale,Ranged?VMFieldAudio::LockOn:
                    Pouncing?VMFieldAudio::Pounce:VMFieldAudio::Crush);
            }
        }

        if (F.Attack>0)
        {
            F.Speed=0;
            F.PathTime=0;
            if (F.Pattern!=Slam) Face=F.Target-F.Source;
            const float Last=F.Attack;
            // Telegraph for at least a full second, including late boss phases.
            const float Lead=Shoots(F.Pattern)?LaunchTime:F.Strikes()[0].At;
            const float Pace=Tempo/F.Duration;
            F.AttackRate=Last<Lead?FMath::Min(Pace,Lead/1.1f):Pace;
            F.Attack+=Dt*F.AttackRate;
            if(F.Pattern==Pollinate && Last<LaunchTime && F.Attack>=LaunchTime) Mend(*this,F);
#if !UE_BUILD_SHIPPING
            if (Test && T==2 && Shoots(F.Pattern) && Last<LaunchTime && F.Attack>=LaunchTime)
            {
                UE_LOG(LogTemp,Display,TEXT("VM CAST world=%d leg=%d foe=%d boss=%d pattern=%d"),
                    Run.World,Run.Leg,Index,int32(F.Boss),F.Pattern);
            }
#endif
            if (F.Vaulting())
            {
                F.Pos=VMMantle::At(F);
                if(F.Attack>=.75f) F.Perch=F.Landing;
            }
            else if (F.Pattern==Rush || F.Pattern==Leap || F.Pattern==WingCut || F.Pattern==Stampede)
            {
                const float U=FMath::SmoothStep(.39f,.74f,F.Attack);
                FVector To=F.Target-F.Source;
                const FVector At=F.Source+(To-To.GetSafeNormal2D()*FMath::Min(82.f,float(To.Size()*.34)))*U;
                F.Pos=Project(At,Level,Clearance);
                F.Speed=(U>0 && U<1)?1:0;
            }
            if((F.Pattern==Gravity || F.Pattern==Undertow || F.Pattern==RiftTide) && Last<.62f)
            {
                for(AVMPilot* P:Party)
                {
                    if(P->Kit.HP<=0 || P->Guard>0) continue;
                    const FVector Delta=F.Target-P->GetActorLocation();
                    if(Delta.Size2D()<500 && Clear(Muzzle,P->GetActorLocation()))
                        P->GetCharacterMovement()->AddForce(Delta.GetSafeNormal2D()*92000);
                }
            }

            const FVMStrikes Zones=F.Strikes(&Level);
            for(int32 J=0;J<Zones.Num();++J)
            {
                if((F.Spent & (1<<J))!=0) continue;
                const FVMStrike& Zone=Zones[J];
                const bool Projectile=Shoots(F.Pattern);
                FVector Impact=Zone.B+FVector(0,0,14);
                bool Resolve=F.Attack>=Zone.At;
                if(Projectile && F.Attack>=LaunchTime)
                {
                    // Swept motion keeps fast bolts from tunneling through
                    // thin cover. Intercepting one detonates it only once.
                    const FVector Begin=Orb(F,Zone,Last);
                    const FVector End=Orb(F,Zone,F.Attack);
                    const FVector Ray=End-Begin;
                    const float Travel=float(Ray.Size());
                    const FVector Dir=Ray.GetSafeNormal();
                    float Contact=Trace(Begin,Dir,Travel);
                    for (AVMPilot* P:Party)
                    {
                        if(P->Kit.HP<=0) continue;
                        const FVector Now=P->GetActorLocation();
                        const float T0=FMath::Clamp(float((Now-Begin)|Dir),0.f,Contact);
                        const FVector Point=Begin+Dir*T0;
                        if(FVector::DistSquared2D(Now,Point)<42*42 && FMath::Abs(Now.Z-Point.Z)<89)
                            Contact=T0;
                    }
                    // Only the visible part of this tick's flight can be caught.
                    if(VMBlade::Intercept(*this,Index,J,Begin,Begin+Dir*Contact,Party))
                    {
                        if(F.HP<=0 || F.Attack<=0) break;
                        continue;
                    }
                    if(Contact<Travel)
                    {
                        Impact=Begin+Dir*FMath::Max(0.f,Contact-1.f);
                        Resolve=true;
                    }
                }
                if(!Resolve) continue;
                F.Spent|=(1<<J);
                // The radius passed to FX creates an additional floor ring.
                // Keep ordinary impacts as sparks and leave damage unchanged.
                const bool Highlight=GroundCue(F);
                if(Highlight && Zone.A!=Zone.B) FX(Zone.A+FVector(0,0,14),Impact,Tint,0,-1);
                FX(Impact,Impact,Tint,Highlight?Zone.Radius:0.f,T==0 || J>0 ? -1 : VMFieldAudio::Blast);
                // A departure counts only where this very strike would have
                // connected. Reuse its height, bite range and cover checks.
                const FVector HitFrom=F.Vaulting()?F.Pos+FVector(0,0,Heights[T]*Scale):Muzzle;
                auto Hits=[&](const FVector& At)
                {
                    const FVector Center=Projectile?Impact:Zone.Closest(At);
                    if(FVector::DistSquared2D(At,Center)>Zone.Radius*Zone.Radius) return false;
                    const bool Elevated=F.Vaulting() || F.Perch!=INDEX_NONE;
                    const double Lift=At.Z-(Projectile?Impact.Z:Elevated?Zone.B.Z:Level.Floor(At));
                    if(Lift>190+45*(Scale-1) || Lift< -120) return false;
                    if(F.Pattern==Bite && FVector::Dist2D(At,F.Pos)>F.Range()*1.35f) return false;
                    return Clear(Projectile?Impact:HitFrom,At);
                };
                for (AVMPilot* P : Party)
                {
                    if(P->Kit.HP<=0 || VMBlade::Practice(*this)) continue;
                    const FVector Now=P->GetActorLocation();
                    if(!Hits(Now))
                    {
                        if(VMEvade::Armed(*P) && Hits(P->Evade.Start))
                            VMEvade::Escaped(*P,Index,HitFrom);
                        continue;
                    }
                    const float Pressure=VMPressure::DamageScale(Run,Allies);
                    const float Power=F.Pattern>=Scissor?Strength[F.Pattern-Scissor]:F.Pattern==Lance?1.45f:F.Pattern==Quake?.84f:1.f;
                    const bool Push=P->Guard<=0 && (F.Pattern==Slam || F.Pattern==Rush || F.Pattern==Stampede);
                    P->Wound(Damage[T]*Power*Pressure*(F.Boss?1.40f:1.f),FVMThreat::Enemy(Run,F));
                    if(Push && P->Kit.HP>0)
                        P->LaunchCharacter((Now-F.Source).GetSafeNormal2D()*380+FVector(0,0,154),false,false);
                }
            }
            if (F.Attack>=1)
            {
                F.VaultRise=0;
                F.Attack=0;
                F.Wait=Rest[T]*Species.Cooldown*(Phase==2?.56f:F.Boss?.78f:Hard?.82f:1.f)*(Aggressive?.75f:1.f);
            }
        }
        else if(F.RootTime>0)
        {
            // Root stops pursuit without suppressing attacks or turning.
            // Forced displacement and committed charges still resolve.
            F.Speed=0;
            F.PathTime=0;
        }
        else if(F.Perch!=INDEX_NONE)
        {
            // A short move along the top is sometimes needed on long
            // benches. The ordinary ground solver would eject the enemy.
            const FVector Move=(Feet-F.Pos).GetSafeNormal2D();
            const double Stride=FMath::Min(FMath::Max(0.,double(Distance)-F.Range()*.57),double(VMNav::Speed[T]*Tempo*Dt));
            const FVector End=VMMantle::OnTop(Level.Solids[F.Perch],F.Pos+Move*Stride,Clearance);
            F.Speed=FVector::DistSquared2D(F.Pos,End)>1.?1.f:0.f;
            F.Pos=End;
        }
        else
        {
            const FVector ToVictim=(Feet-F.Pos).GetSafeNormal2D();
            const FVector Across(-ToVictim.Y,ToVictim.X,0);
            const bool Straight=Walkable(Level,F.Pos,Feet,Clearance-.5f);
            FVector Desired=ToVictim;
            if (T==2 && CanStrike && Distance<Species.Orbit+400)
            {
                const float Retreat=FMath::Clamp((Distance-Species.Orbit)/295.f,-1.f,1.f);
                const double Slide=F.Breed==VMBeast::Loom?(Index%2?1.:-1.):.72*FMath::Sin(FightAge*1.67f+Index);
                Desired=ToVictim*Retreat+Across*Slide;
            }
            else if(F.Breed==VMBeast::Stinger && !(F.Sequence%2) && Straight && Distance<555)
            {
                // Withdraw between the bite and the next double sting.
                Desired=Across*(Index%2?.58:-.58)-ToVictim*.8;
            }
            else if (!Straight)
            {
                if (F.PathTime<=0 || (F.PathTime<.18f && FVector::DistSquared2D(F.Pos,F.Goal)<38*38))
                {
                    F.PathTime=.27f+.027f*(Index%5);
                    F.Goal=Waypoint(F.Pos,Feet,Clearance);
                }
                Desired=(F.Goal-F.Pos).GetSafeNormal2D();
                if (!Visible) Face=Desired;
            }
            else if (T!=2 && Distance<F.Range()*.62f)
            {
                Desired=Distance<Clearance+33 ? ToVictim*-.65 : FVector::ZeroVector;
            }
            else if (T==0 && Distance>420 && Index>0)
            {
                // Split around the victim in the open. File through doors
                // instead of leaning into the jamb or circling at bite range.
                const FVector Flank=ToVictim+Across*((Index%2?1.:-1.)*(Hard?.76:.56));
                if (Walkable(Level,F.Pos,F.Pos+Flank*210,Clearance))
                    Desired=Flank;
            }

            // Short-range separation. Clamp the influence so a group can
            // still file around the same corner without getting stuck.
            FVector Push=FVector::ZeroVector;
            for (int32 J=0; J<Foes.Num(); ++J)
            {
                if (J==Index || Foes[J].HP<=0) continue;
                const FVMFoe& Other=Foes[J];
                const FVector Delta=F.Pos-Other.Pos;
                const float Spread=Clearance+Avoid[Other.Type]*Other.Size()+43;
                const float Gap=float(Delta.Size2D());
                if (Gap<Spread) Push+=Delta.GetSafeNormal2D()*(1-Gap/Spread)*1.75;
            }
            Desired+=Push.GetClampedToMaxSize(.88);
            const float ReloadRush=(T!=2 && Victim->Reload>0) ? 1.20f : 1.f;
            const float Frenzy=F.Breed==VMBeast::Firepod && F.HP<F.MaxHP*.50f?1.55f:1.f;
            const float Rate=VMNav::Speed[T]*Species.Travel*Frenzy*(1+.023f*Run.World+.015f*Run.Depth()+
                .021f*(F.Variant%3-1)+(Hard?.10f:0.f))*Tempo*ReloadRush;
            const FVector Step=Desired.GetClampedToMaxSize(1)*Rate*Dt;
            const FVector Next=VMNav::Advance(Level,F.Pos,Step,Clearance);
            F.Speed=FMath::Clamp(float(FVector::Dist(Next,F.Pos))/FMath::Max(.01f,Dt*VMNav::Speed[T]),0.f,1.f);
            F.Pos=Next;
        }
        if (!Face.IsNearlyZero())
            F.Yaw=FMath::FixedTurn(F.Yaw,float(Face.Rotation().Yaw),Dt*(T==1?335.f:630.f));
    }
}

void AVMState::Visuals(float Dt)
{
    // The moving eye is a hit volume. Time in menus and earlier rooms
    // must not alter its position on a given frame of this encounter.
    const float PoseTime=HasAuthority()?FightAge:Run.FightStart<0?0.f:
        FMath::Max(0.f,float(GetServerWorldTimeSeconds())-Run.FightStart);
    const float PoseDelta=HasAuthority()?FMath::Clamp(PoseTime-LastPose,0.f,Dt):Dt;
    LastPose=PoseTime;
    // Replicate gameplay poses only. The clients reconstruct all mesh
    // sections locally and interpolate network samples between updates.
    for (int32 I=Puppets.Num()-1; I>=Foes.Num(); --I)
    {
        if (Puppets[I].Actor.IsValid()) Puppets[I].Actor->Destroy();
    }
    Puppets.SetNum(Foes.Num());
    bool PatternVisible=false;
    for (int32 I=0; I<Foes.Num(); ++I)
    {
        const FVMFoe& F=Foes[I];
        FVMPuppet& Puppet=Puppets[I];
        if(Puppet.Reinforcement!=F.Reinforcement)
        {
            if(Puppet.Actor.IsValid()) Puppet.Actor->Destroy();
            Puppet=FVMPuppet();
            Puppet.Reinforcement=F.Reinforcement;
        }
        if (F.HP<=0 || Run.Stage==VM::Base)
        {
            if (Puppet.Actor.IsValid()) Puppet.Actor->Destroy();
            Puppet.Actor.Reset();
            continue;
        }
        FVector Position=F.Pos;
        AActor* Existing=Puppet.Actor.Get();
        if (Existing && !HasAuthority())
        {
            // Interpolate before following the surface. Blending height
            // independently would cut through crests and float over valleys.
            Position=FMath::VInterpTo(Existing->GetActorLocation(),Position,Dt,27);
            if(!F.Vaulting() && F.Perch==INDEX_NONE) Position.Z=Level.Floor(Position);
        }
        if(F.Attack>0 && (F.Pattern==VMNav::Leap || F.Pattern==VMNav::WingCut))
        {
            const float U=FMath::SmoothStep(.39f,.74f,F.Attack);
            Position.Z+=4*U*(1-U)*112*F.Size();
        }
        FRotator Rotation(0,F.Yaw,0);
        // Ground creatures plant their animated feet along the ramp.
        // The floating caster and the absolute-space portal stay upright.
        if (F.Vaulting())
        {
            const float Air=FMath::Clamp((F.Attack-.27f)/.48f,0.f,1.f);
            Rotation.Pitch=15*FMath::Sin(UE_TWO_PI*Air);
        }
        else if (F.Type!=2 && F.Perch==INDEX_NONE)
        {
            const FVector Normal=VMNav::StanceNormal(Level,Position,VMNav::Avoid[F.Type]*F.Size());
            Rotation=FRotationMatrix::MakeFromZX(Normal,Rotation.Vector()).Rotator();
        }
        if (!Existing)
        {
            AActor* A=GetWorld()->SpawnActor<AActor>();
            if (!A) continue;
            USceneComponent* Scene=NewObject<USceneComponent>(A);
            A->SetRootComponent(Scene);
            Scene->RegisterComponent();
            A->SetActorTransform(FTransform(Rotation,Position,FVector(F.Size())));
            Puppet.Actor=A;
            Puppet.Model.Build(Scene,F.Type,Run.Destination(),F.Variant,F.Boss,F.Breed,I,F.Family);
        }
        else
        {
            if (!HasAuthority())
                Rotation=FMath::RInterpTo(Existing->GetActorRotation(),Rotation,Dt,27);
            Existing->SetActorLocationAndRotation(Position,Rotation);
        }
        VMNav::RenderAttacks(Puppet,F,Level);
        Puppet.Model.Animate(PoseDelta,F.Speed,F.Attack,F.Flinch,PoseTime);
        if(F.Crown>=0 || Puppet.CrownArt) VMCrown::Visual(*this,Puppet,F,Dt);
        if(F.Boss && F.Family && GetNetMode()!=NM_DedicatedServer)
        {
            const auto* Local=Cast<AVMPilot>(UGameplayStatics::GetPlayerPawn(this,0));
            const float Motion=Local?FMath::Clamp(Local->Shake,0.f,1.f):1.f;
            const float Charge=F.RupturePhase && F.RuptureTime>0 && F.RuptureWindow>0?
                FMath::Clamp(1.f-F.RuptureTime/F.RuptureWindow,.01f,1.f):0.f;
            Puppet.Model.Rupture(Charge,F.BrokenTime/VMRupture::Stagger,PoseTime,Motion);
            if(F.RupturePhase && Run.Stage==VM::Fight)
            {
                VMRupture::Draw(*this,F,Motion);
                PatternVisible=true;
            }
        }
    }
    if(!PatternVisible && RuptureView) VMRupture::Hide(*this);
}
