#include "VMGame.h"
#include "VMArchive.h"
#include "VMBuild.h"
#include "VMVisit.h"
#if !UE_BUILD_SHIPPING
#include "VMReward.h"
#include "VMDeepBuild.h"
#include "VMLink.h"
#include "VMEcho.h"
#include "VMCrown.h"
#include "VMJunction.h"
#include "VMConversion.h"
#include "VMObjective.h"
#include "Engine/Engine.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

extern void VMCampaignPilot(AVMState* S,AVMPilot* P,APlayerController* PC,float Dt,int& BankAims);

namespace VMCampaign
{
// Independent fixtures for each difficulty plus a switch at the depot.
// Two decisions drive a planet. Check all six fights and both forced bosses.
constexpr const TCHAR* Plans[]={TEXT("EE"),TEXT("MM"),TEXT("HH"),TEXT("HE")};
constexpr int RoomTotal=6;
constexpr int Budget[][RoomTotal]={
    {6,6,8,7,8,12},
    {6,8,11,10,11,15},
    {6,11,14,14,15,20}
};

enum class EStep { Roster, Armory, Launch, Fight, Chest, Gate, Exit, Done };

// New expeditions offer every conversion at the single depot.
// Compare the two fights after fitting it, including the final boss.
struct FConversionProbe
{
    int Request=INDEX_NONE,Active=VMConversion::Stock,Equipped=0,Seen=0;
    int Shots=0,Taken=0,Damage=0,Weak=0,BankAims=0,StartHits=0,FinalHits=0;
    int FinalShots=0,FinalTaken=0,FinalDamage=0,FinalWeak=0,FinalAims=0,FinalEnemies=0;
    float Seconds=0,FinalSeconds=0;
    bool Enabled() const {return Request!=INDEX_NONE;}
    static bool Clean(const AVMPilot& P)
    {
        return P.PrimeFoe==INDEX_NONE && P.PrimeTime==0 && P.Aftershocks.IsEmpty();
    }
    bool Entry(const AVMState& S,const AVMPilot& P)
    {
        Shots=P.Kit.Shots; Taken=P.Kit.DamageTaken; Damage=P.Kit.DamageDone;
        Weak=P.Kit.WeakHits; Seconds=0; BankAims=0;
        StartHits=VMConversion::BonusHits();
        return Clean(P) && P.Kit.Conversion==Active && S.Run.SeenConversions==Seen &&
            S.Profile->Kits.Num()==1 && S.Profile->Kits[0].Conversion==Active &&
            S.Profile->Account.SeenConversions==Seen && S.Profile->Checkpoint.SeenConversions==Seen;
    }
    bool Cleared(const AVMState& S,const AVMPilot& P)
    {
        const auto& K=P.Kit;
        const auto& R=S.Run;
        if(Active && K.Shots>Shots) Seen=1<<Active;
        if(!Clean(P) || K.Conversion!=Active || R.SeenConversions!=Seen ||
           S.Profile->Account.SeenConversions!=Seen) return false;
        const int Contacts=VMConversion::BonusHits()-StartHits;
        UE_LOG(LogTemp,Display,TEXT("VM CAMPAIGN CONVERSION ROOM leg=%02d mode=%d layout=%d shots=%d damage=%d taken=%d weak=%d bankAims=%d seconds=%.2f seen=%d enemies=%d conversions=%d"),
            R.Leg,Active,R.Layout(),K.Shots-Shots,K.DamageDone-Damage,K.DamageTaken-Taken,
            K.WeakHits-Weak,BankAims,Seconds,Seen,S.SpawnIndex,Contacts);
        if(R.Leg>=5)
        {
            FinalShots+=K.Shots-Shots;
            FinalTaken+=K.DamageTaken-Taken;
            FinalDamage+=K.DamageDone-Damage;
            FinalWeak+=K.WeakHits-Weak;
            FinalAims+=BankAims;
            FinalHits+=Contacts;
            FinalEnemies+=S.SpawnIndex;
            FinalSeconds+=Seconds;
        }
        return true;
    }
    bool Depot(AVMState& S,AVMPilot& P)
    {
        const auto& R=S.Run;
        P.Panel=2;
        if(R.Leg!=4 || Equipped || P.Count()!=4 || VMConversion::Option(R,3)!=VMConversion::Stock)
            return false;
        const int A=VMConversion::Option(R,0),B=VMConversion::Option(R,1),C=VMConversion::Option(R,2);
        if(A==B || A==C || B==C) return false;
        for(int Id:{A,B,C}) if(Id<VMConversion::Bank || Id>VMConversion::Delay) return false;
        P.Choose(Request==A?0:Request==B?1:Request==C?2:3);
        Active=Request;
        if(Active) Equipped=R.Leg;
        if(P.Screen!=VM::Shop || P.Panel!=2 || P.Kit.Conversion!=Active || R.SeenConversions!=Seen) return false;
        // Round-trip the real shop snapshot without moving the combat pilot.
        TArray<uint8> Bytes;
        if(!UGameplayStatics::SaveGameToMemory(S.Profile,Bytes)) return false;
        const auto* Loaded=Cast<UVMProfile>(UGameplayStatics::LoadGameFromMemory(Bytes));
        if(!Loaded || Loaded->Kits.Num()!=1 || Loaded->Kits[0].Conversion!=Active ||
            Loaded->Checkpoint.Leg!=R.Leg || Loaded->Checkpoint.SeenConversions!=Seen ||
            Loaded->Account.SeenConversions!=Seen) return false;
        UE_LOG(LogTemp,Display,TEXT("VM CAMPAIGN CONVERSION DEPOT leg=%02d offered=%d/%d/%d active=%d seen=%d"),
            R.Leg,A,B,C,Active,Seen);
        return true;
    }
    bool Extracted(const AVMState& S,const AVMPilot& P) const
    {
        if(!Clean(P) || P.Kit.Conversion || !S.Profile->Kits.IsEmpty() || S.Profile->Inventory.Conversion ||
            Seen!=(Request?1<<Request:0) || S.Run.SeenConversions!=Seen ||
            S.Profile->Account.SeenConversions!=Seen || !FinalShots) return false;
        UE_LOG(LogTemp,Display,TEXT("VM CAMPAIGN CONVERSION FINAL seed=%d request=%d equipped=%d seen=%d legs=5-6 shots=%d damage=%d taken=%d weak=%d bankAims=%d seconds=%.2f enemies=%d conversions=%d"),
            S.Run.Seed,Request,Equipped,Seen,FinalShots,FinalDamage,FinalTaken,FinalWeak,FinalAims,FinalSeconds,FinalEnemies,FinalHits);
        return true;
    }
};

struct FTest
{
    FConversionProbe Conversion;
    const bool Combat=FParse::Param(FCommandLine::Get(),TEXT("VMCampaignCombat"));
    const bool Deep=Combat && FParse::Param(FCommandLine::Get(),TEXT("VMDeepRun"));
    const bool Invest=Deep && FParse::Param(FCommandLine::Get(),TEXT("VMInvest"));
    const bool Links=Invest && VMDeepBuild::LinkPilot();
    int32 Taken=0,Shots=0,Dealt=0,Other=0;
    int32 Module=0,Bursts=0,ModuleDamage=0,Absorbed=0;
    int32 BossStart=INDEX_NONE;
    const bool EchoProbe=Combat && FParse::Param(FCommandLine::Get(),TEXT("VMEchoProbe"));
    int Diversion=INDEX_NONE;
    bool VisitedJunction=false;
    int BossDamage=0,BossShots=0,Strikes=0;
    float InField=0;
    int Trial=INDEX_NONE;
    // Optional balance probe. Keep the same automated pilot and gear policy as
    // the Easy combat run and report defeat separately from a broken assertion.
    const bool HuntProbe=Combat && FParse::Param(FCommandLine::Get(),TEXT("VMHuntProbe"));
    const bool MediumProbe=Combat && FParse::Param(FCommandLine::Get(),TEXT("VMMediumProbe"));
    const bool HardProbe=Combat && FParse::Param(FCommandLine::Get(),TEXT("VMHardProbe"));
    int Seed=0,Plan=0,World=0,Leg=1,Rooms=0,Reloads=0;
    EStep Step=EStep::Roster;
    int Frames=0,Enemies=0,Kills=0,BossMask=0,Credits=0,XP=0,Points=0;
    int Before=0,Pick=0,Offers=0,Spent=0,EntryTime=0,CombatEnd=0;
    int Arrivals=0,LastSpawnFrame=0;
    bool ShieldRelic=false;
    FString Reward;
    const TCHAR* Mode() const { return Combat?TEXT("combat"):TEXT("fast"); }
    const TCHAR* Gates() const { return HuntProbe?TEXT("EM"):Plans[HardProbe?2:MediumProbe?1:Plan]; }
    bool Boss() const { return Leg==3 || Leg==6; }
    bool Depot() const { return Leg==4; }
    int Exit(int At) const
    {
        if(At==0) return 1;
        if(At==6) return 5;
        if(At==2 || At==5) return 3;
        if(At==3) return 4;
        const TCHAR Gate=Gates()[At==1?0:1];
        return Gate=='E'?0:Gate=='H'?2:1;
    }
    int Path() const { return Exit(Leg-1); }
    bool Mission() const { return Leg==2; }
    int Danger() const { return Leg==1?1:Exit(Leg<=4?1:4); }
    void Next(EStep To) { Step=To; Frames=0; }

