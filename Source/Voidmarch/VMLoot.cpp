#include "VMGame.h"
#include "VMFieldAudio.h"
#include "VMReward.h"
#include "VMConversion.h"
#include "VMArchive.h"
#include "VMRelic.h"
#include "VMImpact.h"
#include "VMAbilityAudio.h"
#include "VMHandling.h"
#include "VMNav.h"
#include "VMesh.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"

FString FVMDrop::Label() const
{
    if(Upgrade>=0) return VMReward::Name({VMReward::EKind::Upgrade,Upgrade},FVMKit());
    if(Gun>=0) return FString(VM::Prefix[Mod])+VM::Guns[Gun].Name;
    if(Blade>=0) return VM::Blades[Blade];
    if(Power>=0) return VM::Powers[Power];
    return FString::Printf(TEXT("Mystery relic   /   %d salvage"),Cost);
}
void AVMState::AddDrop(FVMDrop D,FVector At)
{
    FVector P=VMNav::Project(At,Level,36);
    FVector Choice=P;
    float Best=-1;
    for(int J=0;J<30;J++)
    {
        FVector TestPoint=P+FVector(J?79+J*3:0,0,0).RotateAngleAxis(137.5f*J,FVector::UpVector);
        TestPoint.Z=Level.Floor(TestPoint);
        if(!Clear(TestPoint+FVector(0,0,28),TestPoint+FVector(0,0,90),24)) continue;
        if(!Clear(P+FVector(0,0,68),TestPoint+FVector(0,0,68))) continue;
        float Sep=1000;
        for(const auto& Other:Drops) Sep=FMath::Min(Sep,float(FVector::Dist2D(TestPoint,Other.Pos)));
        for(FVector Other:Level.Stations) Sep=FMath::Min(Sep,float(FVector::Dist2D(TestPoint,Other))-80);
        if(Sep>Best){Best=Sep; Choice=TestPoint;}
        if(Sep>110) break;
    }
    D.Pos=Choice;D.ID=++DropId;
    Drops.Add(D);
}
void AVMState::DiscardGun(AVMPilot* P)
{
    FVMDrop D;
    D.Gun=P->Kit.Gun; D.Mod=P->Kit.Mod;
    D.Roll=P->Kit.GunRoll;
    D.Tier=P->Kit.Tier; D.Ammo=P->Kit.Ammo;
    AddDrop(D,P->GetActorLocation()+P->GetActorRightVector()*62);
}
void AVMState::RollDrop(FVMFoe& F)
{
    if(Run.Cache() || Drops.Num()>6) return;
    FRandomStream R(uint32(Run.Layout())^uint32(Run.Kills)*31337u);
    if(!F.Boss && R.FRand()>.24f) return;
    FVMDrop D;
    int Roll=R.RandRange(0,12);
    const int Tier=FMath::Max(1,Offer(0).Tier-(F.Boss?0:R.RandRange(0,1)));
    if(Roll>=10)
    {
        D.Upgrade=R.RandRange(0,VMArchive::UpgradeCount-1);
        D.Tier=F.Boss || R.RandRange(1,6)==1?2:1;
    }
    else if(Roll<4)
    {
        TArray<int32> Eligible;
        for(int I=0;I<int32(UE_ARRAY_COUNT(VM::Guns));++I)
            if(VMArchive::MayDrop(Run,1,I)) Eligible.Add(I);
        if(Eligible.IsEmpty()) return;
        D.Gun=Eligible[R.RandRange(0,Eligible.Num()-1)]; D.Tier=Tier;
        D.Roll=FVMRoll::Make(R,VMGear::Firearm,D.Gun,Tier);
        D.Mod=R.RandRange(1,5);
        FVMKit Base; Base.Gun=D.Gun; Base.Mod=D.Mod; Base.GunRoll=D.Roll;
        D.Ammo=Base.MaxAmmo();
    }
    else
    {
        bool Tool=Roll>=8;
        TArray<int32> Choices;
        const int Count=Tool?UE_ARRAY_COUNT(VM::Blades):UE_ARRAY_COUNT(VM::Powers);
        for(int I=0;I<Count;I++) if(VMArchive::MayDrop(Run,Tool?3:2,I)) Choices.Add(I);
        if(Choices.IsEmpty()) return;
        int ID=Choices[R.RandRange(0,Choices.Num()-1)];
        D.Roll=FVMRoll::Make(R,Tool?VMGear::Melee:VMGear::Ordnance,ID,Tier);
        if(Tool) D.Blade=ID; else D.Power=ID;
    }
    AddDrop(D,F.Pos);
}
int32 AVMPilot::NearestDrop() const
{
    if(!State || !Eye) return -1;
    float Best=-1; int32 Result=-1;
    for(const auto& D:State->Drops)
    {
        FVector Location=D.Pos+FVector(0,0,52);
        FVector To=Location-Origin();
        if(To.Size()>257 || !State->Clear(Origin(),Location)) continue;
        float Angle=To.GetSafeNormal()|Eye->GetForwardVector();
        if(Angle<.45f && To.Size2D()>63) continue;
        float Score=Angle-float(To.Size())*.0014f;
        if(Score>Best){Best=Score;Result=D.ID;}
    }
    return Result;
}
void AVMState::TryDrop(AVMPilot* P,int32 Id)
{
    int32 I=Drops.IndexOfByPredicate([Id](const FVMDrop& D){return D.ID==Id;});
    if(I<0 || P->Kit.HP<=0 || P->Swing>0 || Run.Stage==VM::Base) return;
    const FVMDrop D=Drops[I];
    FVector Point=D.Pos+FVector(0,0,52);
    if(FVector::Dist(P->Origin(),Point)>280 || !Clear(P->Origin(),Point)) return;
    auto& K=P->Kit;
    if(D.Upgrade>=0)
    {
        const VMReward::FCard Card{VMReward::EKind::Upgrade,D.Upgrade,0,D.Tier};
        if(!VMReward::Apply(Card,K)) return;
        Drops.RemoveAt(I);
        P->Tell(D.Label()+TEXT("   /   ")+VMReward::Detail(Card,K),7);
        FX(Point,Point,VM::Mint,74,-1);
        P->ForceNetUpdate();
        ForceNetUpdate();
    }
    else if(D.Cost>0)
    {
        if(K.Money<D.Cost)
        {
            P->Tell(FString::Printf(TEXT("Need %d more salvage"),D.Cost-K.Money),6);
            return;
        }
        // A complete set can carry into later planets. Keep the purchase
        // useful at full health, without rerolling or duplicating a passive.
        FString Result;
        uint32 Color=VM::Mint;
        if(VMRelic::Complete(K))
        {
            K.Vitality+=VMRelic::ShardHP;
            K.Heal(VMRelic::ShardHP);
            Result=FString::Printf(TEXT("Vital shard   /   +%d HP   /   %d max HP"),VMRelic::ShardHP,int(K.MaxHP()));
        }
        else
        {
            TArray<int32,TInlineAllocator<VMRelic::Count>> Pool;
            for(int N=0;N<VMRelic::Count;N++) if(!K.Has(N)) Pool.Add(N);
            const int J=Pool[FRandomStream(D.Seed).RandRange(0,Pool.Num()-1)];
            K.Relics|=1<<J;
            const auto& A=VM::Artifacts[J];
            Result=FString(A.Name)+TEXT("   /   ")+A.Benefit;
            Color=A.Color;
        }
        K.Money-=D.Cost;
        K.FieldSpent+=D.Cost;
        Drops.RemoveAt(I);
        P->ForceNetUpdate();
        ForceNetUpdate();
        P->Tell(Result,13);
        FX(Point,Point,Color,93,-1);
    }
    else
    {
        VMLink::Disarm(*P);
        FVMDrop Old; Drops.RemoveAt(I);
        if(D.Gun>=0)
        {
            VMConversion::ClearPrime(*P);
            VMWeaponTrait::Reset(*P);
            Old.Gun=K.Gun;Old.Mod=K.Mod;Old.Tier=K.Tier;Old.Ammo=K.Ammo;
            Old.Roll=K.GunRoll; K.GunRoll=D.Roll;
            K.Gun=D.Gun;K.Mod=D.Mod;K.Tier=D.Tier;K.Ammo=FMath::Min(D.Ammo,K.MaxAmmo());
            P->Reload=0;
        }
        else if(D.Power>=0){Old.Power=K.Power;Old.Roll=K.PowerRoll;K.Power=D.Power;K.PowerRoll=D.Roll;}
        else {Old.Blade=K.Blade;Old.Roll=K.BladeRoll;K.Blade=D.Blade;K.BladeRoll=D.Roll;VMBlade::Reset(*P);}
        AddDrop(Old,D.Pos);
        P->Tell(D.Label(),7);
    }
    if(Run.Stage==VM::Gate) Save(true);
}

