#include "VMCheckpoint.h"
#include "VMAwaken.h"
#include "VMEvolution.h"
#include "VMEcho.h"
#include "VMJunction.h"
#include "VMGame.h"
#include "VMArchive.h"
#include "VMBuild.h"
#include "VMSurge.h"
#include "HAL/PlatformFile.h"
#include "HAL/PlatformFileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Crc.h"
#if !UE_BUILD_SHIPPING
#include "Misc/FileHelper.h"
#endif
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"

namespace VMCheckpoint
{
namespace
{
// v0 = the original unwrapped GVAS. v1 keeps Unreal's tagged properties
// inside a fixed little-endian envelope. Reject future schemas before UE
// sees the payload, even when an older, readable backup is present.
constexpr uint32 Magic=0x50434D56; // VMCP
// v2 added expedition stakes. v3 records the encounter rules so a v2
// game cannot reroll the layout or erase the choice on its next save.
// v4 adds item rolls, alternate abilities and the revised starter masks.
// v5 persists a host itinerary and independent discovery for each pilot.
// v6 adds a permanent-for-this-run choice to each pilot's kit.
// v7 stores each pilot's awakened relic. The encounter schedule stays unchanged.
// Older builds reject mastered trees. Keep them from treating a newer
// save as corruption and silently loading an earlier autosave.
constexpr uint32 Version=8;
constexpr int32 HeaderSize=16;
constexpr int32 MaxBytes=4*1024*1024;

bool ValidId(const FString& Id)
{
    if(Id==TEXT("Captain")) return true;
    FGuid Value;
    return FGuid::ParseExact(Id,EGuidFormats::Digits,Value) && Value.IsValid() &&
        Value.ToString(EGuidFormats::Digits)==Id;
}

bool ValidKit(const FVMKit& K)
{
    auto Factor=[](float N){return N>0 && N<=1000;};
    for(int Count:{K.BladeKills,K.AirCritKills,K.PrecisionKills,K.HeatKills,K.SkillFeats,K.TraitFeats})
        if(Count<0 || Count>1000000) return false;
    if(!K.Output.Valid(K.DamageDone) || !VMAwaken::Valid(K) || !VMRedline::Valid(K)) return false;
    return K.Conversion>=0 && K.Conversion<=3 && VMEcho::Valid(K) && VMBuild::Valid(K) && !(K.FoundUpgrades>>VMArchive::UpgradeCount) &&
        !(K.Relics>>UE_ARRAY_COUNT(VM::Artifacts)) && K.StockStop>=0 && K.StockStop<=72 && K.StockStop%4==0 &&
        K.StockSold>=0 && K.StockSold<64 && (!K.StockSold || K.StockStop) &&
        !(K.StockFallback&~K.StockSold) &&
        K.TacticalTrim>=0 && K.TacticalTrim<=FVMKit::MaxTrim &&
        VMSurge::Valid(K.Surges) && K.Op>=0 && K.Op<int32(UE_ARRAY_COUNT(VM::Ops)) &&
        (K.Alt==0 || K.Alt==1) && (K.Trait==0 || K.Trait==1) &&
        K.GunRoll.Valid(VMGear::Firearm,K.Gun) && (!K.GunRoll.Level || K.GunRoll.Level==K.Tier) &&
        K.BladeRoll.Valid(VMGear::Melee,K.Blade) && K.PowerRoll.Valid(VMGear::Ordnance,K.Power) &&
        K.Gun>=0 && K.Gun<int32(UE_ARRAY_COUNT(VM::Guns)) &&
        K.Mod>=0 && K.Mod<int32(UE_ARRAY_COUNT(VM::Prefix)) &&
        K.Blade>=0 && K.Blade<int32(UE_ARRAY_COUNT(VM::Blades)) &&
        K.Power>=0 && K.Power<int32(UE_ARRAY_COUNT(VM::Powers)) &&
        K.Coat>=0 && K.Coat<int32(UE_ARRAY_COUNT(VM::Coats)) &&
        K.Perk>=-1 && K.Perk<int32(UE_ARRAY_COUNT(VM::Augments)) &&
        VMEvolution::Valid(K) &&
        K.Ammo>=0 && K.Ammo<=100000 && K.Money>=0 && K.Money<=100000000 &&
        K.Vitality>=0 && K.Vitality<=100000 && K.Tier>=0 && K.Tier<=1000 &&
        K.HP>=0 && K.HP<=100000 && Factor(K.Damage) && Factor(K.Mag) &&
        Factor(K.Handling) && Factor(K.Loading) && Factor(K.Cycle) && Factor(K.Payload);
}

bool Valid(const UVMProfile& P)
{
    const auto& A=P.Account;
    auto Progress=[](const FVMRun& R)
    {
        if((R.Visited&~VMTravel::Mask) || (R.Conquered&~R.Visited)) return false;
        if(R.VisitVersion>=7)
        {
            if(!VMTravel::Valid(R.Itinerary) || R.Itinerary!=VMTravel::Roll(R.Seed)) return false;
        }
        else if(R.Itinerary) return false;
        return VMJunction::Valid(R) && VMArchive::Valid(R) && R.Pushes>=0 && R.Pushes<=5 && R.ClearMask>=0 && R.ClearMask<64 &&
            R.Stake>=0 && R.Stake<=35 && R.PriorKills>=0 && R.PriorKills<=100000000 &&
            R.PriorSeconds>=0 && R.PriorSeconds<=100000000;
    };
    const auto& C=P.Checkpoint;
    if(!Progress(A) || A.VisitVersion<0 || A.VisitVersion>FVMRun::CurrentVisit ||
        C.VisitVersion<0 || C.VisitVersion>FVMRun::CurrentVisit) return false;
    if(A.Furthest<0 || A.Furthest>=6 || A.NextWorld<0 || A.NextWorld>=6 ||
        A.Serial<0 || A.Serial>1000000000 || A.XP<0 || A.XP>1000000000 ||
        A.Points<0 || A.Points>1000000000 || (A.GunMask&9)!=9 ||
        (A.BladeMask&3)!=3 || (A.PowerMask&129)!=129 || (A.Unlocked&3)!=3 ||
        (A.Mastery&~16383) || (A.Tactics&~A.Mastery) || (A.Passives&~16383) ||
        P.Debriefs.Num()>7 || P.Crew.Num()>4 || P.Crew.Num()!=P.Kits.Num() ||
        (!P.Timers.IsEmpty() && P.Timers.Num()!=P.Crew.Num()) || P.Field.Num()>256 ||
        !ValidKit(P.Inventory)) return false;
    for(const auto& D:P.Debriefs)
    {
        if(D.Loadouts.Num()>4 || D.Summary.Len()>512 || D.Difficulty.Len()>512) return false;
        for(const auto& O:D.Loadouts) if(O.Highlight.Len()>256) return false;
    }
    for(const auto& Pair:P.Finishes)
        if(!ValidId(Pair.Key) || !A.OwnsFinish(Pair.Value)) return false;
    for(int32 I=0;I<P.Crew.Num();++I)
        if(!ValidId(P.Crew[I]) || P.Crew.IndexOfByKey(P.Crew[I])!=I || !ValidKit(P.Kits[I])) return false;
    for(const auto& T:P.Timers)
        if(T.ContainsNaN() || T.GetMin()<0 || T.GetMax()>3600) return false;
    TSet<int32> Seen;
    for(const auto& D:P.Field)
    {
        if(D.ID<=0 || D.ID>1000000000 || Seen.Contains(D.ID) || D.Pos.ContainsNaN() ||
            !D.Roll.Valid(D.Gun>=0?VMGear::Firearm:D.Blade>=0?VMGear::Melee:VMGear::Ordnance,
                D.Gun>=0?D.Gun:D.Blade>=0?D.Blade:D.Power) ||
            (D.Gun>=0 && D.Roll.Level && D.Tier!=D.Roll.Level) ||
            D.Pos.GetAbsMax()>1000000 || D.Gun< -1 || D.Gun>=int32(UE_ARRAY_COUNT(VM::Guns)) ||
            D.Mod<0 || D.Mod>=int32(UE_ARRAY_COUNT(VM::Prefix)) ||
            D.Blade< -1 || D.Blade>=int32(UE_ARRAY_COUNT(VM::Blades)) ||
            D.Power< -1 || D.Power>=int32(UE_ARRAY_COUNT(VM::Powers)) ||
            D.Ammo<0 || D.Ammo>100000 || D.Tier<0 || D.Tier>1000 || D.Cost<0 ||
            D.Upgrade< -1 || D.Upgrade>=VMArchive::UpgradeCount ||
            int(D.Gun>=0)+int(D.Blade>=0)+int(D.Power>=0)+int(D.Cost>0)+int(D.Upgrade>=0)!=1) return false;
        Seen.Add(D.ID);
    }
    if(!A.CanResume) return true;
    if(C.Junction && (C.GridTime!=-1 || C.GridStrike || C.GridPoint!=FVector::ZeroVector)) return false;
    if(!Progress(C) || C.VisitVersion!=A.VisitVersion || C.Itinerary!=A.Itinerary ||
        (C.Branched() && C.Seed!=A.Seed) ||
        C.Pushes>C.World || C.Stake!=C.Pushes*(C.Pushes+2) ||
        C.Stake!=A.Stake || C.Pushes!=A.Pushes) return false;
    if(C.World<0 || C.World>=6 || C.Leg<1 || C.Leg>C.RoomCount() || C.Route<0 || C.Route>4 ||
        (C.Stage!=VM::Gate && C.Stage!=VM::Fight) || C.Kills<0 || C.Kills>1000000000 ||
        C.Elapsed<0 || C.Elapsed>1000000000 || !FMath::IsFinite(C.Charge) ||
        C.ObjectiveStep<0 || C.ObjectiveStep>32) return false;
    // Early solo profiles used Inventory. Sector transfers intentionally
    // carry no cooldowns and have a new destination in Account.
    if(P.Crew.IsEmpty()) return A.SavedCount<=1 && A.SavedCount>=0;
    return P.Crew.Contains(TEXT("Captain")) && A.SavedCount==P.Crew.Num() &&
        A.SavedWorld==C.World && A.SavedLeg==C.Leg &&
        (P.Timers.Num()==P.Crew.Num() || (C.Leg==1 && C.Stage==VM::Fight));
}

bool Encode(UVMProfile* Profile,TArray<uint8>& Bytes)
{
    TArray<uint8> Data;
    if(!Valid(*Profile) || !UGameplayStatics::SaveGameToMemory(Profile,Data) ||
        Data.IsEmpty() || Data.Num()>MaxBytes-HeaderSize) return false;
    FMemoryWriter Writer(Bytes,true);
    uint32 Tag=Magic,Schema=Version,Size=Data.Num(),Crc=FCrc::MemCrc32(Data.GetData(),Data.Num());
    Writer << Tag << Schema << Size << Crc;
    Writer.Serialize(Data.GetData(),Data.Num());
    return !Writer.IsError();
}

enum class EStatus { Missing, Good, Damaged, Newer, Unreadable };

EStatus Decode(TArray<uint8>& Bytes,UVMProfile*& Out)
{
    if(Bytes.Num()<8) return EStatus::Damaged;
    FMemoryReader Header(Bytes,true);
    uint32 Tag=0,Schema=0,Size=0,Crc=0;
    Header << Tag << Schema;
    if(Tag==Magic)
    {
        if(Schema>Version) return EStatus::Newer;
        if(Schema<1 || Bytes.Num()<=HeaderSize) return EStatus::Damaged;
        Header << Size << Crc;
        if(Size!=uint32(Bytes.Num()-HeaderSize) || Crc!=FCrc::MemCrc32(Bytes.GetData()+HeaderSize,Size))
            return EStatus::Damaged;
        Bytes.RemoveAt(0,HeaderSize,EAllowShrinking::No);
    }

    // v0 has no checksum. Require a complete UE5 profile header and end
    // tag, then check the archive itself. LoadGameFromMemory alone can
    // return a partially initialized UObject after a read error.
    constexpr ANSICHAR ClassName[]="/Script/Voidmarch.VMProfile";
    constexpr uint8 EndTag[]={5,0,0,0,'N','o','n','e',0,0,0,0,0};
    if(Bytes.Num()<64 || FMemory::Memcmp(Bytes.GetData(),"GVAS",4)!=0 ||
        FMemory::Memcmp(Bytes.GetData()+Bytes.Num()-sizeof(EndTag),EndTag,sizeof(EndTag))!=0)
        return EStatus::Damaged;
    // Bound variable-length header fields before StripSaveGameHeader
    // allocates the engine branch, optimized GUID table and class string.
    // UE5 GVAS v3 has 26 fixed bytes before the branch length.
    FMemoryReader Probe(Bytes,true);
    Probe.Seek(4);
    uint32 Format=0,Branch=0,Encoding=0,Count=0,NameSize=0;
    Probe << Format;
    if(Format>3) return EStatus::Newer;
    Probe.Seek(26);
    Probe << Branch;
    if(Format!=3 || Branch>1024 || 38+Branch>uint32(Bytes.Num())) return EStatus::Damaged;
    Probe.Seek(30+Branch);
    Probe << Encoding << Count;
    if(Encoding!=3 || Count>4096 || Probe.Tell()+20*Count+4+int64(sizeof(ClassName))>Bytes.Num())
        return EStatus::Damaged;
    Probe.Seek(Probe.Tell()+20*Count);
    Probe << NameSize;
    if(NameSize!=sizeof(ClassName) || FMemory::Memcmp(Bytes.GetData()+Probe.Tell(),ClassName,sizeof(ClassName))!=0)
        return EStatus::Damaged;
    FMemoryReader Reader=UGameplayStatics::StripSaveGameHeader(Bytes);
    if(Reader.IsError() || Reader.Tell()!=Probe.Tell()+int64(sizeof(ClassName))) return EStatus::Damaged;
    Reader.ArMaxSerializeSize=Bytes.Num();
    auto* Candidate=NewObject<UVMProfile>();
    FObjectAndNameAsStringProxyArchive Ar(Reader,false);
    Candidate->Serialize(Ar);
    if(Ar.IsError() || Reader.IsError() || Reader.Tell()!=Bytes.Num()) return EStatus::Damaged;
    Candidate->Migrate();
    auto& Account=Candidate->Account;
    if(Tag!=Magic || Schema<4)
    {
        // Tagged archives can omit properties equal to their original
        // defaults. Never revoke original starts when upgrading a profile.
        Account.Unlocked|=31; Account.GunMask|=63;
        Account.BladeMask|=7; Account.PowerMask|=135;
    }
    // A suspended expedition keeps its original encounters across upgrades.
    // Schema 2 already has valid stake and first-clear data.
    if(Tag!=Magic || Schema<3)
        Account.VisitVersion=Candidate->Checkpoint.VisitVersion=0;
    if(Tag!=Magic || Schema==1)
    {
        // On the old route, reaching a planet meant extracting from all
        // earlier ones. Keep suspended sector transfers without new debt.
        if(Account.Furthest<0 || Account.Furthest>5) return EStatus::Damaged;
        const int32 Previous=Account.Furthest;
        Account.ClearMask=(1<<Previous)-1;
        Account.Furthest=FMath::Max(2,Previous);
        Account.NextWorld=0;
        if(Account.CanResume)
        {
            auto& C=Candidate->Checkpoint;
            if(C.World<0 || C.World>5) return EStatus::Damaged;
            Account.Furthest=FMath::Max(Account.Furthest,C.World);
            if((C.Departure() && !C.ShortVisit()) || (C.FinalBoss() && C.Stage==VM::Gate))
            {
                Account.Furthest=FMath::Max(Account.Furthest,FMath::Min(5,C.World+1));
                Account.ClearMask|=1<<C.World;
            }
            C.Furthest=Account.Furthest;
            C.ClearMask=Account.ClearMask;
            C.NextWorld=0;
        }
    }
    if(Tag!=Magic || Schema<5)
    {
        // In the old linear itinerary the clear bits also identify the planets.
        // Do not infer a visit from a preview or the free starting depths.
        Account.Conquered=Account.Visited=Account.ClearMask;
        const int32 Saved=Candidate->Checkpoint.World;
        if(Account.CanResume && Saved>=0 && Saved<6) Account.Visited|=1<<Saved;
    }
    if(Tag!=Magic || Schema<7)
    {
        // Existing relics keep their passives until the pilot chooses one at a gate.
        Candidate->Inventory.Awakened=0;
        for(auto& K:Candidate->Kits) K.Awakened=0;
    }
    if(!Valid(*Candidate)) return EStatus::Damaged;
    VMArchive::Restore(Account);
    if(Account.CanResume)
    {
        // Recover finds carried by a suspended older build. An unlocked
        // roster, account level or historical roll seed proves no finds.
        if(Candidate->Kits.IsEmpty()) VMArchive::Observe(Account,Candidate->Inventory);
        const int32 Captain=Candidate->Crew.IndexOfByKey(TEXT("Captain"));
        if(Candidate->Kits.IsValidIndex(Captain)) VMArchive::Observe(Account,Candidate->Kits[Captain]);
    }
    Out=Candidate;
    return EStatus::Good;
}

IPlatformFile& Files(){return FPlatformFileManager::Get().GetPlatformFile();}

EStatus Read(const FString& Path,UVMProfile*& Out)
{
    Out=nullptr;
    if(!Files().FileExists(*Path)) return EStatus::Missing;
    TUniquePtr<IFileHandle> Stream(Files().OpenRead(*Path));
    if(!Stream) return EStatus::Unreadable;
    const int64 Length=Stream->Size();
    if(Length<=0 || Length>MaxBytes) return EStatus::Damaged;
    TArray<uint8> Bytes;
    Bytes.SetNumUninitialized(int32(Length));
    if(!Stream->Read(Bytes.GetData(),Length)) return EStatus::Unreadable;
    return Decode(Bytes,Out);
}

bool WriteVerified(const FString& Path,const TArray<uint8>& Data)
{
    TUniquePtr<IFileHandle> Stream(Files().OpenWrite(*Path));
    if(!Stream || !Stream->Write(Data.GetData(),Data.Num()) || !Stream->Flush(true)) return false;
    Stream.Reset();
    UVMProfile* Check=nullptr;
    return Read(Path,Check)==EStatus::Good;
}

struct FSlot
{
    FString Main;
    FString Backup;
    FString Temp;