    // Recreate the state the same way BeginPlay does. Retain the increasing
    // component serial because this is a round trip within one live process.
    bool Restore(AVMState& S,AVMPilot& P,bool Pushed)
    {
        // A cleared gate is saved before the pilot sees the new stage.
        // The live clock can cross a whole-second boundary on the next
        // frame. Compare the restored time to the actual snapshot.
        const int SavedSeconds=S.Profile->Checkpoint.Elapsed;
        if(Pushed?SavedSeconds!=0:SavedSeconds>S.Run.Elapsed || SavedSeconds<S.Run.Elapsed-1) return false;
        if(!Pushed && SavedSeconds!=S.Run.Elapsed)
        {
            UE_LOG(LogTemp,Display,TEXT("VM gate clock world=%d leg=%d saved=%d live=%d"),World,Leg,SavedSeconds,S.Run.Elapsed);
        }
        TArray<uint8> Bytes;
        if(!UGameplayStatics::SaveGameToMemory(S.Profile,Bytes)) return false;
        auto* Loaded=Cast<UVMProfile>(UGameplayStatics::LoadGameFromMemory(Bytes));
        if(!Loaded || Loaded->Kits.Num()!=1 || Loaded->Crew.Num()!=1) return false;
        const auto& C=Loaded->Checkpoint;
        const FVMRun Old=S.Run;
        const int ExpectedCrown=Pushed?INDEX_NONE:VMCrown::Active(S);
        const int Destination=World+int(Pushed),Stop=Pushed?1:Leg;
        const int Stage=Pushed?VM::Fight:Old.Stage;
        if(!Loaded->Account.CanResume || Loaded->Account.SavedWorld!=Destination || Loaded->Account.SavedLeg!=Stop ||
            C.Stage!=Stage || C.World!=Destination || C.Leg!=Stop || C.Seed!=Seed || C.Route!=(Pushed?1:Path()) ||
            C.Stake!=Old.Stake || C.Pushes!=Old.Pushes || C.PriorKills!=Old.PriorKills ||
            C.PriorSeconds!=Old.PriorSeconds || C.ChoiceBits!=Old.ChoiceBits) return false;
        const auto Expected=P.Kit;
        const auto Drops=S.Drops;
        S.Profile=Loaded;
        Loaded->Migrate();
        S.History=Loaded->Debriefs;
        S.Run=Loaded->Account;
        S.Run.Serial=Old.Serial;
        S.EnterBase();
        S.Launch(0,true);
        ++Reloads;
        if(VMCrown::Active(S)!=ExpectedCrown) return false;
        auto& R=S.Run;
        if(R.World!=Destination || R.Leg!=Stop || R.Stage!=Stage || R.Route!=(Pushed?1:Path()) || R.Seed!=Seed ||
            R.XP!=XP || R.Points!=Points || R.Victories!=Old.Victories || R.TotalKills!=Old.TotalKills ||
            R.Elapsed!=SavedSeconds || R.Kills!=Old.Kills || R.ClearMask!=Old.ClearMask || R.Furthest!=Old.Furthest ||
            R.Stake!=Old.Stake || R.Pushes!=Old.Pushes || R.PriorKills!=Old.PriorKills ||
            R.PriorSeconds!=Old.PriorSeconds || R.ChoiceBits!=Old.ChoiceBits ||
            !FVMKit::StaticStruct()->CompareScriptStruct(&P.Kit,&Expected,0))
        {
            UE_LOG(LogTemp,Error,TEXT("VM checkpoint mismatch world=%d leg=%d xp=%d/%d points=%d/%d elapsed=%d/%d kills=%d/%d sameKit=%d"),
                World,Leg,XP,R.XP,Points,R.Points,SavedSeconds,R.Elapsed,Old.Kills,R.Kills,
                int(FVMKit::StaticStruct()->CompareScriptStruct(&P.Kit,&Expected,0)));
            return false;
        }
        if(Pushed && (P.Skill!=0 || P.Grenade!=0 || P.Buff!=0)) return false;
        if(R.Itinerary!=Old.Itinerary || R.Destination()!=Old.Destination() ||
            R.VisitVersion!=FVMRun::CurrentVisit || R.Layout()!=Old.Layout() || R.Remaining!=Old.Remaining || S.Pending!=Old.Remaining ||
            R.Charge!=Old.Charge || R.ObjectiveStep!=Old.ObjectiveStep || R.ObjectiveMask!=Old.ObjectiveMask ||
            !S.Foes.IsEmpty() || Drops.Num()!=S.Drops.Num()) return false;
        for(int I=0;I<Drops.Num();++I)
        {
            // Restore can project a pickup onto the new terrain.
            auto Item=Drops[I];
            Item.Pos=S.Drops[I].Pos;
            if(FVector::Dist2D(Item.Pos,Drops[I].Pos)>36 || !FMath::IsNearlyEqual(Item.Pos.Z,S.Level.Floor(Item.Pos),.5) ||
                !FVMDrop::StaticStruct()->CompareScriptStruct(&Item,&S.Drops[I],0))
            {
                UE_LOG(LogTemp,Error,TEXT("VM pickup %d moved from %s to %s (floor %.1f)"),Item.ID,
                    *Drops[I].Pos.ToString(),*Item.Pos.ToString(),S.Level.Floor(Item.Pos));
                return false;
            }
        }
        return true;
    }