namespace
{
const FName CaseTag(TEXT("VMFieldCrate")),LidTag(TEXT("VMCrateLid")),GemTag(TEXT("VMCrateGem"));

void BuildCase(FVMesh& Body,USceneComponent* Root,uint32 Tint)
{
    Root->GetOwner()->Tags.Add(CaseTag);
    Body.Box({0,0,28},{52,66,38},0x344454);
    Body.Box({0,0,47},{46,59,2},0x101F2F);
    Body.Box({0,0,48},{33,47,1},Tint);
    for(int Side:{-1,1})
    {
        Body.Box({0,22.*Side,29},{59,7,40},0x151F2F);
        FVMesh Lid;
        Lid.Box({-14.*Side,0,5},{27,69,10},0xDD9146);
        for(int End:{-1,1}) Lid.Box({-14.*Side,22.*End,6},{28,7,12},0x151F2F);
        auto* Panel=Lid.Attach(Root);
        Panel->SetRelativeLocation(FVector(28*Side,0,49));
        Panel->ComponentTags.Add(LidTag);
    }
    for(int J=0;J<4;J++)
        Body.Box(FVector(27,0,34).RotateAngleAxis(90*J,FVector::UpVector),{5,15,13},Tint,FRotator(0,90*J,0));
    FVMesh Gem;
    Gem.Oval({0,0,0},{10,10,17},Tint,FRotator::ZeroRotator,4,2);
    auto* Prize=Gem.Attach(Root,false);
    Prize->SetRelativeLocation(FVector(0,0,85));
    Prize->ComponentTags.Add(GemTag);
}

// Animate the consumed model independently on each peer. Replicated removal
// is the trigger, so even a lost particle multicast still opens the crate.
void OpenCase(AActor* Box)
{
    constexpr float Life=.95f;
    if(Box->GetLifeSpan()<=0) Box->SetLifeSpan(Life);
    const float Age=Life-Box->GetLifeSpan();
    const auto* PC=Box->GetWorld()->GetFirstPlayerController();
    const auto* Viewer=PC?Cast<AVMPilot>(PC->GetPawn()):nullptr;
    const float Motion=Viewer?Viewer->Shake:0.f;
    const float Open=Motion>0?FMath::SmoothStep(.0f,.24f,Age):1.f;
    const float Rise=FMath::SmoothStep(.08f,.66f,Age)*Motion;
    const float Scale=Motion>0?1.f-FMath::SmoothStep(.69f,Life,Age):1.f;
    for(USceneComponent* Part:Box->GetRootComponent()->GetAttachChildren())
    {
        if(Part->ComponentHasTag(LidTag))
        {
            const float Side=Part->GetRelativeLocation().X>0?1.f:-1.f;
            Part->SetRelativeRotation(FRotator(-Side*Open*103,0,0));
        }
        if(Part->ComponentHasTag(GemTag))
        {
            Part->SetRelativeLocationAndRotation(FVector(0,0,85+Rise*24),FRotator(0,160*Rise,0));
            Part->SetRelativeScale3D(FVector(1.f+.35f*Open));
        }
    }
    Box->SetActorScale3D(FVector(FMath::Max(.001f,Scale)));
}
}