    explicit FSlot(const FString& Path)
        :Main(Path),Backup(Path+TEXT(".bak")),Temp(Path+TEXT(".tmp")) {}

    UVMProfile* Inspect(FString& Notice,bool& Writable,bool& HasMain,bool& HasBackup) const
    {
        UVMProfile *Current=nullptr,*Previous=nullptr;
        const auto A=Read(Main,Current),B=Read(Backup,Previous);
        HasMain=Current!=nullptr;
        HasBackup=Previous!=nullptr;
        Writable=false;
        Notice.Reset();
        if(A==EStatus::Newer || B==EStatus::Newer)
            Notice=Previous?TEXT("Newer save. Backup loaded read-only. Update the game."):
                TEXT("Newer save detected. Update the game. Saving disabled.");
        else if(A==EStatus::Unreadable || B==EStatus::Unreadable)
            Notice=TEXT("Cannot read save files. Check access and restart. Saving disabled.");
        else if(!Current && !Previous && (A!=EStatus::Missing || B!=EStatus::Missing))
            Notice=TEXT("Save damaged. Restore a copy and restart. Saving disabled.");
        else
        {
            Writable=true;
            if(!Current && Previous)
                Notice=A==EStatus::Damaged?TEXT("Save damaged. Recovered the previous checkpoint."):
                    TEXT("Save interrupted. Recovered the previous checkpoint.");
            else if(Files().FileExists(*Temp))
                Notice=Current?TEXT("Save interrupted. Loaded the last completed save."):
                    TEXT("First save interrupted. No completed checkpoint found.");
        }
        return Current?Current:Previous;
    }