    const TCHAR* Entry(AVMState& S,AVMPilot& P)
    {
        // A normal expedition takes minutes. The matrix can retire dozens
        // of complete arena meshes before the engine's first timed purge.
        if(!Combat && Leg%3==0) GEngine->ForceGarbageCollection(true);
        const auto Memory=FPlatformMemory::GetStats();
        if(Memory.AvailableVirtual<1536ull*1024*1024)
            return TEXT("insufficient free commit for the next room");
        const auto& R=S.Run;
        if(R.Itinerary!=VMTravel::Roll(Seed) || !VMTravel::Valid(R.Itinerary) ||
            S.Profile->Checkpoint.Itinerary!=R.Itinerary || !(R.Visited&(1<<R.Destination())))
            return TEXT("discovery or itinerary changed on room entry");
        if(R.Stage!=VM::Fight || R.World!=World || R.Seed!=Seed || R.Leg!=Leg || R.Route!=Path() ||
            !R.ShortVisit() || R.RoomCount()!=RoomTotal || R.Departure()!=(Leg==6) || R.FinalBoss()!=(Leg==6) ||
            R.Danger()!=Danger() || R.Boss()!=Boss() || R.Cache()!=Depot() || R.Hold()!=Mission() ||
            R.Countdown!=0 || R.WaveBand!=0 ||
            R.Kills!=Kills || R.XP!=XP || R.Points!=Points || P.Kit.Claimed || P.Kit.Money!=Credits)
            return TEXT("wrong destination, starting kit or account");
        // A crown can only be inherited on entering the final boss room.
        const int Inherited=Leg==6?VMCrown::Offer(R,5,Exit(4)):INDEX_NONE;
        if(VMCrown::Active(S)!=Inherited) return TEXT("wrong crown at room entry");
        if(!R.CanResume || R.SavedLeg!=Leg || R.SavedWorld!=World || R.SavedCount!=1)
            return TEXT("missing entry checkpoint");
        if(Conversion.Enabled() && !Conversion.Entry(S,P)) return TEXT("conversion on room entry");
        if(Links)
        {
            const auto& K=P.Kit;
            if(K.Op!=0 || VMLink::Charged(P) || VMLink::Rest(P)>0) return TEXT("link state on room entry");
            UE_LOG(LogTemp,Display,TEXT("VM DEEP KIT world=%d leg=%d op=%d gun=%d power=%d blade=%d element=%d mask=%d"),
                World,Leg,K.Op,K.Gun,K.Power,K.Blade,VMLink::Element(K),VMLink::Mask(K));
        }
        const int Completed=World;
        if(R.Furthest!=FMath::Clamp(Completed,2,5) || R.ClearMask!=(1<<Completed)-1 ||
            R.Pushes!=World || R.Stake!=World*(World+2) || R.Victories!=0)
            return TEXT("incorrect route, clears or stake on entry");
        EntryTime=R.Elapsed;
        if(Diversion>=0 && Leg==3)
        {
            if(R.Junction!=Diversion || S.Profile->Checkpoint.Junction!=Diversion)
                return TEXT("boss junction checkpoint");
            BossDamage=P.Kit.DamageTaken;
            BossShots=P.Kit.Shots;
        }
        if(Leg>=4 && R.Junction) return TEXT("expired junction");
        Enemies=Budget[Danger()][Leg-1]+2*World+FMath::Min(8,EntryTime/240);
        if(VMVisit::Patrol(R)!=VMVisit::EPatrol::None) Enemies+=4;
        if(S.Pending!=Enemies || R.Remaining!=Enemies || S.SpawnIndex!=0 || !S.Foes.IsEmpty())
            return TEXT("incorrect declared enemy budget");
        // Redoubt is now the medium objective. Easy and Hard use two distinct
        // field plans, both different from the approach just completed.
        if((S.Level.Plan==EVMPlan::Depot)!=Depot() || (S.Level.Plan==EVMPlan::Redoubt)!=(Mission() && Path()==1) ||
            (S.Level.Plan==EVMPlan::Pit || S.Level.Plan==EVMPlan::Colonnade)!=Boss())
            return TEXT("objective and terrain disagree");
        if(!Combat && (Leg==2 || Leg==6) && !Restore(S,P,false)) return TEXT("fight checkpoint reload");
        BossStart=INDEX_NONE;
        Taken=P.Kit.DamageTaken;
        Module=P.Kit.Overclocked()?P.Kit.Redline:0;
        Bursts=P.RedlineBursts;
        ModuleDamage=P.RedlineDamage;
        Absorbed=P.RedlineAbsorbed;
        Shots=P.Kit.Shots;
        Dealt=P.Kit.DamageDone;
        Other=P.Kit.Output.Effects;
        Before=Credits;
        Spent=0;
        Arrivals=LastSpawnFrame=0;
        ShieldRelic=P.Kit.Has(5) || P.Kit.Has(11);
        Next(EStep::Fight);
        return nullptr;
    }

    // Only the state matrix can position the pilot or advance waves.
    static void PlaceAt(AVMState& S,AVMPilot& P,int Station)
    {
        FVector Spot=S.Level.Stations[Station]-FVector(145,0,0);
        Spot.Z=S.Level.Floor(Spot)+92;
        P.GetCharacterMovement()->StopMovementImmediately();
        P.SetActorLocation(Spot);
    }