void AVMState::FieldTick()
{
    for(auto It=FieldModels.CreateIterator();It;++It)
    {
        if(!Drops.ContainsByPredicate([&](const FVMDrop& D){return D.ID==It.Key();}))
        {
            if(auto* Model=It.Value().Get())
            {
                if(Model->ActorHasTag(CaseTag))
                {
                    OpenCase(Model);
                    continue;
                }
                Model->Destroy();
            }
            It.RemoveCurrent();
        }
    }
    for(const auto& D:Drops)
    {
        auto& Obj=FieldModels.FindOrAdd(D.ID);
        if(Obj.IsValid()) continue;
        AActor* A=GetWorld()->SpawnActor<AActor>();
        Obj=A;
        auto* Root=NewObject<USceneComponent>(A);
        A->SetRootComponent(Root); Root->RegisterComponent();
        A->SetActorLocation(D.Pos);
        FVMesh M;
        const uint32 C=0xff000000u|(D.Gun>=0?VM::Tints[VM::Guns[D.Gun].Element]:D.Cost>0?VM::Gold:VM::Mint);
        M.Tube({0,0,1},{0,0,4},33,31,VM::Ink,12);
        M.Tube({0,0,4},{0,0,6},28,27,C,12);
        M.Tube({0,0,6},{0,0,8},24,23,0x182939,12);
        if(D.Cost) BuildCase(M,Root,C);
        else if(D.Upgrade>=0)
        {
            const uint32 Color=D.Tier==2?VM::Gold:VM::Mint;
            M.Oval({0,0,50},{12,23,30},0x192F40,FRotator::ZeroRotator,4,2);
            for(int Sign:{-1,1}) for(int Step:{0,1,2})
                M.Tube({-13,14.*Sign,32.+Step*13},{-13,0,41.+Step*13},2.7,2.7,Color,6);
            M.Tube({0,0,12},{0,0,22},9,3,Color,6);
        }
        else
        {
            FVMesh Loot;
            if(D.Gun>=0) FVMGun::Ground(Loot,D.Gun);
            else if(D.Blade>=0) VMArmory::BladeModel(Loot,D.Blade);
            else VMArmory::PowerModel(Loot,D.Power);
            auto* V=Loot.Attach(Root);
            V->SetRelativeLocationAndRotation(FVector(-10,0,48),FRotator(7,64,8));
        }
        M.Attach(Root);
    }
}
void AVMState::Trail_Implementation(AVMPilot* Shooter,uint8 Element,int32 Room,const TArray<FVMContact>& Contacts)
{
    if(!IsValid(Shooter) || Room!=Run.Serial || Element>=UE_ARRAY_COUNT(VM::Tints) ||
        GetNetMode()==NM_DedicatedServer) return;
    const auto* Viewer=GetWorld()->GetFirstPlayerController();
    const bool Local=Shooter->IsLocallyControlled() && (!Viewer || Viewer->GetViewTarget()==Shooter);
    FVector From=Local?Shooter->Origin()+VMHandling::DepthScale*(Shooter->Weapon.Muzzle()-Shooter->Origin()):Shooter->Body.Muzzle();
    if(!Local && FVector::Dist(From,Shooter->GetActorLocation())>260) From=Shooter->GetActorLocation()+FVector(0,0,58);
    // A near teammate can fire at a wall 100 m away. The report belongs
    // at their barrel, independent of pellet count and where the shot ends.
    if(!Contacts.IsEmpty()) VMFieldAudio::Muzzle(*this,*Shooter,From);
    bool Blast=false,ContactCue=false;
    for(const FVMContact& C:Contacts)
    {
        if(!C.Normal.IsNearlyZero())
        {
            VMImpact::Spawn(this,C.End,C.Normal,Element,C.Blast,C.Foe);
            if(!ContactCue)
            {
                // One restrained positional accent per shot, even for a
                // shotgun or a rail passing through several targets.
                constexpr int32 Cue[]={0,1,2,3,4,5};
                VMAbility::Sound(this,C.End,Cue[Element],2,C.Blast?.35f:.17f);
                ContactCue=true;
            }
        }
        if(C.Pierced) continue;
        const FVector Segment=C.End-From;
        const float Dist=Segment.Size();
        if(C.Blast && !Blast)
        {
            VMFieldAudio::Effect(*this,C.End,VMFieldAudio::Blast);
            Blast=true;
        }
        if(Dist<=120) continue;
        // The observer sees the full barrel trail. Leave the sight clear locally.
        AActor* A=GetWorld()->SpawnActor<AActor>();
        auto* Root=NewObject<USceneComponent>(A);
        A->SetRootComponent(Root);
        Root->RegisterComponent();
        A->SetActorLocation(From);
        FVMesh M;
        const float Start=Local?(Shooter->Scoped?.74f:.45f):0.f;
        // A fixed width vanishes at rifle range. Scale the far end without
        // drawing a wide streak over the shooter's optic.
        const float Width=Local?(Shooter->Scoped?.21f:.38f):.86f;
        const float Tip=FMath::Clamp(Dist*.00115f,Width,1.65f);
        M.Tube(Segment*Start,Segment*.98,Width,Tip,0xff000000u|VM::Tints[Element],6);
        M.Attach(Root,false);
        Effects.Add(FVMEffect{A,Local?.065f:.085f,0,false,C.End});
    }
}