    UVMProfile* Load(FString& Notice) const
    {
        bool Writable,HasMain,HasBackup;
        return Inspect(Notice,Writable,HasMain,HasBackup);
    }

    bool Save(UVMProfile* Profile,FString& Notice) const
    {
        bool Writable,HasMain,HasBackup;
        FString Reason;
        Inspect(Reason,Writable,HasMain,HasBackup);
        if(!Writable){ Notice=Reason; return false; }

        TArray<uint8> Data;
        if(!Encode(Profile,Data))
        {
            Notice=TEXT("Checkpoint failed validation. Previous save kept.");
            return false;
        }
        Notice=TEXT("Save failed. Check disk space and folder access.");
        if(!Files().CreateDirectoryTree(*FPaths::GetPath(Main)) || !WriteVerified(Temp,Data)) return false;

        // Rename within the same directory. The verified primary remains
        // intact while pruning a stale backup. From the first rename until
        // promotion, Backup alone is authoritative. Never rotate damaged
        // bytes over it, even on the first autosave after recovery.
        if(HasMain)
        {
            if(Files().FileExists(*Backup) && !Files().DeleteFile(*Backup)) return false;
            if(!Files().MoveFile(*Backup,*Main)) return false;
        }
        else if(HasBackup)
        {
            if(Files().FileExists(*Main))
            {
                const FString Rejected=Main+TEXT(".damaged-")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
                if(!Files().MoveFile(*Rejected,*Main)) return false;
            }
        }
        else if(!WriteVerified(Backup,Data)) return false; // Protect even the first save.
        if(!Files().MoveFile(*Main,*Temp)) return false;
        Notice.Reset();
        return true;
    }
};

FSlot GameSlot(){return FSlot(FPaths::ProjectSavedDir()/TEXT("SaveGames/Voidmarch_1.sav"));}
}

UVMProfile* Load(FString& Notice){return GameSlot().Load(Notice);}
bool Save(UVMProfile* Profile,FString& Notice){return GameSlot().Save(Profile,Notice);}

#if !UE_BUILD_SHIPPING
bool Test()
{
    // No test writes to GameSlot, even when run without -UserDir.
    const FString Dir=FPaths::ProjectSavedDir()/TEXT("CheckpointTests")/FGuid::NewGuid().ToString(EGuidFormats::Digits);
    const FSlot Slot(Dir/TEXT("Test.sav"));
    FString Notice;
    if(Slot.Load(Notice) || !Notice.IsEmpty()) return false;
    auto* P=NewObject<UVMProfile>();
    auto& A=P->Account;
    A.CanResume=true; A.SavedCount=2; A.SavedWorld=A.World=1;
    A.Stage=VM::Gate; A.SavedLeg=A.Leg=5; A.Route=4; A.Seed=481537;
    A.VisitVersion=1; A.ClearMask=1;
    P->Checkpoint=A;
    P->Crew={TEXT("00000000000000000000000000000001"),TEXT("Captain")};
    P->Kits.SetNum(2);
    P->Kits[0].Gun=2; P->Kits[0].Ammo=3; P->Kits[1].Money=137;
    P->Timers={FVector(12,8,4),FVector(2,3,1)};
    auto& D=P->Field.AddDefaulted_GetRef();
    D.ID=73; D.Gun=1; D.Ammo=5;
    FRandomStream RNG(273906);
    D.Tier=3;
    D.Roll=FVMRoll::Make(RNG,VMGear::Firearm,1,3);
    P->Kits[0].BladeRoll=FVMRoll::Make(RNG,VMGear::Melee,0,4);
    P->Kits[0].PowerRoll=FVMRoll::Make(RNG,VMGear::Ordnance,0,5);
    P->Kits[0].Trait=P->Kits[0].Alt=1;
    P->Kits[0].Redline=VMRedline::Rimeburst;
    P->Kits[0].RedlineStop=2;
    P->Kits[0].RedlinePrior=VMRedline::LastEmber;
    P->Kits[0].RedlineActive=true;
    P->Kits[0].RedlineRevision=3;
    P->Kits[0].StockStop=4;
    P->Kits[0].StockSold=17;
    P->Kits[0].TacticalTrim=10;
    P->Kits[0].Surges=3;
    P->Kits[0].Growth.Init(0,VMBuild::Class+1);
    P->Kits[0].Growth[0]=11;
    P->Kits[0].Insights=5;
    P->Kits[0].EchoBank=0x28005;
    P->Kits[0].Conversion=3;
    A.SeenConversions=10;
    P->Kits[0].Echoes=0x28001;
    A.SeenEchoes=0x28005;
    P->Kits[0].Pace=6;
    P->Kits[0].SurgeBank=11;
    P->Kits[0].FoundUpgrades=1<<7;
    // Captain is slot 1. Only the captain's own discoveries can be
    // reconstructed from a resumed crew's equipment.
    P->Kits[1].FoundUpgrades=1<<5;
    // A save taken on the same frame as a cast must not bank protection.
    P->Kits[1].Shield(50);
    if(P->Kits[1].Barrier!=50) return false;
    P->Kits[1].SkillFeats=6;
    P->Kits[1].TraitFeats=11;
    A.SeenRelics=32;
    A.SeenSurges=1<<3;
    A.Passives=A.Mastery=A.Tactics=1;
    auto Check=[&](int32 Points,bool Warning){
        auto* Copy=Slot.Load(Notice);
        return Copy && Notice.IsEmpty()!=Warning && Copy->Crew==P->Crew &&
            Copy->Kits.Num()==2 && Copy->Kits[0].Gun==2 && Copy->Kits[0].Ammo==3 &&
            !Copy->Kits[1].Barrier && !Copy->Kits[1].BarrierSeconds && !Copy->Kits[1].BarrierTime &&
            Copy->Kits[0].Redline==VMRedline::Rimeburst && Copy->Kits[0].RedlineStop==2 &&
            Copy->Kits[0].RedlinePrior==VMRedline::LastEmber && Copy->Kits[0].Overclocked() &&
            Copy->Kits[0].RedlineRevision==3 && Copy->Kits[0].ShieldLimit()==25 && !Copy->Kits[1].Redline &&
            Copy->Kits[1].Money==137 && Copy->Timers==P->Timers &&
            Copy->Account.Points==Points && Copy->Checkpoint.World==1 &&
            Copy->Account.VisitVersion==1 && Copy->Checkpoint.VisitVersion==1 &&
            Copy->Checkpoint.Stage==VM::Gate && Copy->Checkpoint.Leg==5 &&
            Copy->Field.Num()==1 && Copy->Field[0].ID==73 && Copy->Field[0].Ammo==5 &&
            Copy->Field[0].Roll==D.Roll && Copy->Kits[0].PowerRoll==P->Kits[0].PowerRoll &&
            Copy->Kits[0].BladeRoll==P->Kits[0].BladeRoll && Copy->Kits[0].Alt && Copy->Account.Tactics==1 &&
            Copy->Kits[0].StockStop==4 && Copy->Kits[0].StockSold==17 && Copy->Kits[0].TacticalTrim==10 &&
            Copy->Kits[0].Trait && Copy->Kits[0].Surges==3 && Copy->Account.Passives==1 &&
            VMBuild::Has(Copy->Kits[0],0,3) && Copy->Kits[0].Insights==5 &&
            Copy->Kits[0].EchoBank==0x28005 && Copy->Kits[0].Echoes==0x28001 &&
            Copy->Kits[0].Conversion==3 && Copy->Account.SeenConversions==10 &&
            Copy->Account.SeenEchoes==0x28005 &&
            Copy->Kits[0].Pace==6 && Copy->Kits[0].SurgeBank==11 &&
            Copy->Kits[0].FoundUpgrades==(1<<7) && Copy->Account.SeenUpgrades==(1<<5) &&
            Copy->Kits[1].SkillFeats==6 && Copy->Kits[1].TraitFeats==11 &&
            Copy->Account.SeenRelics==32 && Copy->Account.SeenPowers==0 &&
            Copy->Account.SeenSurges==8 && Copy->Account.ChallengeRoster;
    };
    if(!Slot.Save(P,Notice) || !Check(0,false)) return false;
    A.Points=1;
    if(!Slot.Save(P,Notice) || !Check(1,false)) return false;
    A.Points=2;
    TArray<uint8> Data;
    if(!Encode(P,Data) || Data[4]!=Version) return false;
    // A returning squad may have different evolutions on the same operator.
    {
        const auto Kits=P->Kits;
        for(int I=0;I<2;++I)
        {
            auto& K=P->Kits[I];
            K.Op=0; K.Path=1; K.Rank=2+I; K.Evolution=I+1;
        }
        TArray<uint8> Evolved;
        UVMProfile* Restored=nullptr;
        if(!Encode(P,Evolved) || Decode(Evolved,Restored)!=EStatus::Good || Restored->Kits.Num()!=2 ||
            Restored->Kits[0].Evolution!=1 || Restored->Kits[1].Evolution!=2 ||
            Restored->Kits[0].Rank!=2 || Restored->Kits[1].Rank!=3) return false;
        P->Kits[0].Rank=1;
        if(Valid(*P)) return false;
        P->Kits[0].Rank=2;
        P->Kits[0].Evolution=3;
        if(Valid(*P)) return false;
        P->Kits=Kits;
    }
    {
        const auto Kits=P->Kits;
        auto& K=P->Kits[0];
        K.Growth[0]=(1<<0)|(1<<1)|(1<<3)|(1<<7)|(1<<8)|(1<<11)|(1<<14)|(1<<15)|(1<<18)|(3<<21)|(1<<23);
        TArray<uint8> Mastered;
        UVMProfile* Loaded=nullptr;
        if(!Encode(P,Mastered) || Decode(Mastered,Loaded)!=EStatus::Good || Loaded->Kits.Num()!=2 ||
            VMBuild::Mastery(Loaded->Kits[0],0)!=3 || VMBuild::Rank(Loaded->Kits[0],0)!=2 ||
            VMBuild::Mastery(Loaded->Kits[1],0)) return false;
        K.Growth[0]&=~(1<<18);
        if(Valid(*P)) return false;
        P->Kits=Kits;
    }
    // Relic ownership and awakening are personal, including the legacy solo kit.
    {
        const auto Kits=P->Kits;
        const auto Inventory=P->Inventory;
        P->Kits[0].Relics=1; P->Kits[0].Awakened=1;
        P->Kits[1].Relics=1<<11; P->Kits[1].Awakened=12;
        P->Inventory.Relics=17; P->Inventory.Awakened=5;
        TArray<uint8> Packed;
        if(!Encode(P,Packed)) return false;
        auto V6=Packed;
        V6[4]=6;
        UVMProfile* Restored=nullptr;
        if(Decode(Packed,Restored)!=EStatus::Good || Restored->Kits.Num()!=2 ||
            Restored->Kits[0].Awakened!=1 || Restored->Kits[1].Awakened!=12 ||
            Restored->Inventory.Awakened!=5) return false;
        if(Decode(V6,Restored)!=EStatus::Good || Restored->Kits.Num()!=2 ||
            Restored->Kits[0].Awakened || Restored->Kits[1].Awakened || Restored->Inventory.Awakened ||
            Restored->Kits[0].Relics!=1 || Restored->Kits[1].Relics!=(1<<11) || Restored->Inventory.Relics!=17)
            return false;
        P->Kits[0].Awakened=12;
        if(Valid(*P)) return false; // The captain owns this relic, the guest does not.
        P->Kits=Kits;
        P->Inventory.Awakened=13;
        if(Valid(*P)) return false;
        P->Inventory=Inventory;
        UE_LOG(LogTemp,Display,TEXT("VM AWAKEN CHECKPOINT crew=2 legacy=ok unowned=rejected"));
    }
    // Exercise the actual tagged serializer, independent of the route generator's
    // tests. A previous six-room save must stay linear even on an alternate seed.
    {
        const FVMRun OldAccount=A,OldCheckpoint=P->Checkpoint;
        A.VisitVersion=6; A.Seed=100004;
        P->Checkpoint=A;
        TArray<uint8> Prior;
        UVMProfile* Loaded=nullptr;
        if(!Encode(P,Prior)) return false;
        Prior[4]=4;
        if(Decode(Prior,Loaded)!=EStatus::Good || Loaded->Account.Conquered!=1 ||
            Loaded->Account.Visited!=3 || Loaded->Checkpoint.Destination()!=1 ||
            Loaded->Checkpoint.RoomCount()!=6 || Loaded->Checkpoint.Branched()) return false;
        TSet<int32> Routes;
        int32 Destinations=0;
        for(int32 Candidate=100000;Candidate<100512;++Candidate)
        {
            A.Seed=Candidate; A.VisitVersion=7; A.Itinerary=VMTravel::Roll(A.Seed);
            if(!VMTravel::Valid(A.Itinerary)) return false;
            if(Routes.Contains(A.Itinerary)) continue;
            Routes.Add(A.Itinerary);
            int32 Seen=0;
            for(int32 Stop=0;Stop<6;++Stop)
            {
                A.World=A.SavedWorld=Stop;
                const int32 Place=1<<A.Destination();
                if(Seen&Place) return false;
                Seen|=Place;
                A.Conquered=Seen&~Place;
                A.Visited=Seen;
                P->Checkpoint=A;
                TArray<uint8> Packed;
                if(!Encode(P,Packed) || Decode(Packed,Loaded)!=EStatus::Good ||
                    Loaded->Account.Visited!=Seen || Loaded->Account.Conquered!=(Seen&~Place) ||
                    Loaded->Checkpoint.Itinerary!=A.Itinerary || Loaded->Checkpoint.Destination()!=A.Destination()) return false;
                P->Checkpoint.Itinerary^=1;
                if(Valid(*P)) return false;
                P->Checkpoint=A;
            }
            Destinations|=Seen;
        }
        if(Routes.Num()!=16 || Destinations!=VMTravel::Mask) return false;
        UE_LOG(LogTemp,Display,TEXT("VM ITINERARY routes=16 saves=96 destinations=10 legacy=ok mismatches=rejected"));
        A=OldAccount;
        P->Checkpoint=OldCheckpoint;
    }
    auto V1=Data;
    V1[4]=1;
    UVMProfile* Upgraded=nullptr;
    if(Decode(V1,Upgraded)!=EStatus::Good || !Upgraded || Upgraded->Account.Furthest!=2 ||
        Upgraded->Account.Stake || !Upgraded->Account.CanResume || Upgraded->Checkpoint.World!=1 ||
        Upgraded->Account.ClearMask!=3 || Upgraded->Crew!=P->Crew ||
        Upgraded->Account.VisitVersion || Upgraded->Checkpoint.VisitVersion) return false;
    auto V2=Data;
    auto V3=Data;
    V3[4]=3;
    if(Decode(V3,Upgraded)!=EStatus::Good || Upgraded->Account.Unlocked!=31 || Upgraded->Account.GunMask!=63 ||
        Upgraded->Account.PowerMask!=135 || Upgraded->Account.BladeMask!=7) return false;
    V2[4]=2;
    if(Decode(V2,Upgraded)!=EStatus::Good || Upgraded->Account.ClearMask!=1 ||
        Upgraded->Account.VisitVersion || Upgraded->Checkpoint.VisitVersion) return false;
    A.VisitVersion=P->Checkpoint.VisitVersion=FVMRun::CurrentVisit+1;
    if(Valid(*P)) return false;
    A.VisitVersion=1; P->Checkpoint.VisitVersion=0;
    if(Valid(*P)) return false;
    P->Checkpoint.VisitVersion=1;
    P->Checkpoint.Stake=3;
    if(Valid(*P)) return false;
    P->Checkpoint.Stake=0;
    auto Write=[](const FString& Path,const TArray<uint8>& Bytes){
        return FFileHelper::SaveArrayToFile(Bytes,*Path);
    };
    auto Unchanged=[](const FString& Path,const TArray<uint8>& Bytes){
        TArray<uint8> Actual;
        return FFileHelper::LoadFileToArray(Actual,*Path) && Actual==Bytes;
    };
    // Cut power during staging, then between rotation and promotion.
    TArray<uint8> Torn=Data;
    Torn.SetNum(Data.Num()/2);
    if(!Write(Slot.Temp,Torn) || !Check(1,true) || !Write(Slot.Temp,Data) ||
        !Files().DeleteFile(*Slot.Backup) || !Files().MoveFile(*Slot.Backup,*Slot.Main) ||
        !Check(1,true) || !Slot.Save(P,Notice) || !Check(2,false)) return false;
    TArray<uint8> Good;
    if(!FFileHelper::LoadFileToArray(Good,*Slot.Backup)) return false;
    if(!Write(Slot.Main,Torn) || !Check(1,true)) return false;
    auto Bad=Data;
    Bad[Bad.Num()/2]^=1;
    if(!Write(Slot.Main,Bad) || !Check(1,true)) return false;
    auto Future=Data;
    Future[4]=Version+1;
    if(!Write(Slot.Main,Future) || !Check(1,true) || Slot.Save(P,Notice) ||
        !Unchanged(Slot.Main,Future) || !Unchanged(Slot.Backup,Good)) return false;
    if(!Write(Slot.Main,Torn) || !Slot.Save(P,Notice) || !Check(2,false) ||
        !Unchanged(Slot.Backup,Good)) return false;

    // Reject logically invalid unwrapped saves and protect damaged-only
    // profiles against a fresh account's first automatic save.
    P->Kits[0].Surges=1<<VMSurge::Count;
    if(Slot.Save(P,Notice)) return false;
    P->Kits[0].Surges=3;
    A.SeenSurges=1<<VMSurge::Count;
    if(Slot.Save(P,Notice)) return false;
    A.SeenSurges=1<<3;
    P->Kits[0].FoundUpgrades=1<<VMArchive::UpgradeCount;
    if(Slot.Save(P,Notice)) return false;
    P->Kits[0].FoundUpgrades=1<<7;
    D.Upgrade=0;
    if(Slot.Save(P,Notice)) return false; // Two items in the same drop
    D.Upgrade=-1;
    P->Kits[0].StockSold=64;
    if(Slot.Save(P,Notice)) return false;
    P->Kits[0].StockSold=17;
    P->Kits[0].TacticalTrim=FVMKit::MaxTrim+1;
    if(Slot.Save(P,Notice)) return false;
    P->Kits[0].TacticalTrim=10;
    P->Kits[0].Gun=999;
    TArray<uint8> Legacy;
    if(Slot.Save(P,Notice) || !UGameplayStatics::SaveGameToMemory(P,Legacy) ||
        !Write(Slot.Main,Legacy) || !Check(1,true)) return false;
    P->Kits[0].Gun=2;
    if(!Write(Slot.Backup,Torn) || Slot.Load(Notice) || Notice.IsEmpty() ||
        Slot.Save(P,Notice) || !Unchanged(Slot.Main,Legacy) || !Unchanged(Slot.Backup,Torn)) return false;
    P->Crew[0]=P->Crew[1];
    if(Valid(*P)) return false;
    P->Crew.SetNum(1); P->Kits.SetNum(1); A.SavedCount=1;
    if(Valid(*P)) return false; // orphan timer
    P->Timers.Reset(); P->Checkpoint.Stage=VM::Fight; P->Checkpoint.Leg=A.SavedLeg=1;
    if(!Valid(*P)) return false; // banked sector
    P->Crew.Reset(); P->Kits.Reset(); A.SavedCount=0;
    return Valid(*P); // pre-crew solo
}

bool TestLegacy(AVMState& S)
{
    const FSlot Fixture(FPaths::ProjectSavedDir()/TEXT("CheckpointTests/Legacy.gvas"));
    FString Notice;
    auto* P=Fixture.Load(Notice);
    const bool V2=FParse::Param(FCommandLine::Get(),TEXT("VMCheckpointV2"));
    const bool Linear=FParse::Param(FCommandLine::Get(),TEXT("VMCheckpointLinear"));
    const bool Paths=FParse::Param(FCommandLine::Get(),TEXT("VMCheckpointPaths"));
    const bool Evolved=FParse::Param(FCommandLine::Get(),TEXT("VMCheckpointEvolved"));
    const bool Awake=FParse::Param(FCommandLine::Get(),TEXT("VMCheckpointAwake"));
    auto Progress=[V2,Linear,Paths](const FVMRun& R)
    {
        return R.Itinerary==(Paths?VMTravel::Roll(481537):0) && R.VisitVersion==(Paths?7:Linear?6:0) &&
            R.Stake==(V2?3:0) && R.Pushes==(V2?1:0) &&
            R.PriorSeconds==(V2?443:0) && R.PriorKills==(V2?118:0) && (!V2 || R.ClearMask==1);
    };
    if(!P || !Notice.IsEmpty() || !P->Account.CanResume ||
        P->Account.Furthest!=2 || P->Account.NextWorld || !Progress(P->Account) || !Progress(P->Checkpoint) ||
        P->Crew.Num()!=1 || P->Crew[0]!=TEXT("Captain") || P->Kits.Num()!=1 ||
        P->Timers.Num()!=1 || !P->Timers[0].Equals(FVector(12,8,4),.05) ||
        P->Field.Num()!=1 || P->Field[0].ID!=73 || P->Field[0].Gun!=1 ||
        P->Field[0].Mod!=2 || P->Field[0].Tier!=3 || P->Field[0].Ammo!=5 ||
        P->Checkpoint.Stage!=VM::Gate || P->Checkpoint.World!=1 || P->Checkpoint.Leg!=5 ||
        (Linear && (P->Account.Visited!=3 || P->Account.Conquered!=1 ||
            P->Checkpoint.Destination()!=1 || P->Checkpoint.ChoiceBits!=520)) ||
        (Paths && (P->Account.Visited!=5 || P->Account.Conquered!=1 ||
            P->Checkpoint.Destination()!=2 || P->Checkpoint.ChoiceBits!=520)) ||
        P->Checkpoint.Route!=((Linear || Paths)?1:4) || P->Checkpoint.Seed!=481537 || P->Checkpoint.Kills!=17)
        return false;
    const FVMKit Kit=P->Kits[0];
    if(Kit.Op!=1 || Kit.Gun!=2 || Kit.Ammo!=3 || Kit.HP!=93 || Kit.Money!=137 ||
        Kit.Relics!=17 || Kit.Awakened!=(Awake?5:0) || (Awake && Kit.Insights!=9) || !Kit.Claimed || Kit.Path!=(Paths?1:-1) || Kit.Rank!=(Paths?2:0) ||
        Kit.Evolution!=(Evolved?2:0)) return false;
    const FVector Timers=P->Timers[0];
    auto Drop=P->Field[0];
    S.Profile=P;
    S.Run=P->Account;
    S.EnterBase();
    S.Launch(0,true);
    const auto Crew=S.Team();
    if(Crew.Num()!=1 || Crew[0]->Participant!=TEXT("Captain") || S.Run.World!=1 || !Progress(S.Run) ||
        S.Run.Leg!=5 || S.Run.Stage!=VM::Gate || S.Run.Kills!=17 || S.Pending!=0 ||
        S.Run.Remaining!=0 || !S.Foes.IsEmpty() || S.Drops.Num()!=1) return false;
    Drop.Pos=S.Drops[0].Pos; // legacy floors are reprojected
    TArray<uint8> Data;
    UVMProfile* Saved=nullptr;
    return Encode(P,Data) && Decode(Data,Saved)==EStatus::Good &&
        Progress(Saved->Account) && Progress(Saved->Checkpoint) &&
        FVMKit::StaticStruct()->CompareScriptStruct(&Kit,&Crew[0]->Kit,0) &&
        FVector(Crew[0]->Skill,Crew[0]->Grenade,Crew[0]->Buff)==Timers &&
        FVMDrop::StaticStruct()->CompareScriptStruct(&Drop,&S.Drops[0],0);
}
#endif
}