    static void FastFight(AVMState& S,AVMPilot& P)
    {
        S.Run.Countdown=0;
        if(!S.Run.WaveBand || (S.Run.WaveBand<3 && S.Run.Remaining==S.Pending)) PlaceAt(S,P,2);
        if(S.Pending>0) S.WaveClock=0;
        for(int I=0;I<S.Foes.Num();++I)
            if(S.Foes[I].HP>0) S.DamageFoe(I,100000,VM::Kinetic,&P);
        if(S.Run.Hold() && S.Run.Remaining==0) VMObjective::DriveTest(&S,&P);
    }

    bool At(AVMState& S,AVMPilot& P,APlayerController& PC,int Station,float Dt) const
    {
        if(!S.Level.Stations.IsValidIndex(Station)) return false;
        if(!Combat) PlaceAt(S,P,Station);
        const FVector Target=S.Level.Stations[Station];
        const FVector From=P.GetActorLocation();
        if(Combat && (FVector::Dist2D(From,Target)>203 || !P.Near(Station)))
        {
            const FVector Dir=(S.Waypoint(From,Target,57)-From).GetSafeNormal2D();
            PC.SetControlRotation(Dir.Rotation());
            P.AddMovementInput(Dir);
            return false;
        }
        PC.SetControlRotation((Target+FVector(0,0,100)-P.Origin()).Rotation());
        P.View(Dt,0,0);
        return P.Focus()==Station;
    }

    // Snapshot each room separately. Planet transitions reset the pilot's
    // counters, and a wipe never reaches the usual room-clear report.
    void Defense(const AVMPilot& P,bool Wipe) const
    {
        UE_LOG(LogTemp,Display,TEXT("VM DEEP DEFENSE world=%d leg=%d module=%d bursts=%d damage=%d absorbed=%d taken=%d result=%s"),
            World,Leg,Module,P.RedlineBursts-Bursts,P.RedlineDamage-ModuleDamage,
            P.RedlineAbsorbed-Absorbed,P.Kit.DamageTaken-Taken,Wipe?TEXT("wipe"):TEXT("clear"));
    }

    const TCHAR* Cleared(AVMState& S,AVMPilot& P,APlayerController& PC)
    {
        const auto& R=S.Run;
        CombatEnd=R.Elapsed;
        if(Combat && ((!Deep && P.Kit.DamageTaken<=0) || Arrivals!=S.SpawnIndex))
            return TEXT("combat did not exercise damage and every arrival");
        if(Conversion.Enabled() && !Conversion.Cleared(S,P)) return TEXT("conversion discovery or pending strike");
        if(R.Stage!=VM::Reward || (!Mission() && (S.SpawnIndex!=Enemies || S.Foes.Num()!=Enemies)) ||
            (Mission() && (S.SpawnIndex<1 || S.Foes.Num()>Enemies || S.Foes.Num()!=FMath::Min(S.SpawnIndex,Enemies))) ||
            R.Remaining!=0 || S.Pending!=0 || R.Charge!=(Mission()?1.f:0.f))
            return TEXT("reward before objective or last wave");
        for(int I=0;I<S.Foes.Num();++I)
        {
            const auto& F=S.Foes[I];
            if(F.HP>0 || F.Boss!=(I==0 && Boss())) return TEXT("wrong boss or surviving enemy");
            if(F.Boss)
            {
                const int Bit=1<<(F.Type+3*(F.Variant%4));
                if(BossMask&Bit) return TEXT("duplicate planetary boss");
                BossMask|=Bit;
            }
        }
        if(Leg==5)
        {
            const int Id=VMCrown::Offer(R,Leg,Path());
            int Seen=0;
            for(const auto& F:S.Foes) if(F.Crown>=0)
            {
                if(F.Crown!=Id) return TEXT("unexpected crown type");
                ++Seen;
            }
            if(Seen!=int(Path()>0) || VMCrown::Active(S)!=Id) return TEXT("wrong elite count or stolen power");
            if(HuntProbe) UE_LOG(LogTemp,Display,TEXT("VM CAMPAIGN HUNT leg=%d crown=%s"),Leg,VMCrown::Info(Id).Name);
        }
        if(Deep)
        {
            Defense(P,false);
            const auto& K=P.Kit;
            UE_LOG(LogTemp,Display,TEXT("VM DEEP ROOM world=%d destination=%d leg=%d seconds=%d shots=%d damage=%d effects=%d taken=%d hp=%.0f max=%.0f risk=%d"),
                World,R.Destination(),Leg,R.Elapsed-EntryTime,K.Shots-Shots,K.DamageDone-Dealt,K.Output.Effects-Other,
                K.DamageTaken-Taken,K.HP,K.MaxHP(),Danger());
        }
        Kills+=S.SpawnIndex;
        if(R.Kills!=Kills || P.Kit.Frags!=Kills) return TEXT("elimination totals");
        if(EchoProbe && Trial!=INDEX_NONE)
        {
            if(P.Kit.EchoTrial!=INDEX_NONE || (!Mission() && Leg!=6)) return TEXT("trial did not resolve in its assigned room");
            const bool Earned=bool(P.Kit.EchoBank&(1<<Trial));
            if(Earned!=bool(P.Kit.Echoes&(1<<Trial))) return TEXT("trial inventory mismatch");
            UE_LOG(LogTemp,Display,TEXT("VM CAMPAIGN TRIAL leg=%d id=%d earned=%d name=%s"),
                Leg,Trial,int(Earned),VMEchoPower::Info(Trial).Name);
            Trial=INDEX_NONE;
        }
        if(EchoProbe)
        {
            for(int Id=0;Id<P.EchoTimers.Num();++Id) if(P.EchoTimers[Id]>0)
                UE_LOG(LogTemp,Display,TEXT("VM CAMPAIGN ACTIVATED leg=%d id=%d name=%s"),Leg,Id,VMEchoPower::Info(Id).Name);
        }
        if(Leg==6)
        {
            Points+=2;
            if(R.Furthest!=FMath::Clamp(World+1,2,5) || R.ClearMask!=(1<<(World+1))-1)
                return TEXT("final boss did not secure the next destination");
        }
        Credits+=(P.Kit.Has(7)?4:3)*FMath::Min(Enemies,S.SpawnIndex)+(Boss()?12:0);
        constexpr int Clear[]={14,26,52};
        Credits+=Clear[Danger()]+(Boss()?24:Depot()?4:0);
        if(VMVisit::Patrol(R)!=VMVisit::EPatrol::None) Credits+=24;
        if(P.Kit.Money!=Credits || P.Kit.Claimed || R.XP!=XP || R.Points!=Points)
            return TEXT("kill and clear salvage or premature XP");
        if(Combat)
        {
            PC.FlushPressedKeys();
            P.HeldTrigger=P.WantsScope=false;
            P.Stance(false,false);
        }
        Next(EStep::Chest);
        return nullptr;
    }

