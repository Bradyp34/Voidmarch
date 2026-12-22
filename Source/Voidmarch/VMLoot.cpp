#include "VMGame.h"
#include "VMImpact.h"
#include "VMAbilityAudio.h"
#include "VMHandling.h"
#include "VMNav.h"
#include "VMesh.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"

FString FVMDrop::Label() const
{
    if(Gun>=0) return FString::Printf(TEXT("%s%s   T%d"),VM::Prefix[Mod],VM::Guns[Gun].Name,Tier);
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
    D.Tier=P->Kit.Tier; D.Ammo=P->Kit.Ammo;
    AddDrop(D,P->GetActorLocation()+P->GetActorRightVector()*62);
}
void AVMState::RollDrop(FVMFoe& F)
{
    if(Run.Cache() || Drops.Num()>6) return;
    FRandomStream R(uint32(Run.Layout())^uint32(Run.Kills)*31337u);
    if(!F.Boss && (R.FRand()>.19f || Run.Remaining==0)) return;
    FVMDrop D;
    int Roll=R.RandRange(0,9);
    if(Roll<6 || F.Boss)
    {
        auto OfferData=Offer(R.RandRange(0,5));
        D.Gun=OfferData.Gun; D.Tier=FMath::Max(1,OfferData.Tier-1);
        D.Mod=R.RandRange(1,5); D.Ammo=VM::Guns[D.Gun].Clip;
    }
    else
    {
        bool Tool=Roll>=8;
        TArray<int32> Choices;
        for(int I=0;I<(Tool?5:8);I++) if((Tool?Run.BladeMask:Run.PowerMask)&(1<<I)) Choices.Add(I);
        int ID=Choices[R.RandRange(0,Choices.Num()-1)];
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
    if(D.Cost>0)
    {
        if(K.Money<D.Cost){P->Tell(TEXT("More salvage required"),6);return;}
        TArray<int32> Pool;
        for(int N=0;N<int(UE_ARRAY_COUNT(VM::Artifacts));N++) if(!K.Has(N)) Pool.Add(N);
        if(!Pool.Num()){P->Tell(TEXT("Relic collection complete"),6);return;}
        int J=Pool[FRandomStream(D.Seed).RandRange(0,Pool.Num()-1)];
        K.Relics|=1<<J; K.Money-=D.Cost;
        const auto& A=VM::Artifacts[J];
        P->Tell(FString(A.Name)+TEXT("   /   ")+A.Benefit,13);
        FX(Point,Point,A.Color,93,-1);
        Drops.RemoveAt(I);
    }
    else
    {
        FVMDrop Old; Drops.RemoveAt(I);
        if(D.Gun>=0)
        {
            Old.Gun=K.Gun;Old.Mod=K.Mod;Old.Tier=K.Tier;Old.Ammo=K.Ammo;
            K.Gun=D.Gun;K.Mod=D.Mod;K.Tier=D.Tier;K.Ammo=FMath::Min(D.Ammo,K.MaxAmmo());
            P->Reload=0;
        }
        else if(D.Power>=0){Old.Power=K.Power;K.Power=D.Power;}
        else {Old.Blade=K.Blade;K.Blade=D.Blade;}
        AddDrop(Old,D.Pos);
        P->Tell(D.Label(),7);
    }
    if(Run.Stage==VM::Gate) Save(true);
}
void AVMState::FieldTick()
{
    for(auto It=FieldModels.CreateIterator();It;++It)
    {
        if(!Drops.ContainsByPredicate([&](const FVMDrop& D){return D.ID==It.Key();}))
        {
            if(It.Value().IsValid()) It.Value()->Destroy();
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
        if(D.Cost)
        {
            M.Box({0,0,31},{52,66,41},0x344454);
            M.Box({0,0,54},{56,69,10},0xDD9146);
            for(int Side:{-1,1}) M.Box({0,22.*Side,36},{59,7,52},0x151F2F);
            for(int J=0;J<4;J++)
                M.Box(FVector(27,0,34).RotateAngleAxis(90*J,FVector::UpVector),{5,15,13},C,FRotator(0,90*J,0));
            M.Oval({0,0,85},{10,10,17},C,FRotator::ZeroRotator,4,2);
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
    bool Heard=false,Blast=false,ContactCue=false;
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
        if(!Local && !Heard && Dist<2600)
        {
            Sound(Shooter->Kit.Arm().Family,.25f);
            Heard=true;
        }
        if(C.Blast && !Blast)
        {
            Sound(11,.44f);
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
        const float Width=Local?(Shooter->Scoped?.19f:.35f):.86f;
        M.Tube(Segment*Start,Segment*.98,Width,Width*.66f,0xff000000u|VM::Tints[Element],5);
        M.Attach(Root,false);
        Effects.Add(FVMEffect{A,Local?.039f:.071f,0,false,C.End});
    }
}
