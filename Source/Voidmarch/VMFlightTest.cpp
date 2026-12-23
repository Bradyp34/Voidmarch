#include "VMGame.h"
#if !UE_BUILD_SHIPPING
#include "Components/BoxComponent.h"

// VMVerify owns a disposable, standalone profile. Run real sphere sweeps
// above the level so the same fixtures work for every generated layout.
bool VMFlightTest(AVMState* S,AVMPilot* P)
{
    if(!S->Test || S->GetNetMode()!=NM_Standalone || S->Run.Stage!=VM::Fight || !P->IsLocallyControlled()) return false;
    TGuardValue<TArray<FVMFoe>> Enemies(S->Foes,{});
    TGuardValue<TArray<FVMThrown>> Flights(S->Thrown,{});
    TGuardValue<FVMKit> Kit(P->Kit,FVMKit());
    TGuardValue<float> Volume(P->Volume,0),Marker(P->HitMark,0),Damage(P->ShownDamage,0);
    TGuardValue<bool> Crit(P->Crit,false);
    int32 Checks=0,Errors=0;
    auto Check=[&](bool OK,const TCHAR* Label)
    {
        ++Checks;
        if(!OK)
        {
            ++Errors;
            UE_LOG(LogTemp,Error,TEXT("VM FLIGHT FAIL %s"),Label);
        }
    };
    const auto Room=S->Run.Serial;
    const FVector A=S->Level.Start+FVector(0,0,3000);
    const FVector End=A+FVector(1000,0,0);
    const int32 OldEffects=S->Effects.Num();
    const int32 OldMarkers=S->Markers.Num();
    auto Clear=[&]()
    {
        for(auto& Shot:S->Thrown) if(Shot.Visual.IsValid()) Shot.Visual->Destroy();
        S->Thrown.Reset();
        S->Foes.Reset();
        P->Kit.DamageDone=0;
    };
    auto Target=[&](FVector Center)
    {
        auto& F=S->Foes.AddDefaulted_GetRef();
        F.Pos=Center-FVector(0,0,42);
        F.HP=F.MaxHP=1000;
        F.Shield=F.MaxShield=5000;
    };
    auto Plate=[S](FVector At,FVector Extent,FRotator Rotation)
    {
        auto* Part=NewObject<UBoxComponent>(S);
        Part->SetMobility(EComponentMobility::Static);
        Part->SetCanEverAffectNavigation(false);
        Part->SetGenerateOverlapEvents(false);
        Part->InitBoxExtent(Extent);
        Part->SetCollisionProfileName(TEXT("BlockAll"));
        Part->SetRelativeLocationAndRotation(At,Rotation);
        Part->RegisterComponent();
        return Part;
    };

    // A two-centimetre wall is thinner than one simulation step. Shatter
    // must rebound with unused step time, while Arc discharges at the wall.
    const FVector WallAt=A+FVector(120,0,0),Extent(1,260,210);
    auto* Wall=Plate(WallAt,Extent,FRotator::ZeroRotator);
    S->Level.Solids.Add(FBox(WallAt-Extent,WallAt+Extent));
    S->Toss(P,A,End,0,Room);
    S->Flight(.25f);
    Check(S->Thrown.Num()==1 && S->Thrown[0].Age<0 && S->Thrown[0].At.Equals(A,.1)
        && S->Thrown[0].Pilot.Get()==P,TEXT("wind-up retains owner and hand position"));
    S->Flight(.095f);
    Check(S->Thrown.Num()==1 && S->Thrown[0].Bounces==1 && S->Thrown[0].Velocity.X<0
        && S->Thrown[0].At.X<WallAt.X-7,TEXT("Shatter sweeps a thin wall and banks back"));
    if(S->Thrown.Num()==1)
    {
        const auto& Shot=S->Thrown[0];
        S->Flight(Shot.Fuse-Shot.Age-.002f);
    }
    Check(S->Thrown.Num()==1,TEXT("Shatter stays armed up to its fuse"));
    S->Flight(.004f);
    Check(S->Thrown.IsEmpty(),TEXT("Shatter expires on the fuse"));
    Clear();

    Target(A+FVector(85,110,15));
    Target(A+FVector(205,0,20));
    S->Toss(P,A,End,1,Room);
    S->Flight(.35f);
    Check(S->Thrown.IsEmpty() && S->Foes[0].Shield<5000 && S->Foes[1].Shield==5000,
        TEXT("Arc contact bursts on the near side of cover only"));
    S->Toss(P,A,End,8,Room);
    S->Flight(.35f);
    Check(S->Thrown.IsEmpty() && S->Foes[0].Freeze==1.6f && S->Foes[1].Freeze==0 &&
        S->Foes[1].Shield==5000,TEXT("Glacier freezes only the exposed side of the wall"));
    Clear();
    S->Toss(P,A,End,9,Room);
    S->Flight(.35f);
    Check(S->Thrown.Num()==1 && S->Thrown[0].Bounces==1 && S->Thrown[0].Velocity.X<0,
        TEXT("Singularity rebounds before its timed implosion"));
    Wall->DestroyComponent();
    S->Level.Solids.Pop();
    Clear();

    auto* Ramp=Plate(A,FVector(240,240,2),FRotator(25,0,0));
    S->Toss(P,A+FVector(0,0,160),A-FVector(0,0,200),0,Room);
    S->Flight(.395f);
    Check(S->Thrown.Num()==1 && S->Thrown[0].Bounces==1 && S->Thrown[0].Velocity.X<-200
        && S->Thrown[0].Velocity.Z>0 && S->Thrown[0].At.Z>A.Z,TEXT("25-degree slope deflects Shatter downhill"));
    Ramp->DestroyComponent();
    Clear();

    const FVector Floor=S->Level.Start;
    S->Toss(P,Floor+FVector(0,0,200),Floor-FVector(0,0,100),0,Room);
    S->Flight(.46f);
    Check(S->Thrown.Num()==1 && S->Thrown[0].Bounces==1 && S->Thrown[0].Velocity.Z>0
        && S->Thrown[0].At.Z>=6,TEXT("actual arena floor rebound"));
    Clear();

    int32 ShatterDamage=0;
    for(int32 Type:{0,1,8,9})
    {
        Target(A+FVector(230,0,25));
        S->Toss(P,A,End,Type,Room);
        S->Flight(.385f);
        const int32 Applied=P->Kit.DamageDone;
        const float Shield=S->Foes[0].Shield;
        Check(S->Thrown.IsEmpty() && Applied>0 && Shield<5000 && S->Foes[0].HP==1000,
            TEXT("grenade hits shield before fuse"));
        if(Type==8) Check(S->Foes[0].Freeze==1.6f,TEXT("Glacier freezes a direct hit"));
        if(Type==9) Check(S->Foes[0].Pos.X<A.X+230 && S->Foes[0].Slow>0,TEXT("Singularity pulls an exposed target"));
        S->Flight(2.f);
        Check(P->Kit.DamageDone==Applied && S->Foes[0].Shield==Shield,
            TEXT("grenade applies damage once"));
        if(Type==0) ShatterDamage=Applied;
        if(Type==1) Check(Applied>ShatterDamage*1.5f,TEXT("Arc shock has shield advantage"));
        Clear();
    }
    // An in-flight grenade must retain the old item's roll after a swap.
    Target(A+FVector(230,0,25));
    Target(A+FVector(230,513,25)); // outside base radius plus body margin
    P->Kit.PowerRoll.Level=3;
    P->Kit.PowerRoll.First=VMGear::Radius*100+20;
    P->Kit.PowerRoll.Second=VMGear::Power*100+10;
    S->Toss(P,A,End,0,Room);
    P->Kit.PowerRoll=FVMRoll();
    S->Flight(.385f);
    Check(S->Thrown.IsEmpty() && 5000-S->Foes[0].Shield>ShatterDamage*1.35f &&
        S->Foes[1].Shield<5000,TEXT("swapped grenade retains level, radius and damage"));
    Clear();
    for(int32 Stat:{int32(VMGear::Root),int32(VMGear::Stun)})
    {
        Target(A+FVector(230,0,25));
        P->Kit.PowerRoll.Level=1;
        P->Kit.PowerRoll.First=Stat*100+8;
        P->Kit.PowerRoll.Second=VMGear::Cooldown*100+10;
        S->Toss(P,A,End,0,Room);
        P->Kit.PowerRoll=FVMRoll();
        S->Flight(.385f);
        const auto& Foe=S->Foes[0];
        Check(Foe.ControlLock>0 && (Stat==VMGear::Root?
            Foe.RootTime>.79f && !Foe.Freeze:Foe.Freeze>.79f && !Foe.RootTime),
            TEXT("swapped grenade retains only the rolled control effect"));
        Clear();
    }
    S->Toss(P,A,End,1,Room);
    S->Flight(.66f);
    Check(S->Thrown.Num()==1,TEXT("Arc travels until contact or range fuse"));
    S->Flight(.08f);
    Check(S->Thrown.IsEmpty(),TEXT("Arc expires in open space"));
    Clear();

    Target(A+FVector(230,0,25));
    S->Toss(P,A,End,0,Room);
    if(S->Thrown.Num()==1) S->Thrown[0].Room=Room-1;
    S->Toss(P,A,End,1,Room-1);
    Check(S->Thrown.Num()==1,TEXT("stale multicast ignored"));
    S->Flight(2.f);
    Check(S->Thrown.IsEmpty() && S->Foes[0].Shield==5000,TEXT("room change cancels pending damage"));
    Clear();
    while(S->Effects.Num()>OldEffects)
        if(auto* Actor=S->Effects.Pop().Actor.Get()) Actor->Destroy();
    while(S->Markers.Num()>OldMarkers)
        if(auto* Actor=S->Markers.Pop().Actor.Get()) Actor->Destroy();
    UE_LOG(LogTemp,Display,TEXT("VM FLIGHT checks=%d errors=%d"),Checks,Errors);
    return Errors==0;
}
#endif // !UE_BUILD_SHIPPING