    const TCHAR* Claim(AVMState& S,AVMPilot& P)
    {
        using namespace VMReward;
        P.Interact();
        Offers=3;
        if(P.Screen!=VM::Loot || P.Count()!=Offers) return TEXT("reward menu size");
        auto Hand=Deal(S.Run,P.Kit);
        if(Diversion>=0 && Leg==3)
        {
            const int Slot=ChargedSlot(S.Run,Hand);
            if((Slot>=0)!=(Diversion==VMJunction::Overload) || (Slot>=0 && Hand[Slot].Roll.Level!=3))
                return TEXT("unexpected charged equipment");
            if((Diversion==VMJunction::Shelter && InField<=0.f) ||
                (Diversion==VMJunction::Overload && Strikes<1)) return TEXT("boss counter did not activate");
            UE_LOG(LogTemp,Display,TEXT("VM CAMPAIGN JUNCTION route=%d seed=%d layout=%d shots=%d damage=%d field=%.2f strikes=%d bonus=%d level=%d"),
                Diversion,Seed,S.Run.Layout(),P.Kit.Shots-BossShots,P.Kit.DamageTaken-BossDamage,
                InField,Strikes,Slot,Slot<0?0:Hand[Slot].Roll.Level);
        }
        const int Bonus=Leg==1?0:Danger();
        const int Elite=BonusSlot(S.Run,Hand);
        if((Elite>=0)!=(Bonus>0) || Elite>=Offers) return TEXT("wrong difficulty bonus");
        const int Charged=ChargedSlot(S.Run,Hand);
        int Paths=0,Keep=-1;
        Pick=(Leg+World+Plan)%3;
        for(int I=0;I<Offers;++I)
        {
            const auto& C=Hand[I];
            if(C==Hand[(I+1)%3] || C!=Deal(S.Run,P.Kit)[I]) return TEXT("duplicate or unstable offer");
            if(C.Kind==EKind::Upgrade || ((C.Kind==EKind::Artifact || (C.Kind==EKind::Surge && !C.Mod)) && Keep<0)) Keep=I;
            if(C.Roll.Level || I==Elite || I==Charged)
            {
                const int Level=1+World+int(Leg==6)+(I==Elite?Bonus:0)+(I==Charged?2:0);
                if(C.Roll.Level!=Level || C.Tier!=Level) return TEXT("wrong equipment level");
            }
            if(C.Kind==EKind::Path)
            {
                if(!Boss() || C.Tier!=P.Kit.Rank+1 || (P.Kit.Path>=0 && C.Id!=P.Kit.Path))
                    return TEXT("invalid operator path");
                const int Evolution=P.Kit.Path<0?0:P.Kit.Evolution?P.Kit.Evolution:1+(Plan/2)%2;
                if(C.Id==(P.Kit.Path>=0?P.Kit.Path:Plan%2) && C.Mod==Evolution) Pick=I;
                ++Paths;
            }
            if(C.Kind==EKind::Gun && ((S.Run.Leg==1 && C.Id==P.Kit.Gun) || !VMArchive::MayDrop(S.Run,1,C.Id))) return TEXT("invalid gun offer");
        }
        if(Paths!=(Boss() && P.Kit.Rank<3?(P.Kit.Evolution?1:2):0)) return TEXT("missing specialization");
        if(!Paths && Keep<0) return TEXT("forced equipment swap");
        if(Combat && !Paths) Pick=Keep;
        if(Invest) Pick=VMDeepBuild::Pick(S.Run,P.Kit,Hand);
        if(Deep && S.Run.Hold())
        {
            const bool Draft=Invest && FParse::Param(FCommandLine::Get(),TEXT("VMBonusPilot"));
            if(Draft && S.Run.BonusCache())
            {
                const auto Extra=BonusHand(S.Run,P.Kit);
                const int OtherPick=VMDeepBuild::Pick(S.Run,P.Kit,Extra);
                if(VMDeepBuild::Prefer(S.Run,P.Kit,Extra[OtherPick],Hand[Pick]))
                {
                    Hand=Extra;
                    Pick=OtherPick;
                    P.Panel=1;
                }
            }
            UE_LOG(LogTemp,Display,TEXT("VM DEEP OBJECTIVE world=%d dest=%d earned=%d page=%d"),
                World,S.Run.Destination(),int(S.Run.BonusCache()),P.Panel);
        }
        if(Pick<0 || Pick>=Offers) return TEXT("invalid cache choice");
        auto Expected=P.Kit;
        const auto& C=Hand[Pick];
        if(!Apply(C,Expected)) return TEXT("unusable card");
        const int Insights=Expected.Insights+2+int(Boss())+int(Danger()==2);
        VMBuild::Earn(S.Run,Expected,VMSurge::Offer(S.Run,P.Kit));
        if(Expected.Insights!=Insights) return TEXT("incorrect insight award");
        constexpr const TCHAR* Kinds[]={TEXT("gun"),TEXT("grenade"),TEXT("spell"),TEXT("upgrade"),TEXT("artifact"),TEXT("path"),TEXT("melee"),TEXT("surge")};
        Reward=FString::Printf(TEXT("%s%d-mod%d-tier%d"),Kinds[int(C.Kind)],C.Id,C.Mod,C.Tier);
        Expected.Claimed=true;
        Expected.Ammo=Expected.MaxAmmo();
        const int Drops=S.Drops.Num()+int(C.Kind==EKind::Gun || C.Kind==EKind::Grenade ||
            C.Kind==EKind::Spell || C.Kind==EKind::Melee);
        P.Choose(Pick);
        if(!Combat) P.Act(10+VM::Loot,(Pick+1)%3,FVector::ForwardVector);
        if(P.Screen!=VM::None || S.Drops.Num()!=Drops ||
            !FVMKit::StaticStruct()->CompareScriptStruct(&P.Kit,&Expected,0)) return TEXT("claim or duplicate reward");
        Next(EStep::Gate);
        return nullptr;
    }

    const TCHAR* CheckGate(AVMState& S,AVMPilot& P)
    {
        auto& R=S.Run;
        constexpr int RiskXP[]={0,18,45};
        const int Earn=(Boss()?130:Depot()?35:45)+RiskXP[Danger()]+4*World;
        if(Leg==6) Points+=2; // Paid when the squad has claimed the final cache.
        Points+=(XP+Earn)/150-XP/150;
        XP+=Earn;
        if(R.XP!=XP || R.Points!=Points || !R.CanResume || S.Profile->Checkpoint.Stage!=VM::Gate ||
            R.SavedLeg!=Leg || R.SavedWorld!=World) return TEXT("gate XP, points or snapshot");
        if(Depot())
        {
            P.Interact();
            if(P.Screen!=VM::Shop || P.Count()!=8) return TEXT("recovery shop unavailable");
            auto Expected=P.Kit;
            if(Combat)
            {
                if(Links && !VMDeepBuild::Shop(P,Expected,Spent)) return TEXT("link pilot stock purchase");
                for(int Slot:{3,4})
                {
                    const int Cost=76+13*Expected.Purchases+32*(Slot==3?Expected.CycleBuys:Expected.DamageBuys);
                    if(Credits-Spent<Cost) break;
                    ++Expected.Purchases;
                    Expected.FoundUpgrades|=1<<Slot;
                    P.Choose(Slot);
                    if(Slot==3) {Expected.Cycle+=.07f; ++Expected.CycleBuys;}
                    else {Expected.Damage+=.08f; ++Expected.DamageBuys;}
                    Spent+=Cost;
                }
            }
            else if(!Combat && Credits>=46+13*Expected.Purchases)
            {
                P.Choose(0);
                Expected.Mag+=.15f;
                Expected.FoundUpgrades|=1;
                Expected.Ammo=Expected.MaxAmmo();
                Spent=46+13*Expected.Purchases;
                ++Expected.Purchases;
            }
            if(Conversion.Enabled())
            {
                if(!Conversion.Depot(S,P)) return TEXT("conversion offer or serialized equipment");
                Expected.Conversion=Conversion.Active;
            }
            P.Menu(VM::None);
            Credits-=Spent;
            Expected.Money=Credits;
            Expected.ShopSpent+=Spent;
            if(Credits<0 || !FVMKit::StaticStruct()->CompareScriptStruct(&P.Kit,&Expected,0))
                return TEXT("fabricator debit or upgrade");
        }
        if(!Combat)
        {
            if(!Restore(S,P,false)) return TEXT("cleared checkpoint reload");
            if(Exit(Leg)>2)
            {
                for(int Side:{1,3})
                {
                    PlaceAt(S,P,Side);
                    if(!P.Near(Side)) return TEXT("side gate out of range");
                    P.GateVote(R.Serial,Side==1?0:2,INDEX_NONE);
                    if(R.Stage!=VM::Gate || R.Leg!=Leg || R.Points!=Points) return TEXT("mandatory gate bypass");
                }
            }
        }
        if(Invest)
        {
            const int Balance=P.Kit.Money;
            VMDeepBuild::Spend(P);
            if(P.Kit.Money!=Balance || !VMBuild::Valid(P.Kit) || P.Screen!=VM::None)
                return TEXT("invalid growth purchase");
        }
        Next(EStep::Exit);
        return nullptr;
    }

    const TCHAR* Leave(AVMState& S,AVMPilot& P)
    {
        const auto& R=S.Run;
        const int Door=Exit(Leg);
        const int Seconds=R.Elapsed;
        const int Layout=R.Layout();
        const int PriorSeconds=R.PriorSeconds,PriorKills=R.PriorKills;
        const int Payout=(World+1)*(World+3); // 3, then 3+5, then 3+5+7, ...
        const bool Push=Leg==RoomTotal && (!Combat || Deep) && World<5;
        const auto BeforeGate=P.Kit;
        P.Interact();
        if(Leg<RoomTotal)
        {
            const int Slot=Door<=2?Door:0;
            if(P.Screen!=VM::RouteMap || P.Count()!=(Door<=2?3:1) || !P.RoutePreviews.IsValidIndex(Slot) ||
                R.Stage!=VM::Gate || R.Leg!=Leg) return TEXT("route map or preview count");
            const FVMLevel Expected=P.RoutePreviews[Slot];
            P.Choose(Slot);
            if(P.Screen==VM::EchoVault)
            {
                const int A=VMEcho::Offer(R,P.Kit,0),B=VMEcho::Offer(R,P.Kit,1);
                if(A<0 || B<0) return TEXT("missing trial card");
                constexpr int Priority[]={0,6,1,5,3,4};
                const int PickTrial=Priority[B/3]>Priority[A/3]?1:0;
                if(EchoProbe) Trial=PickTrial?B:A;
                P.Choose(EchoProbe?PickTrial:2);
                if(P.Kit.EchoTrial!=(EchoProbe?Trial:INDEX_NONE) || P.Screen!=VM::None)
                    return TEXT("personal gate trial or skip");
            }
            if(S.Level.Plan!=Expected.Plan || S.Level.Solids!=Expected.Solids || S.Level.Spawns!=Expected.Spawns ||
                S.Level.Grades!=Expected.Grades || S.Level.Stations!=Expected.Stations) return TEXT("route forecast mismatch");
        }
        if(Leg==3) ++Points;
        if(Leg==RoomTotal)
        {
            if(P.Screen!=VM::Departure || P.Selected!=0 || P.Count()!=(World<5?2:1) ||
                R.Stage!=VM::Gate || R.Points!=Points || R.Payout()!=Payout || R.AtRisk()!=(Payout+1)/2)
                return TEXT("ship choices or payout preview");
            if(World==5)
            {
                P.Choose(1);
                if(P.Screen!=VM::Departure || R.Stage!=VM::Gate || R.World!=5) return TEXT("push beyond final destination");
            }
            P.Choose(Push?1:0);
            if(!Push) Points+=Payout;
        }
        if(R.Points!=Points || R.XP!=XP || P.Kit.Money!=Credits ||
            (Leg<RoomTotal?(R.Stage!=VM::Fight || R.Leg!=Leg+1 || R.Route!=Door):
            Push?(R.Stage!=VM::Fight || R.World!=World+1 || R.Leg!=1 || R.Route!=1):
            (R.Stage!=VM::Extracted || R.World!=World)))
            return TEXT("gate departure or boss payout");
        UE_LOG(LogTemp,Display,TEXT("VM CAMPAIGN ROOM seed=%d gates=%s world=%d leg=%02d layout=%d path=%d exit=%d enemies=%d offers=%d pick=%d reward=%s gain=%d spent=%d salvage=%d xp=%d points=%d seconds=%d"),
            Seed,Gates(),World,Leg,Layout,Path(),Door,Enemies,Offers,Pick,*Reward,Credits+Spent-Before,Spent,Credits,XP,Points,Seconds-EntryTime);
        ++Rooms;
        if(Leg<RoomTotal)
        {
            ++Leg;
            return Entry(S,P);
        }
        FString Expected;
        for(int32 I=0;I<2;++I)
        {
            if(I) Expected+=TEXT("   /   ");
            Expected+=Gates()[I]=='E'?TEXT("Easy"):Gates()[I]=='H'?TEXT("Hard"):TEXT("Medium");
        }
        const int ClearedId=R.DestinationAt(World);
        if(S.History.IsEmpty() || !S.History[0].Summary.Contains(VMTravel::Name(ClearedId)) ||
            !(R.Conquered&(1<<ClearedId))) return TEXT("destination clear or history mismatch");
        if(S.History[0].Difficulty!=Expected) return TEXT("debrief gate sequence");
        if(R.Victories!=int(!Push) || R.NextWorld!=0 || R.Furthest!=FMath::Clamp(World+1,2,5) ||
            R.CanResume!=Push || S.Profile->Account.CanResume!=Push || S.History.Num()!=World+1 ||
            R.Stake!=(Push?Payout:0) || R.Pushes!=World+int(Push) ||
            R.Kills!=(Push?0:Kills) || R.PriorKills!=PriorKills+(Push?Kills:0) ||
            R.PriorSeconds!=PriorSeconds+(Push?Seconds:0) ||
            (!Push && (R.Settled!=Payout || R.Forfeit!=0)) ||
            (Combat && (!BeforeGate.Shots || !BeforeGate.DamageDone))) return TEXT("settlement or expedition totals");
        UE_LOG(LogTemp,Display,TEXT("VM CAMPAIGN %s seed=%d gates=%s world=%d kills=%d salvage=%d xp=%d points=%d shots=%d taken=%d seconds=%d resume=%d stake=%d"),
            Push?TEXT("PUSH"):TEXT("EXTRACT"),Seed,Gates(),World,Kills,Credits,XP,Points,BeforeGate.Shots,BeforeGate.DamageTaken,Seconds,int(R.CanResume),R.Stake);
        if(Conversion.Enabled() && !Conversion.Extracted(S,P)) return TEXT("conversion cleanup or archive");
        if(Combat && !Push) { Next(EStep::Done); return nullptr; }
        if(Push)
        {
            auto Carry=BeforeGate;
            Carry.HP=Carry.MaxHP(); Carry.Ammo=Carry.MaxAmmo(); Carry.Claimed=false;
            Carry.Frags=Carry.Shots=Carry.WeakHits=Carry.DamageDone=Carry.DamageTaken=Carry.Rescues=0;
            Carry.Earned=Carry.FieldSpent=Carry.ShopSpent=Carry.Downs=0;
            Carry.Output={};
            Carry.BladeKills=Carry.AirCritKills=Carry.PrecisionKills=Carry.HeatKills=Carry.SkillFeats=Carry.TraitFeats=0;
            if(R.ChoiceBits || R.Elapsed || !FVMKit::StaticStruct()->CompareScriptStruct(&P.Kit,&Carry,0))
                return TEXT("push changed the build or retained prior sector stats");
            if(!Combat && !Restore(S,P,true)) return TEXT("pushed checkpoint reload");
            ++World;
            Leg=1;
            Kills=BossMask=0;
            return Entry(S,P);
        }
        if(Plan+1==int(UE_ARRAY_COUNT(Plans))) { Next(EStep::Done); return nullptr; }
        ++Plan;
        World=Kills=BossMask=Credits=XP=Points=0;
        Leg=1;
        S.Profile=NewObject<UVMProfile>(&S);
        S.History.Reset();
        const int Serial=R.Serial;
        S.Run=FVMRun();
        S.Run.Serial=Serial;
        S.EnterBase();
        Next(EStep::Launch);
        return nullptr;
    }

    const TCHAR* Tick(AVMState& S,float Dt)
    {
        if(++Frames>(Deep?18000:Combat?10800:1200)) return TEXT("step timeout");
        if(S.GetNetMode()!=NM_Standalone) return TEXT("solo test required");
        auto Team=S.Team();
        if(Team.Num()!=1) return nullptr;
        auto& P=*Team[0];
        auto* PC=Cast<APlayerController>(P.GetController());
        if(!PC || !P.State || !P.Eye || !P.SawTitle) return nullptr;
        P.Auto=true;
        auto& R=S.Run;
        if(R.Stage==VM::Lost)
        {
            if(Deep && Step==EStep::Fight) Defense(P,true);
            return TEXT("squad wipe");
        }
        if(P.LastRoom!=R.Serial || P.LastStage!=R.Stage) return nullptr;
        if(Deep && (Step==EStep::Chest || Step==EStep::Gate || Step==EStep::Exit) && R.Elapsed!=CombatEnd)
            return TEXT("threat rose while shopping");
        switch(Step)
        {
        case EStep::Roster:
            if(P.Screen==VM::Title)
            {
                P.Choose(0);
                if(Combat) FParse::Value(FCommandLine::Get(),TEXT("VMJunctionProbe="),Diversion);
                if(Combat && FParse::Value(FCommandLine::Get(),TEXT("VMConversionProbe="),Conversion.Request) &&
                    (Conversion.Request<VMConversion::Stock || Conversion.Request>VMConversion::Delay))
                    return TEXT("invalid conversion probe");
                P.Binds=VM::Defaults();
                UE_LOG(LogTemp,Display,TEXT("VM CAMPAIGN START mode=%s seed=%d"),Mode(),Seed);
            }
            if(!Combat) { Next(EStep::Launch); break; }
            if(!At(S,P,*PC,0,Dt)) break;
            P.Interact(); P.Choose(Links?0:1);
            if(P.Kit.Op!=(Links?0:1)) return TEXT("operator selection");
            Next(EStep::Armory);
            break;
        case EStep::Armory:
            if(!At(S,P,*PC,1,Dt)) break;
            P.Interact(); P.Choose(0); P.Choose(0); P.Menu(VM::None);
            if(P.Kit.Gun!=0 || P.Kit.Power!=(Links?0:7)) return TEXT("equip starter pulse rifle");
            if(Links && (P.Kit.Blade!=0 || P.Kit.Alt || P.Kit.Trait || VMLink::Mask(P.Kit)))
                return TEXT("plain Vanguard loadout");
            Next(EStep::Launch);
            break;
        case EStep::Launch:
            if(!At(S,P,*PC,3,Dt)) break;
            P.Interact(); P.Choose(0);
            return Entry(S,P);
        case EStep::Fight:
            if(Deep && Boss() && !S.Foes.IsEmpty())
            {
                if(BossStart==INDEX_NONE && S.Foes[0].HP>0) BossStart=Frames;
                if(BossStart>0 && S.Foes[0].HP<=0)
                {
                    UE_LOG(LogTemp,Display,TEXT("VM DEEP BOSS world=%d leg=%d hp=%.0f seconds=%.1f"),World,Leg,S.Foes[0].MaxHP,(Frames-BossStart)*Dt);
                    BossStart=0;
                }
            }
            if(R.Stage!=VM::Fight) return Cleared(S,P,*PC);
            if(!Combat) { FastFight(S,P); break; }
            if(Deep && Frames%1800==0)
                UE_LOG(LogTemp,Display,TEXT("VM DEEP FIGHT world=%d leg=%d pos=%s step=%d progress=%.2f band=%d hp=%.0f shots=%d remaining=%d"),
                    World,Leg,*P.GetActorLocation().ToString(),R.ObjectiveStep,R.Charge,R.WaveBand,P.Kit.HP,P.Kit.Shots,R.Remaining);
            if(!R.WaveBand && (S.SpawnIndex || !S.Foes.IsEmpty()))
                return TEXT("hostiles before leaving spawn");
            // The deeper builds can earn guard from awakened relics, surges and class effects.
            if(Deep && P.Guard>8.501f) return TEXT("guard outside combat limits");
            if(!Deep && Frames*Dt>2.f && P.Guard>(ShieldRelic?3.f:.35f))
            {
                // The reload and campaign ticks can run one frame apart. Only
                // accept the remaining guard from a real Bastion activation.
                const float Age=S.RunClock-(P.CrownUntil-VMCrown::Info(VMCrown::Bastion).Cooldown);
                if(VMCrown::Active(S)!=VMCrown::Bastion || P.CrownSerial!=R.Serial ||
                    P.CrownReceipt!=VMCrown::Bastion || !P.CrownBursts || Age< -Dt ||
                    P.Guard>1.6f || P.Guard+Age>1.6f+Dt+.001f)
                    return TEXT("unexpected protection");
            }
            if(!Deep && Leg==1 && P.Kit.DamageTaken==0 && R.Elapsed>45)
                return TEXT("opening wave never wounded the pilot");
            if(S.SpawnIndex!=Arrivals)
            {
                if(S.SpawnIndex!=Arrivals+1 || R.Countdown>0 || (Arrivals>0 && (Frames-LastSpawnFrame)*Dt<.30f))
                    return TEXT("skipped or accelerated wave");
                LastSpawnFrame=Frames;
                ++Arrivals;
            }
            if(Diversion>=0 && VMJunction::Site(R) && !VisitedJunction)
            {
                const FVector At=VMJunction::Location(S);
                const FVector Toward=At-P.GetActorLocation();
                PC->SetControlRotation((At+FVector(0,0,119)-P.Origin()).Rotation());
                P.View(Dt,0,0);
                if(Toward.Size2D()>198 || P.Focus()!=VMJunction::FocusId)
                {
                    P.AddMovementInput(Toward.GetSafeNormal2D());
                    break;
                }
                P.Interact();
                if(P.Screen!=VM::Junction) return TEXT("junction inaccessible");
                if(Diversion==VMJunction::Bypass) P.Menu(VM::None);
                else P.Choose(Diversion-1);
                if(P.Screen!=VM::None || R.Junction!=Diversion || S.Profile->Checkpoint.Junction!=Diversion)
                    return TEXT("junction commitment");
                VisitedJunction=true;
            }
            if(Diversion>=0 && Leg==3)
            {
                if(VMJunction::Protected(P)) InField+=Dt;
                Strikes=FMath::Max(Strikes,R.GridStrike);
            }
            if(Conversion.Enabled()) Conversion.Seconds+=Dt;
            VMCampaignPilot(&S,&P,PC,Dt,Conversion.BankAims);
            break;
        case EStep::Chest:
            if(At(S,P,*PC,0,Dt)) return Claim(S,P);
            break;
        case EStep::Gate:
            if(R.Stage!=VM::Gate || (Depot() && !At(S,P,*PC,0,Dt))) break;
            return CheckGate(S,P);
        case EStep::Exit:
            if(At(S,P,*PC,2,Dt)) return Leave(S,P);
            break;
        case EStep::Done: break;
        }
        return nullptr;
    }
};
}

void VMCampaignTest(AVMState* S,float Dt)
{
    using namespace VMCampaign;
    static FTest Test;
    if(!Test.Seed) FParse::Value(FCommandLine::Get(),TEXT("VMSeed="),Test.Seed);
    const TCHAR* Error=Test.Seed>0?Test.Tick(*S,Dt):TEXT("supply a positive VMSeed");
    if(!Error && Test.Step!=EStep::Done) return;
    const auto Memory=FPlatformMemory::GetStats();
    UE_LOG(LogTemp,Display,TEXT("VM TEST process peak working set %.0f MiB, peak commit %.0f MiB"),
        Memory.PeakUsedPhysical/1048576.,Memory.PeakUsedVirtual/1048576.);
    if(Test.Deep && (!Error || FCString::Strcmp(Error,TEXT("squad wipe"))==0))
    {
        UE_LOG(LogTemp,Display,TEXT("VM DEEP END result=%s invested=%d rooms=%d world=%d leg=%d seconds=%d"),
            Error?TEXT("wipe"):TEXT("extract"),int(Test.Invest),Test.Rooms,Test.World,Test.Leg,S->Run.PriorSeconds+S->Run.Elapsed);
        if(Error)
        {
            S->Test=false;
            FPlatformMisc::RequestExitWithStatus(false,0);
            return;
        }
    }
    if((Test.HardProbe || Test.MediumProbe) && Error && FCString::Strcmp(Error,TEXT("squad wipe"))==0)
    {
        UE_LOG(LogTemp,Display,TEXT("VM %s PROBE wipe seed=%d leg=%d rooms=%d kills=%d remaining=%d"),
            Test.HardProbe?TEXT("HARD"):TEXT("MEDIUM"),Test.Seed,Test.Leg,Test.Rooms,S->Run.Kills,S->Run.Remaining);
        S->Test=false;
        FPlatformMisc::RequestExitWithStatus(false,0);
        return;
    }
    if(Error)
    {
        auto Team=S->Team();
        auto* P=Team.IsEmpty()?nullptr:Team[0];
        UE_LOG(LogTemp,Error,TEXT("VM CAMPAIGN FAIL mode=%s seed=%d gates=%s world=%d leg=%d step=%d stage=%d expected=%d spawned=%d remaining=%d position=%s hp=%.1f shots=%d reason=%s"),
            Test.Mode(),Test.Seed,Test.Gates(),Test.World,Test.Leg,int(Test.Step),S->Run.Stage,Test.Enemies,S->SpawnIndex,
            S->Run.Remaining,P?*P->GetActorLocation().ToString():TEXT("none"),P?P->Kit.HP:0.f,P?P->Kit.Shots:0,Error);
    }
    else
    {
        UE_LOG(LogTemp,Display,TEXT("VM CAMPAIGN RELOADS count=%d"),Test.Reloads);
        UE_LOG(LogTemp,Display,TEXT("VM CAMPAIGN COMPLETE mode=%s seed=%d routes=%d rooms=%d errors=0"),
            Test.Mode(),Test.Seed,Test.Plan+1,Test.Rooms);
    }
    S->Test=false;
    FPlatformMisc::RequestExitWithStatus(false,Error?2:0);
}
#endif // !UE_BUILD_SHIPPING
