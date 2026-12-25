#include "VMGame.h"
#include "VMMasteryPractice.h"
#include "VMComparePanel.h"
#include "VMReaction.h"
#include "VMFollow.h"
#include "VMEvolution.h"
#include "VMRupture.h"
#include "VMAwaken.h"
#include "VMPeriodicTest.h"
#include "VMMastery.h"
#include "VMMasteryReview.h"
#include "VMMasteryArt.h"
#include "VMEvadeArt.h"
#include "VMLinkFX.h"
#include "VMRedlineTour.h"
#include "VMRedlineShop.h"
#include "VMRedlineFX.h"
#include "VMEvadeReview.h"
#include "VMAwakenArt.h"
#include "VMRuptureArt.h"
#include "VMCrown.h"
#include "VMRange.h"
#include "VMFieldAudio.h"
#include "VMHitPanel.h"
#include "VMWeaponTraitFX.h"
#include "VMReactionPanel.h"
#include "VMScore.h"
#include "VMArmory.h"
#include "VMGuide.h"
#include "VMRouteMap.h"
#include "VMSuit.h"
#include "VMTactics.h"
#include "VMTraits.h"
#if !UE_BUILD_SHIPPING
#include "VMControls.h"
#include "VMMove.h"
#include "VMDash.h"
#include "VMSquadView.h"
#include "VMPressure.h"
#include "VMVisit.h"
#include "VMNav.h"
#include "VMCheckpoint.h"
#include "VMLanAddress.h"
#include "VMLobbyLayout.h"
#include "VMReward.h"
#include "VMFabricator.h"
#include "VMSurge.h"
#include "VMPair.h"
#include "VMBuild.h"
#include "VMEcho.h"
#include "VMGate.h"
#include "VMJunction.h"
#include "VMConversion.h"
#include "VMImpact.h"
#include "VMArena.h"
#include "VMObjective.h"
#include "VMRelic.h"
#include "Components/DirectionalLightComponent.h"
#include "VMTalents.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "ProceduralMeshComponent.h"
#include "UnrealClient.h"
#include "Sound/SoundWave.h"
#include "Kismet/GameplayStatics.h"

extern bool VMMapTest();
extern bool VMVisitTest();
extern void VMCampaignTest(AVMState* State,float Dt);
extern bool VMImpactTest(AVMState*,AVMPilot*,APlayerController*,int32,bool&);
extern bool VMTerrainTest(AVMState*,AVMPilot*,APlayerController*,int32,bool&);
extern bool VMFlightTest(AVMState*,AVMPilot*);
extern bool VMAbilityTest(AVMState*,AVMPilot*);
extern bool VMAbilityReview(AVMState*,AVMPilot*,APlayerController*,int32);
extern bool VMWeaponTest(AVMState* State,AVMPilot* Pilot);
extern bool VMWeaponReview(AVMState* State,AVMPilot* Pilot,APlayerController* PC,int32 Step,float Dt);
extern bool VMHandlingTest(AVMState* State,AVMPilot* Pilot);
extern bool VMNavTest(AVMState* State);
extern bool VMEncounterTest(AVMState* State,AVMPilot* Pilot);
extern bool VMRecordTest(const UVMProfile* Profile);

namespace
{
bool CheckMenuPointer()
{
    FVMMenuPointer Pointer;
    int First=0,Selected=1;
    for(int I=0;I<18;++I)
    {
        FVMMenuPointer::Navigate(22,0,1,First,Selected);
        if(First!=FMath::Min(I+1,13) || Selected!=1) return false;
        const FVector2D Position(240,285+9*I);
        if(Pointer.Hover(Position,.016f,false,false,true) ||
            Pointer.Hover(Position+FVector2D(0,32),.1f,false,false)) return false;
    }
    if(!Pointer.Hover({240,320},.016f,false,true)) return false;
    FVMMenuPointer::Navigate(22,1,0,First,Selected);
    if(First!=13 || Selected!=13) return false;
    FVMMenuPointer::Navigate(22,-1,0,First,Selected);
    if(First!=12 || Selected!=12) return false;
    for(int I=0;I<18;++I) FVMMenuPointer::Navigate(22,0,-1,First,Selected);
    if(First!=0 || Selected!=12) return false;
    Selected=1;
    FVMMenuPointer::Navigate(3,0,1,First,Selected);
    if(First || Selected!=1) return false;
    Pointer=FVMMenuPointer();
    auto Move=[&](double Y,float Dt=.016f,bool Step=false,bool Click=false){
        return Pointer.Hover(FVector2D(200,Y),Dt,Step,Click);
    };
    // Straddle a row boundary with motion on the wheel frame and in the
    // gaps between detents. A timeout alone must never reselect a row.
    if(Move(258) || !Move(259)) return false;
    for(int I=0;I<14;++I)
        if(Move(260,.016f,true) || Move(264,.09f) || Move(258,.08f)) return false;
    if(Move(258,.35f) || Move(264) || !Move(314)) return false;
    return !Move(314,.016f,true) && Move(314,.016f,false,true) && Move(315);
}

bool CheckSun(AActor* Rig)
{
    if(!Rig) return false;
    TInlineComponentArray<UDirectionalLightComponent*> Lights(Rig);
    return Lights.Num()==2 && Lights[0]->IsRegistered() && Lights[1]->IsRegistered() &&
        Lights[0]->ForwardShadingPriority!=Lights[1]->ForwardShadingPriority;
}

bool CheckPressure()
{
    FVMRun R;
    R.Seed=483404;
    R.VisitVersion=1;
    R.Route=1;
    float Health=0,Delay=10,BossScale=0;
    int Tier=0;
    for(R.World=0;R.World<6;++R.World)
    for(R.Leg=1;R.Leg<=12;++R.Leg)
    {
        if(R.Cache()) continue;
        const float Mult=VMPressure::HealthScale(R,0,false);
        const float Gap=VMNav::SpawnDelay(R,2,0);
        const int Gun=VMPressure::GunTier(R);
        if(Mult<=Health || Gun>Tier+1 || Gun<1 || Gun>8) return false;
        if(!R.Boss() && Gap>=Delay) return false;
        if(!R.Boss()) Delay=Gap;
        Health=Mult;
        Tier=FMath::Max(Tier,Gun);
        FRandomStream Random;
        const auto Solo=VMNav::MakeFoe(R,0,0,R.Boss(),Random);
        const auto Squad=VMNav::MakeFoe(R,0,3,R.Boss(),Random);
        if(Squad.HP<=Solo.HP || (R.Boss() && (Solo.HP<4300 || Squad.HP<Solo.HP*3))) return false;
        if(R.Boss())
        {
            if(VMPressure::HealthScale(R,0,true)<=BossScale) return false;
            BossScale=VMPressure::HealthScale(R,0,true);
        }
        UE_LOG(LogTemp,Display,TEXT("VM PRESSURE world=%d leg=%d boss=%d health=%.0f squad=%.0f gap=%.3f tier=%d"),
            R.World,R.Leg,int(R.Boss()),Solo.HP,Squad.HP,Gap,Gun);
    }
    FVMKit K;
    K.Purchases=2; K.DamageBuys=1;
    return K.Price(4)==134 && K.Price(3)==102 && K.Price(6)==35;
}
}

// -VMVerify drives a disposable profile. Input actions use the default
// bindings in memory and never overwrite player controls or save data.
void AVMState::Verify(float Dt)
{
    if(FParse::Param(FCommandLine::Get(),TEXT("VMPerf")))
    {
        extern void VMPerf(AVMState*);
        VMPerf(this);
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("VMEconomy")))
    {
        extern void VMEconomyTest(AVMState*,float);
        VMEconomyTest(this,Dt);
        return;
    }
    // A campaign owns a separate clock and profile. Never enter the
    // baseline verifier's protected combat or accelerated route.
    static const bool Campaign=FParse::Param(FCommandLine::Get(),TEXT("VMCampaign"));
    if(Campaign) { VMCampaignTest(this,Dt); return; }

    static int Frame=0,Errors=0,Stage=0,Step=0,Index=0;
    static bool Snaps=FParse::Param(FCommandLine::Get(),TEXT("VMPictures"));
    static bool SawGate=false,SawAttack=false,SawBoss=false;
    static float Time=0;
    static FVMKit Prior,Acquired,Banked;
    auto Check=[&](bool Passed,const TCHAR* Name){
        if(!Passed){ Errors++; UE_LOG(LogTemp,Error,TEXT("VM FAIL %s (stage=%d leg=%d step=%d)"),Name,Stage,Run.Leg,Step); }
        else UE_LOG(LogTemp,Display,TEXT("VM PASS %s"),Name);
    };
    auto Next=[&](){Stage++; Step=0;Time=0;};
    auto Photo=[&](FString Name){
        const bool Take=FParse::Param(FCommandLine::Get(),TEXT("VMHandlingCapture"));
        if(!Snaps || (Take && !Name.StartsWith(TEXT("Take-")))) return;
        FString Dir=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/
            (Take?TEXT("Handling"):Name.StartsWith(TEXT("Wardrobe-"))?TEXT("Wardrobe"):TEXT("Review")));
        IFileManager::Get().MakeDirectory(*Dir,true);
        FScreenshotRequest::RequestScreenshot(Dir/(Name+TEXT(".png")),false,false);
    };
    // Run at a fixed 60 Hz. Fail fast on a stalled transition.
    const int MaxSteps=VMRange::Enabled(*this)?3900:
        FParse::Param(FCommandLine::Get(),TEXT("VMWeaponReview"))?3400:
        FParse::Param(FCommandLine::Get(),TEXT("VMWorldReview"))?7450:2400;
    if(++Frame>7800 || Step>MaxSteps)
    {
        UE_LOG(LogTemp,Error,TEXT("VM TIMEOUT stage=%d step=%d world=%d leg=%d state=%d remaining=%d"),Stage,Step,Run.World,Run.Leg,Run.Stage,Run.Remaining);
        FPlatformMisc::RequestExitWithStatus(false,3);
        return;
    }
    auto Party=Team();
    if(Party.IsEmpty()) return;
    auto* P=Party[0];
    auto* PC=Cast<APlayerController>(P->GetController());
    if(!PC || !P->State || !P->Eye) return;
    if(FParse::Param(FCommandLine::Get(),TEXT("VMCheckpointFixture")))
    {
        if(VMCheckpoint::TestLegacy(*this))
        {
            UE_LOG(LogTemp,Display,TEXT("VM CHECKPOINT LEGACY PASS"));
            FPlatformMisc::RequestExitWithStatus(false,0);
        }
        else
        {
            UE_LOG(LogTemp,Error,TEXT("VM CHECKPOINT LEGACY FAIL"));
            FPlatformMisc::RequestExitWithStatus(false,3);
        }
        return;
    }
    Step++; Time+=Dt;
    P->Auto=true;
    if(VMRange::Enabled(*this))
    {
        if(VMBlade::Practice(*this)) VMBlade::Review(*this,*P,*PC,Step,Snaps);
        else if(VMCore::Practice(*this)) VMCore::Review(*this,*P,*PC,Step,Snaps);
        else VMRange::Test(*this,*P,*PC,Step,Snaps);
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("VMConversionTest")))
    {
        extern void VMConversionTest(AVMState& S,AVMPilot& Player,APlayerController& PC,int Frame,bool Capture);
        VMConversionTest(*this,*P,*PC,Step,Snaps);
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("VMRedlineReview")))
    {
        extern void VMRedlineReview(AVMState&,AVMPilot&,APlayerController&,int,bool);
        VMRedlineReview(*this,*P,*PC,Step,Snaps);
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("VMLinkReview")))
    {
        extern void VMLinkReview(AVMState&,AVMPilot&,APlayerController&,int,bool);
        VMLinkReview(*this,*P,*PC,Step,Snaps);
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("VMBonusReview")))
    {
        extern void VMBonusReview(AVMState&,AVMPilot&,APlayerController&,int,bool);
        VMBonusReview(*this,*P,*PC,Step,Snaps);
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("VMEvadeReview")))
    {
        VMEvade::Review(*this,*P,*PC,Step,Snaps);
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("VMMasteryReview")))
    {
        VMMastery::Review(*this,*P,*PC,Step,Snaps);
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("VMAwakeReview")))
    {
        VMAwaken::Review(*this,*P,*PC,Step,Snaps);
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("VMRuptureReview")))
    {
        // Each pair of boss rooms shares an itinerary. Use the campaign's
        // actual leader, arena and attack selection in a disposable profile.
        constexpr int Beats=112;
        static int Mask=0;
        const int Slot=(Step-1)/Beats, Beat=(Step-1)%Beats;
        if(Slot>=20)
        {
            Check(Mask==0xfffff,TEXT("all twenty named bosses"));
            UE_LOG(LogTemp,Display,TEXT("VM RUPTURE REVIEW bosses=20 casts=40 errors=%d"),Errors);
            Test=false;
            FPlatformMisc::RequestExitWithStatus(false,Errors?3:0);
            return;
        }
        const int Dest=Slot/2;
        const bool Finale=Slot%2!=0;
        if(Beat==0)
        {
            P->Menu(VM::None);
            P->Kit=FVMKit();
            Run.World=0;
            while(Run.World<5 && VMTravel::Pools[Run.World][0]!=Dest && VMTravel::Pools[Run.World][1]!=Dest)
                ++Run.World;
            Run.Seed=100000;
            Run.VisitVersion=FVMRun::CurrentVisit;
            do { Run.Itinerary=VMTravel::Roll(++Run.Seed); } while(Run.Destination()!=Dest && Run.Seed<101000);
            Run.ChoiceBits=(3<<2)|(3<<8);
            Run.Junction=0;
            SetRoom(Finale?6:3,3,false);
            Run.Remaining=1;
            Run.WaveBand=3;
            Pending=0;
            FRandomStream Random;
            auto& Boss=Foes.Add_GetRef(VMNav::MakeFoe(Run,0,0,true,Random));
            Boss.HP=6400; Boss.MaxHP=10000; Boss.Arrival=1;
            Boss.Shield=Boss.MaxShield=0;
            Boss.Wait=10;
            const FVector Here=Level.Start+FVector(480,0,0);
            P->SetActorLocation(FVector(Here.X,Here.Y,Level.Floor(Here)+92),false,nullptr,ETeleportType::TeleportPhysics);
            Boss.Pos=Here+FVector(760,0,0);
            Boss.Pos.Z=Level.Floor(Boss.Pos);
            Boss.Yaw=180;
            P->Guard=0;
            P->MessageTime=0;
            PC->SetControlRotation(FRotator(-4,0,0));
            Mask|=1<<(2*Dest+int(VMRupture::Second(*this,Boss)));
        }
        if(Foes.Num()!=1){ Check(false,TEXT("missing test boss")); return; }
        auto& B=Foes[0];
        auto Snap=[&](const TCHAR* What){
            Photo(FString::Printf(TEXT("80-%02d-%s"),Slot,What));
        };
        if(Beat==15)
            Check(B.RupturePhase==1 && B.Resolve==4 && VMRupture::WarningVisible(*this),TEXT("first phase charge"));
        if(Beat==16) Snap(TEXT("Charge"));
        if(Beat==19) { B.RuptureTime=.12f; PC->SetControlRotation(FRotator(-24,0,0)); }
        // Move into the second wave so the impact is visible beyond the camera.
        if(Beat==30) VMRupture::Tick(*this,B,.47f);
        if(Beat==39) Snap(TEXT("Impact"));
        if(Beat==49)
        {
            Check(P->Kit.DamageTaken>0 && B.RuptureHits.Num()==1,TEXT("single impact on stationary pilot"));
            VMRupture::Tick(*this,B,3.f);
            B.Attack=0; B.Wait=10; B.HP=3100; B.Freeze=0;
            P->WantsScope=true;
            P->Stance(false,true);
            Run.ArenaTime=0;
        }
        if(Beat>=50 && Beat<93 && Puppets.Num() && Puppets[0].Actor.IsValid())
        {
            const FVector Aim=(Puppets[0].Model.WeakSpot()-P->Origin()).GetSafeNormal();
            PC->SetControlRotation(Aim.Rotation());
            if(Beat==61)
            {
                Check(P->Aim==1.f && P->Scoped,TEXT("sight fully raised"));
                Snap(TEXT("Eye"));
            }
            if(Beat>=62 && Beat%7==0 && B.RuptureTime>0) P->Act(0,0,Aim);
        }
        if(Beat==93)
        {
            P->WantsScope=false;
            P->Stance(false,false);
            PC->SetControlRotation(FRotator(-4,0,0));
            Check(B.BrokenTime>0 && B.LastRupture==2 && !B.RupturePhase &&
                !VMRupture::WarningVisible(*this),TEXT("eye shots cancel second phase"));
        }
        if(Beat==108) Snap(TEXT("Stagger"));
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("VMEvolutionReview")))
    {
        // Use actual card handlers and combat inputs in a disposable profile.
        auto& K=P->Kit;
        P->MessageTime=0;
        auto Room=[&](int Depth,int Leg)
        {
            P->Menu(VM::None);
            Run.World=Depth;
            Run.Seed=100010;
            Run.VisitVersion=FVMRun::CurrentVisit;
            Run.Itinerary=VMTravel::Roll(Run.Seed);
            Run.ChoiceBits=(3<<2)|(3<<8);
            SetRoom(Leg,Leg==1?1:3,false);
            Run.Remaining=Pending=0;
            Run.Stage=VM::Reward;
            K.Claimed=false;
        };
        auto Open=[&](int Branch)
        {
            P->SetActorLocation(Level.Stations[0]+FVector(-147,0,92),false,nullptr,ETeleportType::TeleportPhysics);
            PC->SetControlRotation(FRotator::ZeroRotator);
            P->Interact();
            const auto Hand=VMReward::Deal(Run,K);
            bool Found=false;
            for(int I=0;I<3;++I)
                if(Hand[I].Kind==VMReward::EKind::Path && Hand[I].Mod==Branch)
                {
                    P->Selected=I;
                    Found=true;
                }
            Check(P->Screen==VM::Loot && Found && VMReward::BonusSlot(Run,Hand)!=INDEX_NONE,
                TEXT("evolution and elite gear share a boss cache"));
        };
        if(Step==12)
        {
            K=FVMKit();
            K.Path=0; K.Rank=1;
            Room(0,6);
        }
        if(Step==26) Open(1);
        if(Step==44) Photo(TEXT("79-Fork"));
        if(Step==47)
        {
            const auto Hand=VMReward::Deal(Run,K);
            for(int I=0;I<3;++I)
                if(Hand[I].Kind==VMReward::EKind::Path && Hand[I].Mod==2) P->Selected=I;
            P->PadActive=true;
        }
        if(Step==56) Photo(TEXT("79-Control"));
        if(Step==59) P->Choose(P->Selected);
        if(Step==67)
        {
            Check(K.Evolution==2 && K.Rank==2 && K.Path==0,TEXT("second path evolution selected"));
            P->Menu(VM::Backpack); P->Panel=0;
        }
        if(Step==80) Photo(TEXT("79-Kit"));
        if(Step==83){P->Panel=1; P->Selected=0;}
        if(Step==94) Photo(TEXT("79-Class"));
        if(Step==96){P->Menu(VM::Squad); P->Selected=0;}
        if(Step==109) Photo(TEXT("79-Squad"));
        if(Step==112){P->PadActive=false;Room(1,3);}
        if(Step==128) Open(2);
        if(Step==142) Photo(TEXT("79-Mastery"));
        if(Step==144) P->Choose(P->Selected);
        if(Step==151) Check(K.Evolution==2 && K.Rank==3 && K.Path==0,TEXT("next planet upgrades the chosen evolution"));
        constexpr int Moves[]={0,0,2,6,12,15,18,8};
        constexpr int End=160+125*UE_ARRAY_COUNT(Moves);
        if(Step>=160 && Step<End)
        {
            const int IndexMove=(Step-160)/125;
            const int Id=Moves[IndexMove],Beat=(Step-160)%125;
            const int Branch=IndexMove==0 || IndexMove==2 || IndexMove==5?2:1;
            const auto Need=VMFollow::Info(Id).Action;
            if(!Beat)
            {
                if(IndexMove)
                {
                    K=FVMKit();
                    K.Op=Id/2; K.Path=Id%2; K.Rank=3; K.Evolution=Branch;
                    K.Alt=Id==6; K.Power=3;
                }
                Room(0,1);
                Run.Stage=VM::Fight;
                Run.WaveBand=3;
                Run.Remaining=3;
                P->FollowBursts=0;
                P->Guard=6;
                Foes.SetNum(3);
                for(int I=0;I<3;++I)
                {
                    auto& F=Foes[I];
                    F.Pos=Level.Start+FVector(I?737:554,I==0?0:I==1?185:-185,0);
                    F.Pos.Z=Level.Floor(F.Pos);
                    F.HP=F.MaxHP=5000;
                    F.Yaw=180; F.Wait=9; F.Arrival=1; F.Freeze=5;
                }
            }
            if(Foes.IsEmpty()){Check(false,TEXT("evolution test targets"));return;}
            if(Beat==42 && Need==VMFollow::Melee)
            {
                Foes[0].Pos=P->GetActorLocation()+FVector(205,0,0);
                Foes[0].Pos.Z=Level.Floor(Foes[0].Pos);
                Foes[0].RecoilTravel=FVector::ZeroVector;
            }
            const FVector Point=Need==VMFollow::Eye && Puppets.Num()?Puppets[0].Model.WeakSpot():Foes[0].Pos+FVector(0,0,42);
            const FVector Aim=(Point-P->Origin()).GetSafeNormal();
            PC->SetControlRotation(Aim.Rotation());
            if(Beat==15) P->Act(4,0,Aim);
            if(Beat==62 && !IndexMove) Photo(TEXT("79-Armed"));
            if(Beat==70)
            {
                Check(P->Follow.Id==Id && VMFollow::Remaining(*P)>0,TEXT("evolved move arms after active"));
                switch(Need)
                {
                case VMFollow::Melee: P->Act(2,0,Aim); break;
                case VMFollow::Ordnance: P->Act(3,0,Aim); break;
                case VMFollow::Dash: P->TryDash(1,0); break;
                case VMFollow::Shot:
                case VMFollow::Eye: P->Scoped=true;P->Act(0,0,Aim);break;
                default: break;
                }
            }
            if(Beat==84)
            {
                Check(P->FollowBursts==1 && P->FollowReceipt==Id && P->FollowChoice==Branch &&
                    P->FollowRank==3 && !VMFollow::Remaining(*P),TEXT("evolved follow-up fires once with its chosen effect"));
                if(!IndexMove) Check(Foes[0].RootTime>2.f,TEXT("mastered Lockdown roots its melee target"));
                Photo(FString::Printf(TEXT("79-Move-%d-%d"),Id,Branch));
            }
        }
        if(Step==End)
        {
            UE_LOG(LogTemp,Display,TEXT("VM EVOLUTION REVIEW moves=%d errors=%d"),int(UE_ARRAY_COUNT(Moves)),Errors);
            Test=false;
            FPlatformMisc::RequestExitWithStatus(false,Errors?3:0);
        }
        return;
    }
    if(Snaps && FParse::Param(FCommandLine::Get(),TEXT("VMWorldReview")))
    {
        P->MessageTime=0;
        if(Step==12){P->Menu(VM::Archive);P->Panel=5;P->Selected=3;}
        if(Step==33) Photo(TEXT("49-Archive"));
        auto Scene=[&](int World,int Leg,int Route)
        {
            P->Menu(VM::None);
            Run.World=World;
            Run.VisitVersion=Leg>6?5:FVMRun::CurrentVisit;
            Run.ChoiceBits=(3<<2) | (Leg>=5?3<<8:0);
            SetRoom(Leg,Route,false);
            Run.Remaining=Pending=0;
            Run.Stage=VM::Gate;
            Run.Countdown=0;
        };
        if(Step==36) Scene(0,1,1);
        if(Step==50) Run.Stage=VM::Reward;
        auto Approach=[&](int Station)
        {
            P->SetActorLocation(Level.Stations[Station]+FVector(-147,0,92),false,nullptr,ETeleportType::TeleportPhysics);
            PC->SetControlRotation(FRotator::ZeroRotator);
        };
        if(Step==52)
        {
            Approach(0);
            P->Interact();
            const auto Hand=VMReward::Deal(Run,P->Kit);
            for(int I=0;I<3;++I) if(Hand[I].Kind==VMReward::EKind::Surge) P->Selected=I;
        }
        if(Step==66) Photo(TEXT("49-Draft"));
        if(Step==68){P->Menu(VM::None);Run.Stage=VM::Gate;Approach(2);P->Interact();P->Selected=0;}
        if(Step==73) Photo(TEXT("48-Map"));
        if(Step==78) Scene(1,2,2);
        if(Step==93){Run.Stake=3;Approach(2);P->Interact();}
        if(Step==99) Photo(TEXT("48-Boss"));
        if(Step==101) Scene(2,4,4);
        if(Step==112){P->Kit.Surges=1;Approach(2);P->Interact();P->Selected=2;}
        if(Step==117) Photo(TEXT("48-Sectors"));
        if(Step>=120 && Step<300)
        {
            const int World=(Step-120)/30,Phase=(Step-120)%30;
            if(Phase==0) Scene(World,1,1);
            if(Phase==25) Photo(FString::Printf(TEXT("50-Planet-%d"),World));
        }
        if(Step==300) Scene(2,1,1);
        if(Step==322)
        {
            P->SetActorLocation(Level.Stations[2]+FVector(-550,0,92),false,nullptr,ETeleportType::TeleportPhysics);
            PC->SetControlRotation(FRotator::ZeroRotator);
        }
        if(Step==333) Photo(TEXT("48-Gate"));
        if(Step==335 || Step==370)
        {
            const auto A=P->Origin();
            for(int J=-1;J<=1;J++)
                SurgeFX(P,Step==335?VMSurge::Meteor:VMSurge::Spool,A+FVector(234,0,-77),A+FVector(545+100*J,221*J,-112),Run.Serial,true);
        }
        if(Step==346 || Step==377) Photo(Step==346?TEXT("49-Meteor"):TEXT("49-Spool"));
        if(Step==384){P->Kit.Path=0;P->Kit.Rank=3;}
        if(Step==404) Photo(TEXT("50-Branch-A"));
        if(Step==405) P->Kit.Path=1;
        if(Step==425) Photo(TEXT("50-Branch-B"));
        if(Step==426){P->Kit.Path=-1;P->Kit.Rank=0;}
        if(Step==446) Photo(TEXT("50-Unequipped"));
        if(Step==450){Scene(0,3,3);Run.Stage=VM::Reward;}
        if(Step==464)
        {
            Approach(0); P->Interact();
            const auto Hand=VMReward::Deal(Run,P->Kit);
            for(int I=0;I<3;++I) if(Hand[I].Kind==VMReward::EKind::Path && Hand[I].Id==1) P->Selected=I;
        }
        if(Step==488) Photo(TEXT("50-Path"));
        if(Step==492){Scene(1,4,4);P->Kit.Money=350;}
        if(Step==504){Approach(0);P->Menu(VM::Shop);P->Panel=0;P->Selected=0;}
        if(Step==520) Photo(TEXT("53-Upgrades"));
        if(Step==522){P->Panel=1;P->Selected=0;}
        if(Step==543) Photo(TEXT("53-Stock"));
        if(Step==546){P->Menu(VM::None);Run.World=0;SetRoom(1,1,false);}
        if(Step==570) Photo(TEXT("51-Spawn"));
        if(Step==575) P->SetActorLocation(Level.Start+FVector(260,0,92));
        if(Step==620) Photo(TEXT("51-Approach"));
        if(Step==624)
        {
            Scene(1,4,4);
            P->Kit.Surges=7; P->Kit.SurgeBank=287; P->Kit.Path=1; P->Kit.Rank=1;
            P->Kit.Insights=4; P->Kit.Growth.Init(0,VMBuild::Class+1);
            P->Kit.Growth[0]=3|(1<<7)|(1<<14);
        }
        if(Step==631){P->Menu(VM::Backpack);P->Panel=1;P->Selected=3;}
        if(Step==650) Photo(TEXT("55-Tree"));
        if(Step==654){P->Panel=P->PageTabs()-3;P->Selected=0;}
        if(Step==674) Photo(TEXT("55-Exchange"));
        if(Step==678)
        {
            P->Menu(VM::Archive);P->Panel=5;P->Selected=0;
            Run.SeenSurges=5;Run.SeenRelics=3;Run.SeenUpgrades=5;
        }
        if(Step==695) Photo(TEXT("54-Finds"));
        for(int Chassis=0;Chassis<3;++Chassis)
        {
            if(Step==701+35*Chassis)
            {
                extern void VMEnemyLineup(AVMState*,AVMPilot*,int32);
                Scene(Chassis,1,1);
                VMEnemyLineup(this,P,Chassis);
            }
            if(Step==722+35*Chassis) Photo(FString::Printf(TEXT("57-Lineup-%d"),Chassis));
        }
        if(Step==798){P->Menu(VM::Backpack);P->Panel=0;P->Selected=0;}
        if(Step==814) Photo(TEXT("55-Kit"));
        if(Step==818){P->Panel=P->PageTabs()-4;P->Selected=4;P->Kit.Growth[VMBuild::Class]=3;}
        if(Step==835) Photo(TEXT("55-Class"));
        static TWeakObjectPtr<AVMPilot> GatePartner;
        if(Step==840)
        {
            Scene(0,1,1);
            FActorSpawnParameters Params;
            Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            GatePartner=GetWorld()->SpawnActor<AVMPilot>(Level.Start+FVector(0,220,94),FRotator::ZeroRotator,Params);
            if(GatePartner.IsValid()) GatePartner->SpawnDefaultController();
        }
        if(Step==851) Approach(2);
        if(Step==858)
        {
            P->Interact();
            P->Choose(2);
            P->Choose(2);
        }
        if(Step==869)
        {
            const auto Ballot=VMGate::View(*P);
            Check(Ballot.Total==2 && Ballot.Ready==1 && Ballot.Leader==2 && Ballot.Seconds>0,
                TEXT("one ready starts a two-pilot countdown"));
            Photo(TEXT("86-Ballot"));
        }
        if(Step==871)
        {
            P->Choose(2);
            Check(!GateCloses && !P->GateBallot && P->GateEcho==INDEX_NONE,TEXT("withdraw cancels countdown and trial"));
            if(GatePartner.IsValid()) GatePartner->Destroy();
        }
        if(Step==878) P->Choose(2);
        if(Step==893) Photo(TEXT("59-Vault"));
        if(Step==895) P->Choose(0);
        if(Step==904)
        {
            if(P->Kit.EchoTrial==INDEX_NONE){FPlatformMisc::RequestExitWithStatus(false,3);return;}
            SetRoom(2,2,false);
        }
        if(Step==937) Photo(TEXT("59-Trial"));
        if(Step==940)
        {
            Scene(1,5,2);
            P->Kit.Echoes=(1<<2)|(1<<4)|(1<<7);
            P->Kit.EchoBank=P->Kit.Echoes|(1<<11);
            Run.SeenEchoes=P->Kit.EchoBank;
        }
        if(Step==946)
        {
            P->Menu(VM::Backpack); P->Panel=P->PageTabs()-1; P->Selected=2;
        }
        if(Step==952)
        {
            if(P->Screen!=VM::Backpack || P->Count()!=4){FPlatformMisc::RequestExitWithStatus(false,3);return;}
            Photo(TEXT("60-Echoes"));
        }
        if(Step==956){P->Menu(VM::Archive);P->Panel=6;P->Selected=4;}
        if(Step==971) Photo(TEXT("60-Archive"));
        if(Step==976)
        {
            P->Menu(VM::None);
            SetRoom(6,1,false);
            P->Kit.Ammo=5;
        }
        if(Step==1010)
        {
            Run.WaveBand=3;
            P->Guard=5;
            VMEchoPower::Fire(*P,VMEchoPower::Dash,P->Origin(),INDEX_NONE,FVector::ForwardVector);
        }
        if(Step==1021) Photo(TEXT("60-Activation"));
        if(Step==1030)
        {
            Run.Junction=0;
            Scene(0,2,2);
            P->Kit.Echoes=P->Kit.EchoBank=0;
            P->Guard=0;
            const FVector At=VMJunction::Location(*this);
            P->SetActorLocation(At+FVector(568,0,92));
            PC->SetControlRotation((At+FVector(0,0,174)-P->Origin()).Rotation());
        }
        if(Step==1056) Photo(TEXT("61-Junction"));
        if(Step==1059)
        {
            P->SetActorLocation(VMJunction::Location(*this)+FVector(182,0,92));
            PC->SetControlRotation(FRotator(0,180,0));
        }
        if(Step==1064) P->Interact();
        if(Step==1073) Photo(TEXT("61-Choice"));
        if(Step==1075){P->Choose(1);Approach(2);}
        if(Step==1081) P->Interact();
        if(Step==1090) Photo(TEXT("61-Preview"));
        if(Step==1092)
        {
            if(P->Screen!=VM::RouteMap || Run.Junction!=VMJunction::Overload)
                {FPlatformMisc::RequestExitWithStatus(false,3);return;}
            P->Choose(0);
        }
        if(Step==1105 || Step==1180)
        {
            const bool Shelter=Step==1180;
            P->Menu(VM::None);
            Run.Junction=Shelter?VMJunction::Shelter:VMJunction::Overload;
            Run.WaveBand=3;
            Run.GridTime=Shelter?18.f:1.8f;
            Run.GridPoint=Level.Start+FVector(1490,0,0);
            Run.GridPoint.Z=Level.Floor(Run.GridPoint);
            P->SetActorLocation(Level.Start+FVector(240,0,92));
            PC->SetControlRotation(FRotator(-4,0,0));
            P->Guard=0;
        }
        // Stable art frames show the same telegraph from a safe distance.
        if(Step>=1105 && Step<=1208)
        {
            Run.GridTime=Step<1180?1.6f:14.f;
            Run.GridPoint=Level.Start+FVector(1490,0,0);
            Run.GridPoint.Z=Level.Floor(Run.GridPoint);
        }
        if(Step==1164) Photo(TEXT("61-Overload"));
        if(Step==1204) Photo(TEXT("61-Shelter"));
        if(Step==1210)
        {
            Run.Junction=VMJunction::Overload;
            Run.Stage=VM::Reward;
            Run.Remaining=Pending=0;
            P->Kit.Claimed=false;
            Approach(0);
        }
        if(Step==1216) P->Interact();
        if(Step==1227) Photo(TEXT("61-Cache"));
        if(Step==1231)
        {
            Run.Seed=134690; Run.Junction=0;
            P->Kit=FVMKit();
            Scene(0,2,2);
            const FVector At=Level.JunctionPoint;
            P->SetActorLocation(Level.Start+FVector(96,0,92));
            PC->SetControlRotation((At+FVector(0,0,166)-P->Origin()).Rotation());
        }
        if(Step==1258) Photo(TEXT("63-Bank"));
        if(Step==1260 || Step==1275)
            PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::Tab,Step==1260?IE_Pressed:IE_Released,Step==1260?1.f:0.f));
        if(Step==1271)
        {
            Check(P->ActionHeld(PC,VM::MapKey),TEXT("Tab opens field map with legend"));
            Photo(TEXT("63-Legend"));
        }
        if(Step==1278)
        {
            extern void VMEnemyLineup(AVMState*,AVMPilot*,int32);
            Scene(0,1,1);
            VMEnemyLineup(this,P,2);
            Run.Stage=VM::Fight;
            Run.Remaining=Foes.Num();
            auto& Caster=Foes.Last();
            Caster.Source=Caster.Pos;
            Caster.Target=Level.Start;
            Caster.Pattern=2;
            Caster.Attack=.41f;
            P->Guard=0;
        }
        if(Step==1307) Photo(TEXT("63-Aura"));
        if(Step==1310)
        {
            P->Kit=FVMKit();
            Run.Tactics=Run.Passives=Run.Mastery=Run.TraitMastery=Run.XP=Run.Points=0;
            Run.GunMask=9; Run.PowerMask=129; Run.BladeMask=3;
            EnterBase();
        }
        if(Step==1318)
        {
            P->SetActorLocation(Level.Stations[1]+FVector(-145,0,92));
            P->Menu(VM::Bench);
            P->Selected=VMArmory::Passive;
        }
        if(Step==1342)
        {
            Check(P->Screen==VM::Bench && P->Panel==VMArmory::Overview,TEXT("Armory overview capture"));
            Photo(TEXT("63-Armory"));
        }
        if(Step==1344){P->Choose(VMArmory::Passive);P->Selected=1;}
        if(Step==1361)
        {
            Check(P->Screen==VM::Bench && P->Panel==VMArmory::Passive,TEXT("passive challenge capture"));
            Photo(TEXT("63-Passive"));
        }
        if(Step==1364)
        {
            Run.PersonalChallenges=true;
            Run.Unlocked|=1<<6;
            Run.Secrets|=32;
            Run.LegacySecrets=0;
            P->SetActorLocation(Level.Stations[2]+FVector(-145,0,92));
            P->Menu(VM::Archive);
            P->Selected=4;
        }
        if(Step==1388) Photo(TEXT("63-Proof"));
        if(Step==1393)
        {
            P->Kit=FVMKit();
            Scene(0,12,4);
            Run.Stage=VM::Reward;
            P->Kit.Surges=1;
            Approach(0);
        }
        if(Step==1400)
        {
            P->Interact();
            const auto Hand=VMReward::Deal(Run,P->Kit);
            for(int I=0;I<3;++I) if(Hand[I].Kind==VMReward::EKind::Surge) P->Selected=I;
            Check(P->Screen==VM::Loot && Hand[P->Selected].Kind==VMReward::EKind::Surge,TEXT("pair acquisition preview"));
        }
        if(Step==1422) Photo(TEXT("65-Offer"));
        if(Step==1424) P->Choose(P->Selected);
        if(Step==1435)
        {
            Check(P->Kit.Surges==3,TEXT("pair acquired from final cache"));
            P->Menu(VM::Backpack);P->Panel=0;
        }
        if(Step==1448) Photo(TEXT("65-Bag"));
        if(Step>=1450 && Step<1930)
        {
            const int Pair=(Step-1450)/80,Beat=(Step-1450)%80;
            if(Beat==0)
            {
                extern void VMEnemyLineup(AVMState*,AVMPilot*,int32);
                Scene(1,5,1);
                VMEnemyLineup(this,P,1);
                Run.Stage=VM::Fight;
                Run.WaveBand=3;
                Run.Remaining=Foes.Num();
                P->Kit.Surges=3<<(Pair*2);
                P->Guard=10;
                for(auto& F:Foes){F.HP=F.MaxHP=5000;F.Wait=5;F.Freeze=3;}
                PC->SetControlRotation(FRotator(Pair==1 || Pair==3?-22.:-8.,0,0));
            }
            const FVector At=Level.Start+FVector(Pair==1?215:600,0,84);
            if(Beat==12) VMSurge::Trigger(*P,Pair*2,At);
            if(Beat==25 && Pair==0) Photo(TEXT("65-Prime"));
            if(Beat==34) VMSurge::Trigger(*P,Pair*2+1,Pair==1?P->GetActorLocation():At);
            if(Beat==(Pair==2?66:54))
            {
                float Left=0;
                Check(VMPair::Finished(*P,Left)==Pair,TEXT("paired effect active"));
                Photo(FString::Printf(TEXT("65-Combo-%d"),Pair));
            }
        }
        // Reproduce the reported Backblast and Clock Thief cards with a
        // normal Vanguard draw, then follow the second trial into combat.
        if(Step==1932)
        {
            P->Kit=FVMKit();
            P->PadActive=false;
            Run.Seed=100746;
            Run.SeenEchoes=0;
            Scene(0,1,1);
        }
        if(Step==1948) Approach(2);
        if(Step==1956){P->Interact();P->Choose(2);}
        if(Step==1970)
        {
            const int Left=VMEcho::Offer(Run,P->Kit,0),Right=VMEcho::Offer(Run,P->Kit,1);
            Check(Run.Stage==VM::Gate && P->Screen==VM::EchoVault && !P->PadActive &&
                Left==14 && Right==5,TEXT("Echo vault offers Backblast and Clock Thief"));
            const auto A=VMEcho::Instructions(Run,Left);
            const auto B=VMEcho::Instructions(Run,Right);
            Check(A.Count==2 && A.Seconds==8 && A.Steps[0].Action==VMEchoPower::Ordnance &&
                A.Steps[1].Action==VMEchoPower::Melee && A.Steps[1].Hits==3,TEXT("Backblast steps and time"));
            Check(B.Count==3 && B.Seconds==7 && B.Steps[0].Action==VMEchoPower::Weak &&
                B.Steps[1].Action==VMEchoPower::Melee && B.Steps[1].Hits==2 &&
                B.Steps[2].Action==VMEchoPower::Dash,TEXT("Clock Thief steps and time"));
            Photo(TEXT("66-Vault"));
        }
        if(Step==1974){P->PadActive=true;P->Selected=1;}
        if(Step==1984)
        {
            Check(P->PadActive && P->Screen==VM::EchoVault && P->Selected==1,TEXT("controller trial choice"));
            Photo(TEXT("66-Pad"));
        }
        if(Step==1988) P->Choose(1);
        if(Step==1995)
        {
            Check(P->Screen==VM::None && P->Kit.EchoTrial==5,TEXT("accept Clock Thief"));
            P->PadActive=false;
            SetRoom(2,2,false);
            P->Guard=8;
            Run.WaveBand=3;
        }
        if(Step>=2020 && Step<=2160)
        {
            auto TrialFrame=[&](int Progress,const TCHAR* Name)
            {
                const auto& K=P->Kit;
                Check(Run.Stage==VM::Fight && Run.Leg==2 && P->Screen==VM::None &&
                    K.EchoTrial==5 && K.EchoProgress==Progress &&
                    ((Progress>0 && Progress<4)?K.EchoSeconds>0 && K.EchoSeconds<=7:K.EchoSeconds==0) &&
                    VMEcho::Tracker(Run,K)==(Progress==4?TEXT("Complete"):TEXT("Incomplete")),Name);
                Photo(Name);
            };
            if(Step==2020) VMEcho::Event(*P,VMEchoPower::Melee);
            if(Step==2030) TrialFrame(0,TEXT("66-Start"));
            if(Step==2035) VMEcho::Event(*P,VMEchoPower::Weak);
            if(Step==2055 || Step==2100) VMEcho::Event(*P,VMEchoPower::Melee);
            if(Step==2080) TrialFrame(2,TEXT("66-Progress"));
            if(Step==2084)
            {
                P->Kit.Echoes=P->Kit.EchoBank=1;
                P->Menu(VM::Backpack);
                P->Panel=P->PageTabs()-1;
                P->Selected=0;
            }
            if(Step==2093)
            {
                Check(P->Screen==VM::Backpack && P->Kit.EchoTrial==5 && P->Kit.EchoProgress==2 &&
                    VMEcho::Tracker(Run,P->Kit)==TEXT("Incomplete"),TEXT("Echoes tab trial status"));
                Photo(TEXT("69-Checklist"));
            }
            if(Step==2097)
            {
                P->Menu(VM::None);
                P->Kit.Echoes=P->Kit.EchoBank=0;
            }
            if(Step==2120) TrialFrame(3,TEXT("66-Dash"));
            if(Step==2140) VMEcho::Event(*P,VMEchoPower::Dash);
            if(Step==2160) TrialFrame(4,TEXT("66-Clear"));
        }
        if(Step==2164)
        {
            P->Kit=FVMKit();
            VMReaction::Equip(P->Kit,VMReaction::Wildfire);
            P->Menu(VM::Backpack);
            P->Panel=P->PageTabs()-2;
            P->Selected=VMReaction::Wildfire;
        }
        if(Step==2182)
        {
            Check(P->Count()==VMReaction::Count && P->Screen==VM::Backpack,TEXT("reaction guide in backpack"));
            Photo(TEXT("67-Recipes"));
        }
        // Use actual spells and shots. Only the target positions, kit and
        // timing are scripted. A missing collision or payoff fails the replay.
        if(Step>=2190 && Step<2790)
        {
            const int Id=(Step-2190)/100,Beat=(Step-2190)%100;
            if(!Beat)
            {
                P->Kit=FVMKit();
                VMReaction::Equip(P->Kit,Id);
                Scene(0,1,1);
                Run.Stage=VM::Fight;
                Run.WaveBand=3;
                Run.Remaining=3;
                P->ReactionBursts=0;
                P->Guard=5;
                Foes.SetNum(3);
                for(int I=0;I<3;++I)
                {
                    auto& F=Foes[I];
                    F.Pos=Level.Start+FVector(I?785:646,I==0?0:I==1?192:-192,0);
                    F.Pos.Z=Level.Floor(F.Pos);
                    F.HP=F.MaxHP=5000;
                    F.Yaw=180;
                    F.Wait=9;
                    F.Arrival=1;
                    F.Freeze=2;
                }
            }
            if(Foes.IsEmpty()){Check(false,TEXT("reaction fixture target"));return;}
            const FVector Aim=(Foes[0].Pos+FVector(0,0,42)-P->Origin()).GetSafeNormal();
            PC->SetControlRotation(Aim.Rotation());
            if(Beat==15) P->UseSkill(3,Aim);
            if(Beat==57)
            {
                Check(Foes[0].Primer==VMReaction::Element(P->Kit,1) && VMReaction::Remaining(*this,Foes[0])>0,TEXT("spell sets up reaction"));
                if(!Id) Photo(TEXT("67-Primed"));
            }
            if(Beat==63) P->Shoot(Aim);
            if(Beat==75)
            {
                Check(P->LastReaction==Id && P->ReactionRoom==Run.Serial && P->ReactionBursts==1,VMReaction::Name(Id));
                Photo(FString::Printf(TEXT("67-%s"),VMReaction::Name(Id)));
            }
        }
        if(Step==2790)
        {
            // Earth always offers a gun in the opening cache. Find a seed
            // where the comparison shows a gain and a loss simultaneously.
            P->Kit=FVMKit();
            VMReaction::Equip(P->Kit,VMReaction::Stasis);
            Scene(0,1,1);
            Run.Stage=VM::Reward;
        }
        // Let the pilot process the room change before opening the cache.
        if(Step==2798)
        {
            int Pick=INDEX_NONE;
            for(int Seed=100000;Seed<100128 && Pick<0;++Seed)
            {
                Run.Seed=Seed;
                const auto Hand=VMReward::Deal(Run,P->Kit);
                for(int I=0;I<3;++I) if(Hand[I].Kind==VMReward::EKind::Gun)
                {
                    FVMKit Copy=P->Kit;
                    if(!VMReward::Apply(Hand[I],Copy)) continue;
                    const int A=VMReactionPanel::ReadyMask(P->Kit),B=VMReactionPanel::ReadyMask(Copy);
                    if((A&~B) && (B&~A)) Pick=I;
                }
            }
            Approach(0);
            P->Interact();
            P->Selected=FMath::Max(Pick,0);
            Check(Pick>=0 && P->Screen==VM::Loot,TEXT("cache previews gained and lost reactions"));
        }
        if(Step==2818)
        {
            const auto Hand=VMReward::Deal(Run,P->Kit);
            FVMKit After=P->Kit;
            const int A=VMReactionPanel::ReadyMask(After);
            VMReward::Apply(Hand[FMath::Clamp(P->Selected,0,2)],After);
            const int B=VMReactionPanel::ReadyMask(After);
            Check(P->Screen==VM::Loot && (A&~B) && (B&~A),TEXT("visible reaction trade at capture"));
            Photo(TEXT("67-Cache"));
        }
        if(Step==2824)
        {
            P->Kit=FVMKit();
            P->PadActive=false;
            Run.Seed=100746;
            Scene(0,3,3);
            Run.Stage=VM::Reward;
        }
        if(Step==2836)
        {
            Approach(0);
            P->Interact();
            const auto Hand=VMReward::Deal(Run,P->Kit);
            for(int I=0;I<3;++I) if(Hand[I].Kind==VMReward::EKind::Path && Hand[I].Id==0) P->Selected=I;
        }
        if(Step==2854)
        {
            Check(P->Screen==VM::Loot,TEXT("class path choice in boss cache"));
            Photo(TEXT("68-Choice"));
        }
        if(Step==2858) P->Choose(P->Selected);
        if(Step==2870)
        {
            Check(VMFollow::IdFor(P->Kit)==0,TEXT("Ramjet from boss cache"));
            P->Menu(VM::Backpack);
            P->Panel=0;
        }
        if(Step==2886) Photo(TEXT("68-Kit"));

        // Exercise the six inputs through the real combat handlers. Enemy
        // positions and kit are controlled, but no trigger events are injected.
        constexpr int Paths[]={0,1,2,6,8,15,12,18};
        constexpr int EndMoves=2900+185*UE_ARRAY_COUNT(Paths);
        if(Step>=2900 && Step<EndMoves)
        {
            const int Id=Paths[(Step-2900)/185],Beat=(Step-2900)%185;
            const auto Need=VMFollow::Info(Id).Action;
            if(!Beat)
            {
                P->Kit=FVMKit();
                auto& K=P->Kit;
                K.Op=Id/2;
                K.Path=Id%2;
                K.Rank=1;
                K.Alt=Id==6;
                K.Power=3;
                Scene(0,1,1);
                Run.Stage=VM::Fight;
                Run.WaveBand=3;
                Run.Remaining=3;
                P->FollowBursts=0;
                P->Guard=6;
                Foes.SetNum(3);
                for(int I=0;I<3;++I)
                {
                    auto& F=Foes[I];
                    F.Pos=Level.Start+FVector(I?737:554,I==0?0:I==1?185:-185,0);
                    F.Pos.Z=Level.Floor(F.Pos);
                    F.HP=F.MaxHP=5000;
                    F.Yaw=180;
                    F.Wait=9;
                    F.Arrival=1;
                    F.Freeze=5;
                }
            }
            if(Foes.IsEmpty()){Check(false,TEXT("class move target"));return;}
            if(Beat==42 && Need==VMFollow::Melee)
            {
                Foes[0].Pos=P->GetActorLocation()+FVector(205,0,0);
                Foes[0].Pos.Z=Level.Floor(Foes[0].Pos);
                Foes[0].RecoilTravel=FVector::ZeroVector;
            }
            const FVector Point=Need==VMFollow::Eye && Puppets.Num()?Puppets[0].Model.WeakSpot():Foes[0].Pos+FVector(0,0,42);
            const FVector Aim=(Point-P->Origin()).GetSafeNormal();
            PC->SetControlRotation(Aim.Rotation());
            if(Beat==8 && Need==VMFollow::Reload) P->Act(0,0,Aim);
            if(Beat==15) P->Act(4,0,Aim);
            if(Beat==62)
            {
                Check(P->Follow.Id==Id && VMFollow::Remaining(*P)>0,TEXT("active arms class follow-up"));
                if(!Id) Photo(TEXT("68-Ready"));
            }
            if(Beat==70)
            {
                switch(Need)
                {
                case VMFollow::Melee: P->Act(2,0,Aim); break;
                case VMFollow::Reload: P->Act(1,0,Aim); break;
                case VMFollow::Ordnance: P->Act(3,0,Aim); break;
                case VMFollow::Dash: P->TryDash(1,0); break;
                case VMFollow::Shot:
                case VMFollow::Eye: P->Scoped=true;P->Act(0,0,Aim);break;
                }
            }
            if(Beat==(Need==VMFollow::Reload?168:83))
            {
                Check(P->FollowBursts==1 && P->FollowReceipt==Id && !VMFollow::Remaining(*P),TEXT("one class move on confirmed input"));
                Photo(FString::Printf(TEXT("68-Move-%d"),Id));
            }
        }
        // Replay both trials using the real hit, grenade and dash paths.
        // Status stays the same while waiting, casting and making partial progress.
        if(Step>=EndMoves && Step<EndMoves+500)
        {
            const bool Clock=Step>=EndMoves+250;
            const int Beat=(Step-EndMoves)%250;
            if(!Beat)
            {
                P->Kit=FVMKit();
                P->Kit.EchoTrial=Clock?5:14;
                P->Skill=P->Grenade=0;
                Run.Seed=100746;
                SetRoom(2,2,false);
                P->Guard=10;
            }
            if(Beat==19 && !Clock)
            {
                Check(!Run.WaveBand && !P->Kit.EchoProgress && VMEcho::Tracker(Run,P->Kit)==TEXT("Incomplete"),
                    TEXT("Echo stays incomplete on the landing pad"));
                Photo(TEXT("68-Wait"));
            }
            if(Beat==25)
            {
                Run.WaveBand=3;
                Foes.SetNum(1);
                auto& F=Foes[0];
                F.Pos=Level.Start+FVector(221,0,0);
                F.Pos.Z=Level.Floor(F.Pos);
                F.HP=F.MaxHP=5000;
                F.Arrival=1;
                F.Yaw=180;
                F.Freeze=6;
                F.Wait=9;
            }
            if(Beat>=25 && !Foes.IsEmpty() && Puppets.Num())
            {
                const FVector Point=Clock && Beat<=51?Puppets[0].Model.WeakSpot():Foes[0].Pos+FVector(0,0,42);
                const FVector Aim=(Point-P->Origin()).GetSafeNormal();
                PC->SetControlRotation(Aim.Rotation());
                if(Beat==50){P->Scoped=Clock;P->Act(Clock?0:3,0,Aim);}
                if(Beat==61)
                {
                    Check(P->Kit.EchoProgress==1,TEXT("first Echo move starts timer"));
                    if(!Clock)
                    {
                        Check(P->ThrowTime>0 && VMEcho::Tracker(Run,P->Kit)==TEXT("Incomplete"),
                            TEXT("throw shows status only"));
                        Photo(TEXT("70-Throw"));
                    }
                }
                if(Beat==95 && !Clock)
                {
                    Check(P->ThrowTime<=0 && VMEcho::Tracker(Run,P->Kit)==TEXT("Incomplete"),
                        TEXT("free hand keeps the same trial status"));
                    Photo(TEXT("70-Swing"));
                }
                if(Beat==100 || Beat==150 || (Beat==200 && !Clock)) P->Act(2,0,Aim);
                if(Beat==170 && !Clock) Photo(TEXT("68-Backblast"));
                if(Beat==200 && Clock) P->TryDash(1,0);
            }
            if(Beat==225) Check(P->Kit.EchoProgress==4 && !P->Kit.EchoSeconds &&
                VMEcho::Tracker(Run,P->Kit)==TEXT("Complete"),Clock?
                TEXT("Clock Thief with an eye shot, two swings and a dash"):TEXT("Backblast with a throw and three swings"));
        }
        // Check the depot forecast, then replay a full hunt for each crown.
        // Spawn real enemies and stage them on the clear deployment apron.
        if(Step==EndMoves+500)
        {
            P->Kit=FVMKit();
            Run.Seed=100746;
            Scene(0,4,4);
        }
        if(Step==EndMoves+516){Approach(2);P->Interact();P->Selected=1;}
        if(Step==EndMoves+530)
        {
            Check(P->Screen==VM::RouteMap && VMCrown::Offer(Run,5,1)>=0 &&
                VMCrown::Offer(Run,5,1)!=VMCrown::Offer(Run,5,2),TEXT("depot offers two distinct crown hunts"));
            Photo(TEXT("69-Map"));
        }
        constexpr int FirstCrown=EndMoves+540,PerCrown=166,EndCrowns=FirstCrown+VMCrown::Count*PerCrown;
        if(Step>=FirstCrown && Step<EndCrowns)
        {
            const int Id=(Step-FirstCrown)/PerCrown,Beat=(Step-FirstCrown)%PerCrown;
            if(!Beat)
            {
                P->Kit=FVMKit();
                Run.Seed=100000;
                while(Run.Seed<101000 && VMCrown::Offer(Run,5,1)!=Id) ++Run.Seed;
                Scene(0,5,1);
                Run.ChoiceBits|=2<<8;
                Run.Stage=VM::Fight;
                Run.WaveBand=3;
                P->Skill=P->Grenade=0;
                P->Guard=10;
                P->CrownBursts=0;
                Run.Remaining=Pending=OpeningBudget=3;
                for(int I=0;I<3;++I) SpawnFoe(false);
                Check(Foes.Num()==3 && Foes[0].Crown<0 && Foes[1].Crown<0 && Foes[2].Crown==Id &&
                    VMCrown::Active(*this)<0,TEXT("the third arrival carries the forecast crown"));
                for(int I=0;I<Foes.Num();++I)
                {
                    auto& F=Foes[I];
                    F.Pos=Level.Start+FVector(I==2?680:795,I==2?0:I?268:-268,0);
                    F.Pos.Z=Level.Floor(F.Pos);
                    F.MaxHP=5000;
                    F.HP=I==2?5000:2000;
                    F.Shield=F.MaxShield=0;
                    F.Yaw=180;
                    F.Arrival=1;
                    F.Wait=9;
                    if(I!=2) F.Freeze=5;
                }
            }
            if(Foes.Num()!=3){Check(false,TEXT("crown hunt targets"));return;}
            const int Focus=Beat>=115 && Id==VMCrown::Storm?0:2;
            const FVector Point=Puppets.IsValidIndex(Focus) && Foes[Focus].HP>0?
                Puppets[Focus].Model.WeakSpot():Foes[Focus].Pos+FVector(0,0,70);
            const FVector Aim=(Point-P->Origin()).GetSafeNormal();
            PC->SetControlRotation(Aim.Rotation());
            if(Beat==65)
            {
                Check(Foes[2].CrownCast>0,TEXT("crown cast visible before impact"));
                Photo(FString::Printf(TEXT("69-Crown-%d"),Id));
            }
            if(Beat==76 || (Beat==122 && Id==VMCrown::Storm))
            {
                P->Scoped=true;
                P->Act(0,0,Aim);
                P->Scoped=false;
            }
            if(Beat==80) Check(Foes[2].CrownCast==0 && Foes[2].Freeze>0,TEXT("eye shot breaks crown cast"));
            if(Beat==91) DamageFoe(2,20000,VM::Kinetic,P);
            if(Beat==100) Check(VMCrown::Active(*this)==Id && P->CrownReceipt==Id &&
                P->CrownSerial==Run.Serial,TEXT("elite kill grants the matching crown"));
            if(Beat==112 && Id==VMCrown::Storm) Photo(TEXT("69-Claim"));
            if(Beat==129 && Id==VMCrown::Storm)
            {
                Check(P->CrownBursts==1 && P->CrownUntil>VMCrown::Now(*this) && Foes[1].HP<2000,
                    TEXT("eye shot after claiming Storm arcs to the other target"));
                Photo(TEXT("69-Storm"));
            }
        }
        // Buy the actual first weapon on the depot shelf and inspect its
        // trait in the bag. The field card then compares a different gun.
        if(Step==EndCrowns)
        {
            P->Kit=FVMKit();
            P->Kit.Money=999;
            Run.Seed=100746;
            Scene(0,4,4);
        }
        if(Step==EndCrowns+17)
        {
            Approach(0);
            P->Interact();
            P->Panel=1;
            P->Selected=0;
        }
        if(Step==EndCrowns+29)
        {
            Check(P->Screen==VM::Shop && P->Panel==1,TEXT("inspect a found gun"));
            Photo(TEXT("71-Stock"));
        }
        if(Step==EndCrowns+32) P->Choose(0);
        if(Step==EndCrowns+41)
        {
            Check(P->Kit.GunRoll.Level>0 && VMWeaponTrait::Enabled(*P),TEXT("shop equips gun trait"));
            P->Menu(VM::Backpack); P->Panel=0;
        }
        if(Step==EndCrowns+52) Photo(TEXT("71-Kit"));
        if(Step==EndCrowns+55)
        {
            P->Menu(VM::None);
            P->SetActorLocation(Level.Start+FVector(0,0,94),false,nullptr,ETeleportType::TeleportPhysics);
            PC->SetControlRotation(FRotator(-38,0,0));
            FRandomStream Random(710);
            Drops.Reset();
            FVMDrop NewGun;
            NewGun.Gun=13;
            NewGun.Tier=3;
            NewGun.Mod=5;
            NewGun.Roll=FVMRoll::Make(Random,VMGear::Firearm,13,3);
            NewGun.Ammo=16;
            AddDrop(NewGun,Level.Start+FVector(172,0,0));
        }
        if(Step==EndCrowns+70)
        {
            Check(P->NearestDrop()>=0,TEXT("found gun field inspection"));
            Photo(TEXT("71-Field"));
        }
        // Render a full combat record and both outcomes in an isolated review.
        // A prepared loadout supplies totals. Hits go through Wound and Finish.
        if(Step==EndCrowns+75)
        {
            Run.Seed=100746;
            Scene(0,2,3);
            P->Kit=FVMKit();
            P->Kit.Op=12; // Relay, standard Freeze pulse
            P->Kit.HP=P->Kit.MaxHP();
            Run.Stage=VM::Fight;
            Run.Remaining=1;
            Run.WaveBand=3;
            SpawnIndex=0;
            const FVector Pad=VMObjective::Nodes(this)[0].Pos;
            P->SetActorLocation(Pad+FVector(-135,0,92),false,nullptr,ETeleportType::TeleportPhysics);
            PC->SetControlRotation(FRotator(-10,0,0));
            Foes.SetNum(1);
            auto& Blocker=Foes[0];
            Blocker.Pos=Pad+FVector(70,0,0);
            Blocker.Pos.Z=Level.Floor(Blocker.Pos);
            Blocker.HP=Blocker.MaxHP=850;
            Blocker.Arrival=1;
            Blocker.Type=1;
            Blocker.Wait=8;
            P->Guard=5;
        }
        if(Step==EndCrowns+97)
        {
            Check(Run.ObjectiveTime>0 && Run.Charge==0,TEXT("relay identifies a blocking enemy"));
            Photo(TEXT("72-Blocked"));
        }
        if(Step==EndCrowns+101)
        {
            P->Skill=0;
            P->Act(4,0,FVector::ForwardVector);
        }
        if(Step==EndCrowns+114)
        {
            Check(Run.ObjectiveTime==0 && Run.Charge>0 && Foes.IsValidIndex(0) && Foes[0].Freeze>0 &&
                P->Kit.Output.Active>0,TEXT("Relay's Freeze pulse releases the pad and credits the active"));
            Photo(TEXT("72-Capture"));
        }
        if(Step==EndCrowns+125)
        {
            Scene(1,6,3);
            Run.Stage=VM::Fight;
            Run.Remaining=1;
            Run.ChoiceBits=(3<<2)|(2<<8)|(3<<10);
            RunClock=367;
            Run.Elapsed=367; Run.PriorSeconds=518;
            Run.Pushes=1; Run.Stake=3; Run.Kills=138; Run.PriorKills=170;
            auto& K=P->Kit;
            K=FVMKit();
            K.Output.Gun=29438; K.Output.Melee=5120; K.Output.Ordnance=11158;
            K.Output.Active=4806; K.Output.Trait=4290; K.Output.Effects=8730;
            K.Output.Activations=33; K.Output.Cores=7; K.Output.CoreDamage=2600;
            K.DamageDone=63542; K.DamageTaken=382;
            K.Earned=840; K.Money=193; K.WeakHits=118; K.Frags=138;
            K.Mod=3; K.Tier=4; K.Path=0; K.Rank=2;
            FRandomStream Gear(728);
            K.GunRoll=FVMRoll::Make(Gear,VMGear::Firearm,0,4);
            K.Ammo=K.MaxAmmo();
            K.HP=49; K.Relics=1<<5;
            P->Guard=0;
            FVMFoe Attacker;
            Attacker.Pattern=VMNav::Rush; Attacker.Type=1;
            P->Wound(36,FVMThreat::Enemy(Run,Attacker));
            P->Guard=0;
            RunClock+=1.75f;
            P->Wound(54,FVMThreat::Arena(Run));
        }
        if(Step==EndCrowns+134)
        {
            FVMFoe Boss;
            Boss.Pattern=VMNav::Lance; Boss.Type=2; Boss.Boss=true;
            P->Guard=0;
            RunClock+=3.25f;
            P->Wound(100,FVMThreat::Enemy(Run,Boss));
        }
        if(Step==EndCrowns+151)
        {
            Check(Run.Stage==VM::Lost && P->LastStand.Num()==3 && P->LastStand[1].Saved &&
                P->LastStand[0].Down && !History.IsEmpty() && !History[0].Loadouts.IsEmpty() &&
                History[0].Loadouts[0].Highlight.Contains(TEXT("Downed by")),
                TEXT("wipe timeline, rescue and saved highlight"));
            Photo(TEXT("72-Down"));
        }
        if(Step==EndCrowns+157)
        {
            Scene(1,6,3);
            Run.ChoiceBits=(3<<2)|(2<<8)|(3<<10)|(2<<16)|(2<<18);
            P->PadActive=true;
            Finish(true,false);
        }
        if(Step==EndCrowns+181)
        {
            Check(Run.Stage==VM::Extracted && P->LastStand.IsEmpty(),TEXT("extraction clears down report"));
            Photo(TEXT("72-Extract"));
        }
        if(Step==EndCrowns+191)
        {
            P->PadActive=false;
            P->Kit=FVMKit();
            Run.Seed=100746;
            Scene(0,2,3);
            Run.Stage=VM::Reward;
        }
        if(Step==EndCrowns+210)
        {
            // Find a real early ordnance offer using a fresh Vanguard loadout.
            Approach(0);
            int32 Choice=INDEX_NONE;
            for(int32 N=0;N<100 && Choice<0;++N)
            {
                Run.Seed=100746+N;
                const auto Hand=VMReward::Deal(P->ViewRun(),P->Kit);
                for(int I=0;I<3;++I)
                    if(Hand[I].Kind==VMReward::EKind::Grenade || Hand[I].Kind==VMReward::EKind::Spell) Choice=I;
            }
            P->Interact();
            Check(Choice>=0 && P->Screen==VM::Loot,TEXT("inspect core from early cache"));
            P->Selected=FMath::Max(0,Choice);
            UE_LOG(LogTemp,Display,TEXT("VM CORE OFFER seed=%d slot=%d"),Run.Seed,Choice);
        }
        if(Step==EndCrowns+217) Photo(TEXT("73-Cache"));
        if(Step==EndCrowns+221) P->Choose(P->Selected);
        if(Step==EndCrowns+229)
        {
            Check(P->Kit.PowerRoll.Level>0,TEXT("equipped found ordnance"));
            P->Menu(VM::Backpack); P->Panel=0;
        }
        if(Step==EndCrowns+237) Photo(TEXT("73-Bag"));
        if(Step==EndCrowns+242)
        {
            P->Menu(VM::None);
            P->SetActorLocation(Level.Start+FVector(0,0,94),false,nullptr,ETeleportType::TeleportPhysics);
            PC->SetControlRotation(FRotator(-38,0,0));
            FRandomStream Random(730);
            Drops.Reset();
            FVMDrop Found;
            Found.Power=4;
            Found.Tier=3;
            Found.Roll=FVMRoll::Make(Random,VMGear::Ordnance,4,3);
            AddDrop(Found,Level.Start+FVector(172,0,0));
        }
        if(Step==EndCrowns+253) Photo(TEXT("73-Pickup"));
        if(Step==EndCrowns+259)
        {
            P->Kit.Money=990;
            Scene(0,4,4);
        }
        if(Step==EndCrowns+278)
        {
            Approach(0);
            P->Interact();
            P->Panel=1;
            int32 Choice=INDEX_NONE;
            for(int32 I=0;I<VMFabricator::Slots;++I)
            {
                const auto O=VMFabricator::Offer(P->ViewRun(),P->Kit,I);
                if(!O.Trim && (O.Card.Kind==VMReward::EKind::Grenade || O.Card.Kind==VMReward::EKind::Spell)) Choice=I;
            }
            Check(Choice>=0 && P->Screen==VM::Shop,TEXT("inspect core at fabricator"));
            P->Selected=FMath::Max(0,Choice);
        }
        if(Step==EndCrowns+288) Photo(TEXT("73-Shop"));
        // The first Earth vault on this seed deals the two reported trials to Vanguard.
        if(Step==EndCrowns+299)
        {
            P->Kit=FVMKit();
            P->PadActive=false;
            Run.Seed=101752;
            Run.SeenEchoes=0;
            Scene(0,1,1);
        }
        if(Step==EndCrowns+315) Approach(2);
        if(Step==EndCrowns+323){P->Interact();P->Choose(1);}
        if(Step==EndCrowns+337)
        {
            const int Left=VMEcho::Offer(Run,P->Kit,0),Right=VMEcho::Offer(Run,P->Kit,1);
            Check(P->Screen==VM::EchoVault && Left==15 && Right==0,TEXT("Vanguard draws Aurora and Trailblaze"));
            Check(VMEcho::Description(Run,P->Kit,Left)==TEXT("Land 3 melee hits within 8 seconds of using Breach pulse."),
                TEXT("Aurora sentence names the equipped ability, hit count and time"));
            Check(VMEcho::Description(Run,P->Kit,Right)==TEXT("Dash on the ground, land 3 eye shots, and finish with a melee hit, all within 7 seconds."),
                TEXT("Trailblaze sentence keeps the dash, eye shots and melee hit in order"));
            Photo(TEXT("74-Trials"));
        }
        if(Step==EndCrowns+348)
        {
            P->Kit=FVMKit();
            Scene(0,2,3);
            Run.Stage=VM::Reward;
        }
        if(Step==EndCrowns+368)
        {
            Approach(0);
            int32 Choice=INDEX_NONE;
            for(int32 N=0;N<150 && Choice<0;++N)
            {
                Run.Seed=100746+N;
                const auto Hand=VMReward::Deal(P->ViewRun(),P->Kit);
                for(int I=0;I<3;++I) if(Hand[I].Kind==VMReward::EKind::Melee) Choice=I;
            }
            P->Interact();
            Check(Choice>=0 && P->Screen==VM::Loot,TEXT("found blade offered in early cache"));
            P->Selected=FMath::Max(0,Choice);
            UE_LOG(LogTemp,Display,TEXT("VM BLADE OFFER seed=%d slot=%d"),Run.Seed,Choice);
        }
        if(Step==EndCrowns+375) Photo(TEXT("75-Cache"));
        if(Step==EndCrowns+379) P->Choose(P->Selected);
        if(Step==EndCrowns+387)
        {
            Check(VMBlade::Enabled(*P) && !P->BladeHits,TEXT("new blade starts uncharged"));
            FRandomStream Random(751);
            P->Kit.PowerRoll=FVMRoll::Make(Random,VMGear::Ordnance,P->Kit.Power,2);
            P->Menu(VM::Backpack); P->Panel=0;
        }
        if(Step==EndCrowns+395) Photo(TEXT("75-Bag"));
        if(Step==EndCrowns+400)
        {
            P->Menu(VM::None);
            P->SetActorLocation(Level.Start+FVector(0,0,94),false,nullptr,ETeleportType::TeleportPhysics);
            PC->SetControlRotation(FRotator(-38,0,0));
            FRandomStream Random(752);
            Drops.Reset();
            FVMDrop Found;
            Found.Blade=4;
            Found.Tier=3;
            Found.Roll=FVMRoll::Make(Random,VMGear::Melee,4,3);
            AddDrop(Found,Level.Start+FVector(172,0,0));
        }
        if(Step==EndCrowns+411) Photo(TEXT("75-Pickup"));
        if(Step==EndCrowns+417)
        {
            P->Kit.Money=990;
            Scene(0,4,4);
        }
        if(Step==EndCrowns+436)
        {
            Approach(0);
            int32 Choice=INDEX_NONE;
            for(int32 N=0;N<100 && Choice<0;++N)
            {
                Run.Seed=100746+N;
                for(int32 I=0;I<VMFabricator::Slots;++I)
                {
                    const auto O=VMFabricator::Offer(P->ViewRun(),P->Kit,I);
                    if(!O.Trim && O.Card.Kind==VMReward::EKind::Melee) Choice=I;
                }
            }
            P->Interact();
            P->Panel=1;
            Check(Choice>=0 && P->Screen==VM::Shop,TEXT("inspect found blade at fabricator"));
            P->Selected=FMath::Max(0,Choice);
        }
        if(Step==EndCrowns+446)
        {
            const auto Stock=VMFabricator::Offer(P->ViewRun(),P->Kit,P->Selected);
            Check(P->Panel==1 && Stock.Card.Kind==VMReward::EKind::Melee && Stock.Card.Roll.Level>0,
                TEXT("fabricator preview shows a found blade"));
            Photo(TEXT("75-Shop"));
        }
        if(Step==EndCrowns+454) {P->Panel=0; P->Selected=2;}
        if(Step==EndCrowns+462) Photo(TEXT("76-Service"));
        if(Step==EndCrowns+469) Scene(0,2,3);
        if(Step==EndCrowns+488)
        {
            // Same grenade, lower level, wider blast and a different control effect.
            P->Kit.Power=0;
            P->Kit.PowerRoll={2,405,214};
            P->SetActorLocation(Level.Start+FVector(0,0,94),false,nullptr,ETeleportType::TeleportPhysics);
            PC->SetControlRotation(FRotator(-38,0,0));
            Drops.Reset();
            FVMDrop Found;
            Found.Power=0;
            Found.Tier=1;
            Found.Roll={1,308,225};
            AddDrop(Found,Level.Start+FVector(172,0,0));
        }
        if(Step==EndCrowns+499) Photo(TEXT("76-Shatter"));
        if(Step==EndCrowns+505) {P->PadActive=true; P->HighContrast=true; P->HudScale=1.15f;}
        if(Step==EndCrowns+511) Photo(TEXT("76-Contrast"));
        if(Step==EndCrowns+517)
        {
            P->HudScale=1.f;
            P->HighContrast=false;
            FRandomStream Random(761);
            Drops.Reset();
            FVMDrop Found;
            Found.Gun=3;
            Found.Mod=2;
            Found.Tier=4;
            Found.Roll=FVMRoll::Make(Random,VMGear::Firearm,Found.Gun,Found.Tier);
            AddDrop(Found,Level.Start+FVector(172,0,0));
        }
        if(Step==EndCrowns+526) Photo(TEXT("76-Rifle"));
        if(Step==EndCrowns+533) P->Menu(VM::Pause);
        if(Step==EndCrowns+541) Photo(TEXT("76-Pause"));
        if(Step==EndCrowns+548) P->Menu(VM::Settings);
        if(Step==EndCrowns+556) Photo(TEXT("76-Settings"));
        if(Step==EndCrowns+562) P->Menu(VM::Keys);
        if(Step==EndCrowns+570) Photo(TEXT("76-Controls"));
        if(Step==EndCrowns+576) P->Menu(VM::Squad);
        if(Step==EndCrowns+584) Photo(TEXT("76-Squad"));
        if(Step==EndCrowns+592)
        {
            P->PadActive=false;
            P->Kit=FVMKit();
            Run.Seed=100746;
            Scene(0,4,4);
        }
        if(Step==EndCrowns+607){Approach(2);P->Interact();P->Selected=2;}
        if(Step==EndCrowns+614) Photo(TEXT("77-Risk"));
        if(Step==EndCrowns+619) P->Choose(2);
        if(Step==EndCrowns+626)
        {
            Check(Run.Leg==5 && VMPressure::Hard(Run),TEXT("second fork starts a Hard assault"));
            Run.Remaining=Pending=0;
            Run.Stage=VM::Reward;
        }
        if(Step==EndCrowns+631)
        {
            Approach(0);
            P->Interact();
            const auto Cards=VMReward::Deal(Run,P->Kit);
            P->Selected=VMReward::BonusSlot(Run,Cards);
            Check(P->Screen==VM::Loot && P->Selected>=0,TEXT("Hard grants an elite choice on clear"));
        }
        if(Step==EndCrowns+638)
        {
            Check(P->Screen==VM::Loot,TEXT("elite offer stays open for inspection"));
            Photo(TEXT("77-Elite"));
        }
        if(Step==EndCrowns+646){P->Menu(VM::None);Run.Stage=VM::Gate;Approach(2);P->Interact();}
        if(Step==EndCrowns+654) Photo(TEXT("77-Finale"));
        if(Step==EndCrowns+660)
        {
            P->Choose(0);
            Check(P->Screen==VM::EchoVault && Run.Leg==5,TEXT("final approach offers a trial before travel"));
            P->Choose(2);
        }
        if(Step==EndCrowns+670)
        {
            Check(Run.Leg==6 && Run.FinalBoss() && Run.Departure() && VMPressure::Hard(Run),
                TEXT("finale inherits the second fork and ends the visit"));
            EnterBase();
            Run.CanResume=false;
            Run.Furthest=2;
            Run.Conquered=Run.Visited=0;
            Run.Itinerary=0;
        }
        if(Step==EndCrowns+680){Approach(3);P->Interact();}
        if(Step==EndCrowns+688)
        {
            Check(P->Screen==VM::Launch,TEXT("launch terminal shows travel atlas"));
            Photo(TEXT("78-Atlas"));
        }
        if(Step==EndCrowns+693)
        {
            Run.Seed=100004;
            Run.Itinerary=VMTravel::Roll(Run.Seed);
            Run.CanResume=true;
            Run.SavedWorld=1;
            Run.SavedLeg=4;
            Run.SavedCount=1;
            Run.Visited=(1<<1)|(1<<6);
            Run.Conquered=1<<1;
            P->Selected=6;
        }
        if(Step==EndCrowns+702)
        {
            Check(P->Screen==VM::Launch && P->Selected==6,TEXT("atlas shows suspended itinerary"));
            Photo(TEXT("78-Continue"));
        }
        if(Step==EndCrowns+709)
        {
            Run.CanResume=false;
            Scene(0,6,3);
        }
        if(Step==EndCrowns+732){Approach(2);P->Interact();P->Selected=1;}
        if(Step==EndCrowns+740) Photo(TEXT("78-Departure"));
        if(Step==EndCrowns+745) Scene(1,1,1);
        if(Step==EndCrowns+765){Approach(2);P->Interact();P->Selected=2;}
        if(Step==EndCrowns+773) Photo(TEXT("78-Deimos"));
        constexpr int Portraits=EndCrowns+780;
        if(Step>=Portraits && Step<Portraits+360)
        {
            const int Id=(Step-Portraits)/36,Beat=(Step-Portraits)%36;
            if(!Beat)
            {
                constexpr int Stops[]={0,0,1,2,3,5,1,2,3,4};
                Run.Seed=(Id==1 || (Id>=6 && Id<=8))?100004:100010;
                Run.Itinerary=VMTravel::Roll(Run.Seed);
                Scene(Stops[Id],3,3);
                Check(Run.Destination()==Id,TEXT("portrait destination matches itinerary"));
            }
            if(Beat==19)
            {
                extern void VMFamilyLineup(AVMState*,AVMPilot*);
                VMFamilyLineup(this,P);
            }
            if(Beat==29) Photo(FString::Printf(TEXT("78-Bosses-%d"),Id));
        }
        if(Step==Portraits+360){Test=false;FPlatformMisc::RequestExitWithStatus(false,Errors?3:0);}
        return;
    }
    if(Snaps && FParse::Param(FCommandLine::Get(),TEXT("VMLoadoutReview")))
    {
        if(Step==12){P->Menu(VM::Bench);P->MessageTime=0;}
        if(Step==32) Photo(TEXT("46-Loadout"));
        if(Step==34) P->Choose(VMArmory::Active);
        if(Step==35) P->Selected=1;
        if(Step==47) Photo(TEXT("46-Active"));
        if(Step==49){VMArmory::Back(*P);P->Choose(VMArmory::Passive);P->Selected=1;}
        if(Step==60) Photo(TEXT("46-Passive"));
        if(Step==62){VMArmory::Back(*P);P->Choose(VMArmory::Gun);P->Selected=1;}
        if(Step==78) Photo(TEXT("46-Guns"));
        if(Step==80){P->Menu(VM::Roster);P->Selected=8;}
        if(Step==96) Photo(TEXT("46-Secret"));
        if(Step==98){P->Menu(VM::Archive);P->Selected=1;}
        if(Step==114) Photo(TEXT("46-Recruit"));
        if(Step==116){P->Panel=2;P->Selected=1;}
        if(Step==132) Photo(TEXT("46-Blade"));
        if(Step==134){P->Selected=2;}
        if(Step==150) Photo(TEXT("46-Sealed"));
        if(Step==152){P->Panel=1;P->Selected=0;P->First=8;}
        if(Step==168) Photo(TEXT("46-Scroll"));
        if(Step==172){Test=false; FPlatformMisc::RequestExitWithStatus(false,0);}
        return;
    }
    if(Snaps && FParse::Param(FCommandLine::Get(),TEXT("VMProgressReview")))
    {
        if(Step==12)
        {
            Run.XP=610; Run.Points=7; Run.Mastery=1;
            P->Menu(VM::Bench); P->Choose(VMArmory::Active); P->Selected=1;
        }
        if(Step==32) Photo(TEXT("45-Abilities"));
        if(Step==36){P->Menu(VM::Archive); P->Selected=6;}
        if(Step==56) Photo(TEXT("45-Secret"));
        if(Step==60)
        {
            P->Menu(VM::None);
            Launch(0,false,false);
            SetRoom(6,2);
            Grant();
            FRandomStream Chance(46817);
            P->Kit.GunRoll=FVMRoll::Make(Chance,VMGear::Firearm,0,2);
            P->Kit.Tier=2;
            P->Kit.BladeRoll=FVMRoll::Make(Chance,VMGear::Melee,0,1);
            P->Kit.PowerRoll=FVMRoll::Make(Chance,VMGear::Ordnance,0,1);
            P->MessageTime=0;
        }
        if(Step==68){ Run.Countdown=0; P->Menu(VM::Backpack); }
        if(Step==80) Photo(TEXT("45-Gear"));
        if(Step==84)
        {
            P->Menu(VM::Loot);
            const auto Cards=VMReward::Deal(Run,P->Kit);
            for(int J=0;J<3;++J) if(Cards[J].Roll.Level) P->Selected=J;
        }
        if(Step==104) Photo(TEXT("45-Cache"));
        if(Step==109){Test=false; FPlatformMisc::RequestExitWithStatus(false,0);}
        return;
    }
    if(Snaps && FParse::Param(FCommandLine::Get(),TEXT("VMOperatorReview")))
    {
        // The default review preserves fresh-profile secrets. The artist's
        // opt-in pass uses VMVerify's in-memory account and separate output.
        bool Wardrobe=false;
#if !UE_BUILD_SHIPPING
        Wardrobe=FParse::Param(FCommandLine::Get(),TEXT("VMWardrobeReview"));
#endif
        if(Step<12) return;
        constexpr int Count=UE_ARRAY_COUNT(VM::Ops);
        const int Slot=(Step-12)/24;
        if(Slot>=Count)
        {
            UE_LOG(LogTemp,Display,TEXT("VM ROSTER COMPLETE operators=%d"),Count);
            Test=false;
            FPlatformMisc::RequestExitWithStatus(false,0);
            return;
        }
        if(Step==12)
        {
            if(Wardrobe) Run.Unlocked=(1<<Count)-1;
            P->Menu(VM::Roster);
        }
        P->Selected=Slot;
        P->First=FMath::Clamp(Slot-4,0,Count-9);
        if((Step-12)%24==20)
            Photo(FString::Printf(TEXT("%s-%02d"),Wardrobe?TEXT("Wardrobe"):TEXT("Operator"),Slot));
        return;
    }
    auto Key=[&](FKey K,bool Down){
        P->Auto=false;
        PC->InputKey(FInputKeyEventArgs::CreateSimulated(K,Down?IE_Pressed:IE_Released,Down?1.f:0.f));
    };
    auto StandAt=[&](int I){
        P->GetCharacterMovement()->StopMovementImmediately();
        P->SetActorLocation(Level.Stations[I]+FVector(-147,0,92));
        PC->SetControlRotation(FRotator::ZeroRotator);
        P->View(.016f,0,0);
    };
    if(FParse::Param(FCommandLine::Get(),TEXT("VMChartTest")))
    {
        P->Auto=false;
        auto Press=[&](int32 When,FKey Input)
        {
            if(Step==When || Step==When+2) Key(Input,Step==When);
        };
        if(Step==10)
        {
            P->Menu(VM::None);
            Run.World=0;
            Run.Seed=481537;
            Run.VisitVersion=FVMRun::CurrentVisit;
            SetRoom(1,1,false);
            Run.Remaining=Pending=0;
            Run.Stage=VM::Gate;
            Run.Countdown=0;
        }
        if(Step==16) StandAt(2);
        Press(21,EKeys::E);
        if(Step==26) Check(P->Screen==VM::RouteMap && P->Selected==1 && P->Count()==3,TEXT("use opens map at medium"));
        Press(28,EKeys::Three);
        if(Step==33) Check(P->Screen==VM::RouteMap && P->Selected==2 && Run.Leg==1,TEXT("number selects without travel"));
        Press(35,EKeys::Escape);
        if(Step==40) Check(P->Screen==VM::None && Run.Stage==VM::Gate && !Run.ChoiceBits,TEXT("cancel route unchanged"));
        Press(44,EKeys::E);
        Press(50,EKeys::Gamepad_DPad_Up);
        if(Step==55) Check(P->Selected==0 && P->Screen==VM::RouteMap,TEXT("controller inspects easy route"));
        Press(56,EKeys::Gamepad_FaceButton_Right);
        if(Step==61) Check(P->Screen==VM::None && Run.Stage==VM::Gate,TEXT("controller dismisses route"));
        Press(62,EKeys::E);
        Press(68,EKeys::Gamepad_DPad_Down);
        Press(74,EKeys::Gamepad_FaceButton_Bottom);
        if(Step==76) Check(P->Screen==VM::EchoVault && Run.Leg==1,TEXT("route waits for personal trial"));
        Press(77,EKeys::Three);
        if(Step==80)
        {
            Check(Run.Stage==VM::Fight && Run.Leg==2 && Run.Route==2 && Run.ChoiceBits==(3<<2) &&
                P->Screen==VM::None && P->RoutePreviews.IsEmpty(),TEXT("skip commits hard once"));
            Run.Remaining=Pending=0;
            Run.Stage=VM::Gate;
            Run.Countdown=0;
            StandAt(2);
        }
        Press(88,EKeys::E);
        if(Step==94) Check(P->Screen==VM::RouteMap && P->Count()==1,TEXT("boss map cannot change route"));
        Press(96,EKeys::Enter);
        if(Step==102)
        {
            Check(Run.Leg==3 && VMPressure::Hard(Run) && P->Screen==VM::None,TEXT("enter commits boss approach"));
            SetRoom(5,1,false);
            Run.Remaining=Pending=0;
            Run.Stage=VM::Gate;
            Run.Countdown=0;
        }
        static int PadTrial=INDEX_NONE;
        if(Step==108){StandAt(2);PadTrial=VMEcho::Offer(Run,P->Kit,1);}
        Press(110,EKeys::E);
        Press(113,EKeys::Enter);
        Press(117,EKeys::Two);
        if(Step==122) Check(P->Screen==VM::EchoVault && P->Selected==1 && P->Kit.EchoTrial<0,
            TEXT("vault shortcut only selects a card"));
        Press(124,EKeys::Gamepad_FaceButton_Right);
        if(Step==129) Check(P->Screen==VM::RouteMap && P->Kit.EchoTrial<0,TEXT("B returns to the ballot without committing"));
        Press(131,EKeys::E);
        Press(137,EKeys::Gamepad_DPad_Right);
        Press(144,EKeys::Gamepad_FaceButton_Bottom);
        if(Step==150)
        {
            Check(P->Screen==VM::None && Run.Leg==6 && PadTrial>=0 && P->Kit.EchoTrial==PadTrial,TEXT("D-pad and A accept the second trial"));
            // The new gate travels on confirmation. Simulate the next clear
            // before exercising swaps, which are intentionally locked in combat.
            Run.Stage=VM::Gate;
            Run.Remaining=Pending=0;
            P->Kit.EchoTrial=INDEX_NONE;
            P->Kit.EchoBank=P->Kit.Echoes=4;
        }
        Press(152,EKeys::I);
        Press(158,EKeys::Left);
        Press(164,EKeys::Enter);
        if(Step==170) Check(P->Screen==VM::Backpack && P->Panel==P->PageTabs()-1 && !P->Kit.Echoes && P->Kit.EchoBank==4,
            TEXT("keyboard unequips in the Echoes tab"));
        Press(172,EKeys::Gamepad_FaceButton_Bottom);
        if(Step==178)
        {
            Check(P->Kit.Echoes==4,TEXT("controller reequips in the Echoes tab"));
            P->Menu(VM::None);
            Run.Junction=0;
            P->Kit.EchoTrial=INDEX_NONE;
            SetRoom(2,2);
        }
        auto AtSwitch=[&]()
        {
            P->GetCharacterMovement()->StopMovementImmediately();
            P->SetActorLocation(VMJunction::Location(*this)+FVector(177,0,92));
            PC->SetControlRotation({0,180,0});
            P->View(.016f,0,0);
        };
        if(Step==185)
        {
            P->Menu(VM::Junction);
            P->Act(94,Run.Serial*4+1,FVector::ForwardVector);
            Check(!Run.Junction,TEXT("junction refuses distant commit"));
            P->Menu(VM::None);
            AtSwitch();
        }
        Press(191,EKeys::E);
        Press(197,EKeys::Two);
        if(Step==202) Check(P->Screen==VM::Junction && P->Selected==1 && !Run.Junction,TEXT("preview is optional"));
        Press(204,EKeys::Escape);
        if(Step==209) Check(P->Screen==VM::None && !Run.Junction,TEXT("leaving junction preserves standard encounter"));
        Press(211,EKeys::E);
        Press(217,EKeys::Gamepad_DPad_Right);
        if(Step==221)
        {
            P->Act(94,Run.Serial*4+3,FVector::ForwardVector);
            P->Act(94,(Run.Serial-1)*4+1,FVector::ForwardVector);
            Check(!Run.Junction && P->Screen==VM::Junction,TEXT("reject unknown diversion"));
            P->Kit.Money+=77;
        }
        Press(223,EKeys::Gamepad_FaceButton_Bottom);
        if(Step==229)
        {
            const int Money=P->Kit.Money-77;
            Check(Run.Junction==2 && Profile->Checkpoint.Junction==2 && P->Screen==VM::None,
                TEXT("host accepts overload mid-fight and banks decision"));
            P->Interact();P->Act(94,Run.Serial*4+1,FVector::ForwardVector);P->Menu(VM::None);
            Check(Run.Junction==2,TEXT("a second commit cannot replace overload"));
            EnterBase();Launch(0,true);
            Check(Run.Leg==2 && Run.Junction==2 && P->Kit.Money==Money && !Run.WaveBand,
                TEXT("resume keeps junction and discards unbanked combat salvage"));
            Run.Stage=VM::Gate;
            Run.Remaining=Pending=0;
            Save(true);
            EnterBase();Launch(0,true);
            Check(Run.Junction==2 && Run.Stage==VM::Gate,TEXT("cleared relay gate keeps overload"));
        }
        if(Step==235) StandAt(2);
        Press(241,EKeys::E);
        Press(247,EKeys::Enter);
        if(Step==253)
        {
            Check(VMJunction::Enhanced(Run) && VMPressure::Hard(Run) && Profile->Checkpoint.Junction==2,
                TEXT("committed boss preserves choice and Hard route"));
            EnterBase();Launch(0,true);
            Check(VMJunction::Enhanced(Run) && Run.GridTime<0,TEXT("boss restart preserves hazard with fresh telegraph"));
            SetRoom(4,4,false);
            Check(!Run.Junction,TEXT("effect cannot follow the squad into the depot"));
            UE_LOG(LogTemp,Display,TEXT("VM CHART INPUT COMPLETE errors=%d"),Errors);
            Test=false;
            FPlatformMisc::RequestExitWithStatus(false,Errors?2:0);
        }
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("VMControls")))
    {
        P->Auto=false;
        auto Press=[&](int32 When,FKey Input,int32 Duration=2)
        {
            if(Step==When || Step==When+Duration) Key(Input,Step==When);
        };
        const FKey A=EKeys::Gamepad_FaceButton_Bottom,B=EKeys::Gamepad_FaceButton_Right;
        const FKey Y=EKeys::Gamepad_FaceButton_Top,Down=EKeys::Gamepad_DPad_Down;
        if(Step==8) Check(P->Screen==VM::Title,TEXT("controller starts at title"));
        Press(10,Down);
        Press(15,A);
        if(Step==20)
        {
            Check(P->Screen==VM::Settings && P->PadActive,TEXT("controller opens title settings"));
            Check(P->Music==.55f && P->Volume==.72f,TEXT("independent starting music and master levels"));
            Check(P->ADSSens==1 && !P->Modes.InvertY && P->Modes.SprintToggle && P->Modes.CrouchToggle && !P->Modes.AimToggle && P->Modes.DoubleTapDash,
                TEXT("normal pitch, toggle sprint and crouch, hold aim and double tap by default"));
            P->Selected=VMControls::DoubleTap;
            Photo(TEXT("47-Gameplay"));
        }
        if(Step==21)
        {
            P->Selected=VMControls::Bindings;
        }
        Press(22,A);
        Press(27,A);
        Press(32,B);
        if(Step==36)
        {
            Check(P->Screen==VM::Keys && P->Panel==1 && P->Rebinding==VM::JumpKey &&
                P->SwapWith==VM::CrouchKey && P->PadBinds==VM::PadDefaults(),TEXT("conflict waits for confirmation"));
            Photo(TEXT("Controls-Conflict"));
        }
        Press(39,A);
        if(Step==43) Check(P->PadBinds[VM::JumpKey]==B && P->PadBinds[VM::CrouchKey]==A,TEXT("controller swap"));
        Press(45,Down);
        Press(50,A);
        if(Step==54) P->PadChange=-1;
        if(Step==58) Check(P->Screen==VM::Keys && P->Selected==1 && P->Rebinding<0 && !P->PadActive,
            TEXT("disconnect cancels listening and keeps highlighted row"));
        Press(60,EKeys::Tab);
        Press(65,EKeys::Delete);
        Press(70,EKeys::Down);
        Press(75,EKeys::Enter);
        Press(80,EKeys::MiddleMouseButton);
        if(Step==85)
        {
            Check(!P->Binds[VM::Forward].IsValid() && P->Binds[VM::Backward]==EKeys::MiddleMouseButton,
                TEXT("keyboard fallback unbinds and captures mouse"));
            P->Menu(VM::Settings);
            P->Volume=1;
            for(int I=VMControls::StickSpeed;I<=VMControls::DoubleTap;++I) P->Choose(I);
            P->Panel=1;
            for(int I:{VMControls::Sound,VMControls::Motion,VMControls::HudSize,VMControls::Contrast}) P->Choose(I);
            Check(P->Volume==0 && P->Music==.55f,TEXT("master mute preserves music level"));
            P->Music=1.f;
            P->Choose(VMControls::MusicVolume);
            P->Selected=VMControls::Contrast;
            P->Modes=FVMInputModes();
            P->PadBinds=VM::PadDefaults();
            P->Binds=VM::Defaults();
            P->Volume=P->Music=P->Shake=P->HudScale=1.f;
            P->HighContrast=false;
            P->StickRate=180;
            P->ADSSens=1.f;
            P->LoadControls();
            Check(FMath::IsNearlyEqual(P->ADSSens,1.1f),TEXT("ADS look sensitivity persists separately"));
            Check(P->Modes.InvertY && !P->Modes.SprintToggle && !P->Modes.CrouchToggle && P->Modes.AimToggle && !P->Modes.DoubleTapDash,
                TEXT("independent input preferences persist through reload"));
            P->Modes=FVMInputModes();
            Check(P->PadBinds[VM::JumpKey]==B && !P->Binds[VM::Forward].IsValid() && P->Binds[VM::Backward]==EKeys::MiddleMouseButton &&
                P->Volume==0 && P->Music==0 && P->Shake==0 && P->HighContrast && P->HudScale>1.14f && P->StickRate==225,
                TEXT("isolated controls, mute, motion, contrast and scale round trip"));
            Photo(TEXT("Controls-Settings"));
        }
        if(Step==89) P->PadChange=1;
        if(Step==94)
        {
            P->Menu(VM::Keys);
            P->Panel=0;
            P->Choose(P->Count()-1);
            Check(P->Binds==VM::Defaults() && P->PadBinds[VM::JumpKey]==B,TEXT("restore only chosen device"));
            P->Panel=1;
            P->Choose(P->Count()-1);
            Check(P->PadBinds==VM::PadDefaults(),TEXT("restore controller defaults"));
        }
        Press(97,B);
        Press(102,B);
        if(Step==106) Check(P->Screen==VM::Title && P->PadActive,TEXT("reconnected controller returns to title"));
        Press(108,A);
        Press(114,EKeys::Gamepad_Special_Left,8);
        if(Step==119)
        {
            Check(P->Screen==VM::None && P->ActionHeld(PC,VM::MapKey),TEXT("controller expands base map"));
            Photo(TEXT("Controls-BaseMap"));
        }
        for(int I=0;I<6;++I)
        {
            const int Start=126+I*20;
            if(Step==Start) StandAt(I);
            Press(Start+2,Y);
            if(Step==Start+6) Check(P->Screen==I+1,VM::Stations[I]);
            if(I==1)
            {
                Press(Start+7,A);
                if(Step==Start+10) Check(P->Panel==VMArmory::Gun,TEXT("controller opens gun choices"));
                Press(Start+11,B);
                if(Step==Start+13) Check(P->Panel==VMArmory::Overview,TEXT("controller returns to loadout"));
            }
            else if(I<3)
            {
                Press(Start+7,EKeys::Gamepad_RightShoulder);
                if(I==2)
                {
                    Press(Start+9,EKeys::MouseScrollDown);
                    if(Step==Start+12) Check(P->Selected==0 && P->First==1,TEXT("wheel pans Archive without moving selection"));
                }
                if(Step==Start+11) Check(P->Panel==1,TEXT("shoulder switches station tab"));
            }
            Press(Start+(I==1?15:13),B);
            if(Step==Start+18) Check(P->Screen==VM::None,TEXT("back leaves station"));
        }
        if(Step==248) StandAt(3);
        Press(251,Y);
        Press(256,A);
        if(Step==265)
        {
            Check(Run.Stage==VM::Fight,TEXT("controller deploys"));
            if(Run.Stage!=VM::Fight){FPlatformMisc::RequestExitWithStatus(false,2);return;}
            Run.Countdown=0;
            P->Guard=10;
        }
        Press(268,EKeys::Gamepad_LeftTrigger,24);
        Press(284,EKeys::Gamepad_RightTrigger);
        if(Step==289) Check(P->Kit.Ammo<P->Kit.MaxAmmo() && P->WantsScope && P->Recoil.Pitch>.05f,
            TEXT("aimed trigger fire raises the gun"));
        Press(295,EKeys::Gamepad_DPad_Up);
        if(Step==299) Check(P->Screen==VM::Backpack,TEXT("controller opens inventory"));
        Press(301,B);
        Press(306,EKeys::Gamepad_Special_Right);
        if(Step==310) Check(P->Screen==VM::Pause && !P->WantsScope,TEXT("controller pauses"));
        Press(312,Down);
        if(Step==315) Photo(TEXT("47-Pause"));
        Press(317,A);
        if(Step==321)
        {
            Check(P->Screen==VM::Squad && P->Selected==0 && P->Count()==1 && VMSquadView::Test(*P),
                TEXT("pause opens local squad loadout"));
            // Seed a disposable mid-run kit for a full menu preview.
            Prior=P->Kit;
            FRandomStream Rolls(47);
            auto& K=P->Kit;
            K.Perk=2; K.Mod=3; K.Tier=4; K.Path=1; K.Rank=2; K.Relics=0x953; K.Vitality=20;
            K.Damage=1.24f; K.Cycle=1.16f; K.Mag=1.45f; K.Handling=1.2f; K.Loading=1.25f; K.Payload=1.5f;
            K.GunRoll=FVMRoll::Make(Rolls,VMGear::Firearm,K.Gun,4);
            K.BladeRoll=FVMRoll::Make(Rolls,VMGear::Melee,K.Blade,3);
            K.PowerRoll=FVMRoll::Make(Rolls,VMGear::Ordnance,K.Power,2);
        }
        if(Step==326) Photo(TEXT("47-Squad"));
        if(Step==329) P->Kit=Prior;
        Press(330,B);
        if(Step==334) Check(P->Screen==VM::Pause && P->Selected==VM::InspectSquad,TEXT("back returns to Squad row"));
        Press(336,Down,35);
        if(Step==375) Check(P->Selected==4 && !P->DashCooldown,TEXT("held D-pad down repeats without triggering dash"));
        Press(376,EKeys::Gamepad_DPad_Up,35);
        if(Step==415) Check(P->Selected==1,TEXT("held D-pad up repeats and stops on release"));
        Press(417,B);
        if(Step==422)
        {
            Check(P->Screen==VM::None && !P->bIsCrouched,TEXT("menu back button never toggles crouch"));
            PC->SetControlRotation(FRotator::ZeroRotator);
        }
        // Inject at the PlayerController boundary, after SceneViewport negates physical up.
        if((Step>=424 && Step<=429) || (Step>=438 && Step<=443))
            PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::Gamepad_RightY,IE_Axis,Step==429 || Step==443?0.f:-1.f,1));
        if(Step==433)
        {
            Check(PC->GetControlRotation().GetNormalized().Pitch>1,TEXT("right stick up raises view by default"));
            PC->SetControlRotation(FRotator::ZeroRotator);
            P->Modes.InvertY=true;
        }
        if(Step==447)
        {
            Check(PC->GetControlRotation().GetNormalized().Pitch<-1,TEXT("inverted right stick lowers view"));
            PC->SetControlRotation(FRotator::ZeroRotator);
            P->Modes.InvertY=false;
        }
        Press(449,B);
        if(Step==455) Check(P->bIsCrouched && P->DashCooldown==0,TEXT("single B crouches after release"));
        Press(458,B);
        if(Step==464)
        {
            Check(!P->bIsCrouched && P->DashCooldown>2,TEXT("double B dashes and restores standing"));
            Photo(TEXT("47-Dash"));
        }
        Press(468,Down);
        if(Step==475)
        {
            Check(P->DashCooldown>0 && P->DashCooldown<2.25f,TEXT("dash cannot restart on cooldown"));
            P->Modes.AimToggle=true;
        }
        Press(477,EKeys::Gamepad_LeftTrigger);
        if(Step==497) Check(P->WantsScope && P->Aim>.95f,TEXT("toggle aim persists through trigger release"));
        Press(499,EKeys::Gamepad_LeftTrigger);
        if(Step==504) Check(!P->WantsScope,TEXT("second trigger press lowers sights"));
        Press(506,EKeys::W,27);
        Press(509,EKeys::Gamepad_LeftThumbstick);
        if(Step==517) Check(P->WantsSprint,TEXT("sprint remains on after thumbstick click"));
        Press(520,EKeys::Gamepad_LeftThumbstick);
        if(Step==527) Check(!P->WantsSprint,TEXT("second thumbstick click stops sprint"));
        if(Step==537)
        {
            P->ResetDash();
            P->Modes.CrouchToggle=false;
        }
        Press(539,B,7);
        if(Step==544) Check(P->bIsCrouched,TEXT("hold crouch while B is down"));
        if(Step==551) Check(!P->bIsCrouched && !P->DashCooldown,TEXT("release B stands in hold mode"));
        Press(553,Down);
        if(Step==558) Check(P->DashCooldown>2,TEXT("dedicated controller dash"));
        if(Step==575) P->ResetDash();
        Press(577,EKeys::LeftAlt);
        if(Step==582) Check(P->DashCooldown>2,TEXT("dedicated keyboard dash"));
        if(Step==584)
        {
            P->ResetDash();
            P->Modes.CrouchToggle=true;
            P->SetActorLocation(P->GetActorLocation()+FVector(0,0,160));
            P->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
        }
        Press(587,B);
        if(Step==593) Check(P->GetCharacterMovement()->IsFalling() && !P->bIsCrouched &&
            !P->GetCharacterMovement()->bWantsToCrouch,TEXT("midair B never requests or enters crouch"));
        if(Step==598)
        {
            for(auto Size:{FIntPoint(1280,720),FIntPoint(1280,960),FIntPoint(1920,1080),FIntPoint(3440,1440),FIntPoint(3840,2160)})
            {
                const float Scale=FMath::Min(Size.X/1440.f,Size.Y/810.f);
                const float Hud=Scale*P->HudScale;
                Check(Size.Y/Hud>=690 && Size.X/Hud>=1200 && VMControls::DebriefHit(-153,167)==0 &&
                    VMControls::DebriefHit(153,167)==1 && VMControls::DebriefHit(0,167)==INDEX_NONE,
                    TEXT("expanded HUD and debrief geometry"));
            }
            Finish(false);
        }
        if(Step==603) Photo(TEXT("Controls-Debrief"));
        Press(606,Y);
        if(Step==613)
        {
            Check(Run.Stage==VM::Base && P->Screen==VM::Title,TEXT("controller returns from debrief"));
            P->Volume=.72f;
            P->Music=.55f;
            P->Choose(1);
        }
        Press(618,EKeys::Gamepad_RightShoulder);
        Press(624,Down);
        Press(630,Down);
        Press(636,EKeys::Gamepad_DPad_Left,35);
        if(Step==676)
        {
            Check(P->Screen==VM::Settings && P->Panel==1 && P->Selected==VMControls::MusicVolume,
                TEXT("D-pad keeps music selected on the display tab"));
            Check(FMath::IsNearlyEqual(P->Music,.4f,.00001f) && FMath::IsNearlyEqual(P->Volume,.72f,.00001f),
                TEXT("held D-pad adjusts music independently"));
            Photo(TEXT("Controls-Music"));
        }
        Press(679,EKeys::Right);
        if(Step==684)
        {
            P->Music=P->Volume=0;
            P->LoadControls();
            Check(FMath::IsNearlyEqual(P->Music,.45f,.00001f) && FMath::IsNearlyEqual(P->Volume,.72f,.00001f) && P->Panel==1,
                TEXT("keyboard audio adjustment persists separately"));
        }
        Press(687,EKeys::Gamepad_LeftShoulder);
        if(Step==692)
        {
            Check(P->Screen==VM::Settings && P->Panel==0,TEXT("shoulder tabs away from music"));
            UE_LOG(LogTemp,Display,TEXT("VM CONTROLS COMPLETE errors=%d"),Errors);
            Test=false;
            FPlatformMisc::RequestExitWithStatus(false,Errors?2:0);
        }
        return;
    }
    auto LookAtDrop=[&](const FVMDrop& D){
        P->GetCharacterMovement()->StopMovementImmediately();
        // Frame the hinges and floating reward together in the crate review.
        FVector Approach=D.Pos-FVector(Snaps && D.Cost>0?141:45,0,0);
        Approach.Z=Level.Floor(Approach)+92;
        P->SetActorLocation(Approach);
        PC->SetControlRotation((D.Pos+FVector(0,0,52)-P->Origin()).Rotation());
        P->View(.017f,0,0);
        Check(P->NearestDrop()==D.ID,TEXT("loot focus resolves the intended item"));
    };
    auto SameWeapon=[](const FVMKit& A,const FVMKit& B){
        return A.Gun==B.Gun && A.Mod==B.Mod && A.Tier==B.Tier && A.GunRoll==B.GunRoll;
    };
    if(Stage==0)
    {
        P->Auto=false;
        if(Step==2) P->Binds=VM::Defaults();
        if(Step==5)
        {
            P->Choose(2);
            Check(P->Screen==VM::JoinLan && !Lobby.Mode && Lobby.Rooms.IsEmpty(),TEXT("offline title opens browser"));
            P->Choose(VMLobbyLayout::Key0);
            P->Choose(VMLobbyLayout::Key1);
            Check(P->Invite==TEXT("01"),TEXT("invite keypad preserves leading zeros"));
            P->Choose(VMLobbyLayout::Join);
            Check(!Lobby.Status.IsEmpty() && !Lobby.Connecting,TEXT("partial invite cannot initiate travel"));
            P->Choose(VMLobbyLayout::Clear);
            Check(P->Invite.IsEmpty() && !Lobby.Admit(TEXT("127.0.0.1"),FString(),false),TEXT("offline refuses direct admission"));
            FVMLan Direct;
            Check(VM::ParseAddress(Direct,TEXT("127.0.0.1")) && !VM::ParseAddress(Direct,TEXT("127.0.0.1?x")) &&
                !VM::ParseAddress(Direct,TEXT("192.168.2.256")) && !VM::ParseAddress(Direct,TEXT("8.8.8.8")) &&
                Direct.Address()==TEXT("127.0.0.1"),TEXT("LAN launch accepts only numeric private addresses"));
            Photo(TEXT("00-LAN"));
        }
        if(Step==7) P->Choose(VMLobbyLayout::Back);
        if(Step==9)
        {
            Check(P->Screen==VM::Title,TEXT("opening title"));
            Photo(TEXT("00-Title"));
        }
        if(Step==12) Key(EKeys::Enter,true);
        if(Step==14) Key(EKeys::Enter,false);
        if(Step==18)
        {
            Check(P->Screen==VM::None && Run.Stage==VM::Base,TEXT("Enter leaves title for physical base"));
            Key(EKeys::P,true);
        }
        if(Step==20) Key(EKeys::P,false);
        if(Step==23){Check(P->Screen==VM::Pause,TEXT("P opens field menu")); Key(EKeys::P,true);}
        if(Step==25) Key(EKeys::P,false);
        if(Step==28){Check(P->Screen==VM::None,TEXT("P closes field menu"));Key(EKeys::W,true);}
        if(Step==39)
        {
            Check(P->GetVelocity().Size2D()>0,TEXT("W via PlayerController"));
            Key(EKeys::W,false);
        }
        if(Step==43){Place(P,0); P->Auto=true;}
        if(Step==48)
        {
            Check(VMMapTest(),TEXT("seeded layout validation"));
            Check(VMArmory::Test(),TEXT("loadout rows map to available equipment and hide secrets"));
            Check(VMGuide::Test(),TEXT("Archive descriptions fit and map to inventory"));
            Check(VMVisitTest(),TEXT("repeat visit mix, optional patrols and opening squads"));
            Check(Audio.Num()==16 && !Audio.Contains(nullptr),TEXT("all sounds loaded"));
            Check(FollowSounds.Num()==6 && !FollowSounds.Contains(nullptr),TEXT("base and evolved class follow-up sound assets"));
            Check(ReactionSounds.Num()==VMReaction::Count && !ReactionSounds.Contains(nullptr),TEXT("six reaction sound assets"));
            Check(Run.Stage==VM::Base && P->GetCharacterMovement()->IsMovingOnGround(),TEXT("physical base and player floor"));
            Check(FVMInputModes::Test(),TEXT("controller direction, repeat, toggles, hold and dash shortcut"));
            Check(VMControls::CheckLegacyLayout(),TEXT("legacy layouts keep remaps when dash default is occupied"));
            Check(VMControls::VolumeStep(.72f,-1)==.7f && VMControls::VolumeStep(.72f,1)==.75f &&
                VMControls::VolumeStep(0,-1)==0 && VMControls::VolumeStep(1,1)==1 &&
                VMControls::VolumeStep(1,1,true)==0 && VMControls::TrackValue(VMControls::TrackLeft)==0 &&
                VMControls::TrackValue(VMControls::TrackRight)==1 &&
                VMControls::TrackValue((VMControls::TrackLeft+VMControls::TrackRight)*.5f)==.5f,
                TEXT("volume controls preserve bounds and map clicks to the visible track"));
            Check(VMSquadView::Test(*P),TEXT("squad shows correct rolls, abilities, path, augment and bonuses"));
            Check(VMDash::Test(P),TEXT("directional dash, cooldown and collision"));
            Check(CheckSun(Lighting.Get()),TEXT("base lights use distinct forward priorities"));
            Check(VMArena::Test(this,P),TEXT("planet boss hazards and safe counters across phases"));
            Check(VMObjective::Test(this,P),TEXT("planet mission safeguards, placement and recovery"));
            Check(VMJunction::Test(*this,*P),TEXT("junction availability, timing, damage, dodge and reset"));
            if(VMObjective::Tour(this))
            {
                StandAt(VM::Roster-1);
                for(int I=0;I<int(UE_ARRAY_COUNT(VM::Ops));++I)
                {
                    P->Act(10+VM::Roster,I,FVector::ForwardVector);
                    Check(P->Kit.Op==I && P->Kit.Gun==VM::Ops[I].Gun && P->Kit.Power==VM::Ops[I].Power,
                        TEXT("planet tour operator and starting kit"));
                    StandAt(VM::Bench-1);
                    P->Act(10+VM::Bench,301,FVector::ForwardVector);
                    Check(P->Kit.Alt==1,TEXT("planet tour tactical choice"));
                    P->Act(10+VM::Bench,401,FVector::ForwardVector);
                    Check(P->Kit.Trait==1,TEXT("planet tour passive choice"));
                    P->Act(10+VM::Bench,400,FVector::ForwardVector);
                    P->Act(10+VM::Bench,300,FVector::ForwardVector);
                    StandAt(VM::Roster-1);
                }
                StandAt(VM::Bench-1);
                for(int I=0;I<int(UE_ARRAY_COUNT(VM::Guns));++I)
                {
                    P->Act(10+VM::Bench,I,FVector::ForwardVector);
                    Check(P->Kit.Gun==I,TEXT("planet tour weapon"));
                }
                for(int I=0;I<int(UE_ARRAY_COUNT(VM::Powers));++I)
                {
                    P->Act(10+VM::Bench,200+I,FVector::ForwardVector);
                    Check(P->Kit.Power==I,TEXT("planet tour ordnance"));
                }
                for(int World=0;World<6;++World)
                {
                    StandAt(VM::Launch-1);
                    P->Act(10+VM::Launch,World,FVector::ForwardVector);
                    const bool Practice=VMPair::Practice(*this);
                    if(VMFollow::Practice(*this))
                        Check(P->Kit.Path==World%2 && P->Kit.Evolution==World/2 && P->Kit.Rank==(World<2?1:3) && VMFollow::IdFor(P->Kit)==2*P->Kit.Op+World%2 &&
                            VMFollow::Remaining(*P)<=0,TEXT("practice grants exactly one selected class path"));
                    if(VMRedlineTour::Practice(*this))
                    {
                        const auto& K=P->Kit;
                        const auto& Preset=VMRedlineTour::Presets[World];
                        Check(K.Redline==World+1 && K.Overclocked() && VMRedline::Valid(K) &&
                            K.Gun==Preset.Gun && K.Power==Preset.Power && K.Blade==Preset.Blade &&
                            K.Ammo==K.MaxAmmo() && (K.Redline!=VMRedline::LastEmber || K.Ammo==4) &&
                            K.ShieldLimit()==25 && !K.ShopSpent && !Run.CanResume && !VMLink::Mask(K),
                            TEXT("Redline practice deploys the selected module and loadout without a checkpoint"));
                    }
                    if(VMLink::Practice(*this))
                        Check(VMLink::Element(P->Kit)==World && (VMLink::Mask(P->Kit)&2) &&
                            P->Kit.Ammo==P->Kit.MaxAmmo() && !Run.CanResume,TEXT("practice starts with the matching weapon and ordnance"));
                    if(VMReaction::Practice(*this))
                    {
                        const int Expected=VMReaction::Match(VMReaction::Element(P->Kit,1),P->Kit.Arm().Element);
                        Check(Expected==World && VMReactionPanel::Available(P->Kit,World) &&
                            (VMReactionPanel::ReadyMask(P->Kit)&(1<<World)) && !P->Kit.Surges &&
                            P->Kit.Ammo==P->Kit.MaxAmmo(),TEXT("practice grants exactly the selected reaction loadout"));
                    }
                    if(Practice)
                    {
                        const int Pair=VMPair::PracticePair(World);
                        Check(P->Kit.Surges==(3<<(2*Pair)) && P->Kit.SurgeBank==P->Kit.Surges &&
                            VMSurge::Slots(Run)>=2 && !P->Combo.ReadyAt,TEXT("practice grants exactly the chosen pair"));
                    }
                    if(VMMastery::Practice(*this))
                    {
                        const int Tree=World<3?VMBuild::Class:int(VMSurge::Spool);
                        const int Path=World%3+1;
                        constexpr int Leaves[]={3,11,18};
                        const auto& Kit=P->Kit;
                        Check(Run.World==World && Run.Cache() && Run.Stage==VM::Gate && Kit.Claimed &&
                            VMBuild::Valid(Kit) && VMBuild::Tree(Kit,1)==Tree && VMBuild::Mastery(Kit,Tree)==Path &&
                            VMBuild::Rank(Kit,Tree)==1 && Kit.Insights==10 && Kit.Money==200 && !Run.CanResume && !Run.Remaining,
                            TEXT("practice grants exactly one rank 1 mastery"));
                        P->Menu(VM::Backpack);
                        P->Panel=1;
                        P->Choose(Leaves[Path-1]);
                        Check(VMBuild::Rank(Kit,Tree)==2 && !Kit.Insights && Kit.Money==200 && VMBuild::Valid(Kit),
                            TEXT("practice upgrades the selected mastery through the bag"));
                        P->Menu(VM::None);
                        P->Interact();
                        Check(P->Screen==VM::RouteMap && P->Count()==3,TEXT("mastery practice starts at the exit gate"));
                        P->Choose(World%3);
                        Check(Run.Stage==VM::Fight && Run.Leg==5 && Run.Danger()==World%3 && !Run.CanResume &&
                            VMBuild::Valid(Kit) && VMBuild::Mastery(Kit,Tree)==Path && VMBuild::Rank(Kit,Tree)==2,
                            TEXT("mastery practice carries rank 2 into combat"));
                    }
                    else if(VMAwaken::Practice(*this))
                    {
                        const int Primary=2*World;
                        Check(Run.World==World && Run.Cache() && Run.Stage==VM::Gate && P->Kit.Claimed &&
                            P->Kit.Relics==VMRelic::FullMask && VMAwaken::Active(P->Kit)==Primary &&
                            P->Kit.Money==200 && !Run.CanResume && !Run.Remaining,
                            TEXT("practice grants exactly one awakening and all twelve relics"));
                        P->Menu(VM::Backpack);
                        Check(P->Panel==0 && P->Selected==Primary && P->Count()==VMRelic::Count,
                            TEXT("the bag opens on the selected awakening"));
                        P->Choose(Primary+1);
                        Check(VMAwaken::Active(P->Kit)==Primary+1 && P->Kit.Money==200 && P->Kit.Relics==VMRelic::FullMask,
                            TEXT("switching awakenings is free and preserves all passives"));
                        P->Menu(VM::None);
                        P->Interact();
                        Check(P->Screen==VM::RouteMap && P->Count()==3,TEXT("relic practice opens the gate from the drop point"));
                        P->Choose(World%3);
                        Check(Run.Stage==VM::Fight && Run.Leg==5 && Run.Danger()==World%3 && !Run.CanResume &&
                            VMAwaken::Active(P->Kit)==Primary+1,TEXT("each practice route carries the new awakening into combat"));
                    }
                    else if(VMRupture::Practice(*this))
                    {
                        Check(Run.World==World && Run.Branched() && Run.Stage==VM::Fight && Run.FinalBoss() &&
                            Run.Danger()==1 && Pending==1 && Run.Remaining==1 && !Run.CanResume,
                            TEXT("practice grants exactly one boss encounter"));
                        SpawnFoe(true);
                        Check(Foes.Num()==1 && Foes[0].Boss && Foes[0].Family==Run.Destination()+1 &&
                            Foes[0].MaxHP==5000,TEXT("one opponent at practice strength"));
                    }
                    else if(VMCrown::Practice(*this))
                    {
                        Check(Run.World==World && Run.Stage==VM::Fight && Run.Leg==5 && Run.Furthest==5 &&
                            !Run.CanResume && VMCrown::Offer(Run,5,Run.Route)==World && VMCrown::Active(*this)<0,
                            TEXT("practice grants exactly the selected hunt without a checkpoint"));
                    }
                    else Check(Run.World==World && Run.Stage==VM::Fight && Run.Leg==(Practice?6:2) &&
                        Run.Furthest==5 && !Run.CanResume && !VMObjective::Nodes(this).IsEmpty(),TEXT("planet tour deployment without a campaign checkpoint"));
                    EnterBase();
                }
                UE_LOG(LogTemp,Display,TEXT("VM TOUR COMPLETE errors=%d"),Errors);
                Test=false;
                FPlatformMisc::RequestExitWithStatus(false,Errors?1:0);
                return;
            }
            Check(CheckMenuPointer(),TEXT("wheel navigation survives mouse drift until intentional hover or click"));
            Check(CheckPressure(),TEXT("all six worlds escalate health and spawn pace while upgrade tiers grow gradually"));
            Photo(TEXT("01-Base"));
        }
        if(Step==51) PC->SetControlRotation(FRotator(-15,0,0));
        if(Step==54) Key(EKeys::LeftMouseButton,true);
        if(Step==56) Key(EKeys::LeftMouseButton,false);
        if(Step==59)
        {
            Check(P->Kit.Ammo==P->Kit.MaxAmmo()-1 && P->Kit.Shots==0 && VMImpact::Quads(this)>0,
                TEXT("base trigger consumes a round with visible contact and no expedition shot"));
            Photo(TEXT("01-Practice"));
        }
        if(Step==62) Key(EKeys::R,true);
        if(Step==64) Key(EKeys::R,false);
        if(Step==66) Check(P->Reload>0,TEXT("reload input works in the base"));
        if(Step==160)
        {
            Check(P->Reload<=0 && P->Kit.Ammo==P->Kit.MaxAmmo(),TEXT("practice reload completes"));
            const auto Before=P->Kit;
            bool Safe=true;
            for(int Gun=0;Gun<6;++Gun)
            {
                P->Kit.Gun=Gun;
                P->Kit.Ammo=P->Kit.MaxAmmo();
                P->FireTimer=0;
                const int Count=VMImpact::Active(this);
                P->Act(0,0,FVector::DownVector);
                Safe&=P->Kit.Ammo==P->Kit.MaxAmmo()-1 && VMImpact::Active(this)>Count;
            }
            for(int Action=2;Action<=4;++Action) P->Act(Action,0,FVector::DownVector);
            P->Kit.Gun=Before.Gun;
            P->Kit.Ammo=Before.Ammo;
            Check(Safe && FVMKit::StaticStruct()->CompareScriptStruct(&Before,&P->Kit,0) &&
                P->Skill==0 && P->Grenade==0 && P->Swing==0 && Thrown.IsEmpty() && Drops.IsEmpty() &&
                Run.TotalKills==0 && !Run.CanResume && Profile->Kits.IsEmpty(),
                TEXT("six practice weapons leave health, stats, abilities and saves untouched"));
            Place(P,0);
            Next();
        }
        return;
    }
    if(Stage==1)
    {
        if(Step==1){StandAt(0); P->Interact(); P->Selected=8;}
        if(Step==3)
        {
            Check(P->Stand.IsValid() && P->StandId==VMSuit::HiddenPilotKey,TEXT("secret operator uses anonymous mannequin"));
            P->Selected=2;
        }
        if(Step==4){Check(P->Screen==VM::Roster && P->Stand.IsValid(),TEXT("operator station and suit preview")); Photo(TEXT("01-Operators"));}
        if(Step==7)
        {
            P->Choose(2);
            Check(P->Kit.Op==0 && Run.Unlocked==3 && Run.GunMask==9 && Run.PowerMask==129 && Run.BladeMask==3,
                TEXT("fresh roster and locked Strider"));
            P->Choose(1);
            Check(P->Kit.Op==1 && !P->Kit.PowerRoll.Level && !P->Kit.GunRoll.Level && !P->Kit.BladeRoll.Level,
                TEXT("equip Mender with plain starting items"));
            P->Menu(VM::Roster); P->Choose(0); P->Menu(VM::None);
            StandAt(1); P->Interact();
            Check(P->Screen==VM::Bench,TEXT("armory station"));
            Check(P->Panel==VMArmory::Overview && P->Count()==5,TEXT("armory opens on all five equipped slots"));
            P->Choose(VMArmory::Gun);
            P->Selected=1;
        }
        if(Step==10)
        {
            Check(P->Stand.IsValid() && P->StandId==VMSuit::ArmoryKey(0,0,3) && P->Count()==2,
                TEXT("armory previews the second available gun in hand"));
            Photo(TEXT("01-Armory"));
            P->Choose(1);
            Check(P->Panel==VMArmory::Overview && P->Kit.Gun==3,TEXT("sparse gun row equips actual model"));
            P->Choose(VMArmory::Ordnance); P->Choose(1);
            Check(P->Kit.Power==7,TEXT("sparse ordnance row equips actual model"));
            P->Choose(VMArmory::Ordnance); P->Choose(0);
            P->Choose(VMArmory::Blade); P->Choose(1);
            Check(P->Kit.Blade==1,TEXT("armory melee list"));
            P->Choose(VMArmory::Blade); P->Choose(0);
            P->Choose(VMArmory::Active); P->Choose(1);
            Check(!P->Kit.Alt && P->Panel==VMArmory::Active,TEXT("locked active stays in the armory chooser"));
            VMArmory::Back(*P);
            P->Choose(VMArmory::Passive); P->Choose(1);
            Check(!P->Kit.Trait && P->Panel==VMArmory::Passive,TEXT("locked passive stays in the armory chooser"));
            VMArmory::Back(*P);
            P->Choose(VMArmory::Gun);
        }
        if(Step==13)
        {
            P->Choose(0); P->Menu(VM::None);
            Check(P->Kit.Gun==0 && P->Kit.Op==0,TEXT("Vanguard starter kit"));
            StandAt(3);
        }
        if(Step>=14) P->Auto=false;
        if(Step==15) Key(EKeys::E,true);
        if(Step==17) Key(EKeys::E,false);
        if(Step==20)
        {
            Check(P->Screen==VM::Launch,TEXT("E opens launch console via PlayerController"));
            Photo(TEXT("02-Deploy")); Next();
        }
        return;
    }
    if(Stage==2 && Step>5)
    {
        Check(Run.Furthest==2 && Run.ClearMask==0 && !Run.CanResume,TEXT("first three stops available at launch"));
        P->Choose(1); P->Choose(2); P->Choose(5);
        Launch(2,false);
        Check(Run.Stage==VM::Base && P->Screen==VM::Launch,TEXT("the host cannot choose a destination"));
        P->Choose(0);
        Check(Run.Leg==1 && Run.Stage==VM::Fight && Run.World==0 && !Run.WaveBand && Run.Countdown==0,TEXT("Earth waits for movement"));
        Check(CheckSun(Lighting.Get()),TEXT("Earth lights use distinct forward priorities"));
        if(Run.Stage!=VM::Fight){FPlatformMisc::RequestExitWithStatus(false,2);return;}
        Check(VMNavTest(this),TEXT("world traces and AI routes"));
        Check(VMEncounterTest(this,P),TEXT("room commitment, group boundaries and continuous objectives"));
        P->Guard=120;
        Next();return;
    }
    if(Stage==3)
    {
        if(Step==320)
        {
            Check(Foes.IsEmpty() && !Run.WaveBand && Run.Elapsed==0,TEXT("no spawn or threat while idle past five seconds"));
            P->SetActorLocation(Level.Start+FVector(218,0,92));
        }
        if(Step==322) Check(Run.WaveBand==1 && SpawnIndex==1,TEXT("first movement starts contact immediately"));
        if(!Run.WaveBand || Foes.IsEmpty() || Puppets.IsEmpty() || !Puppets[0].Actor.IsValid()) return;
        if(!SawGate && Foes[0].Arrival>.31f && Puppets[0].Gate.IsValid())
        {
            SawGate=true;
            Photo(TEXT("03-Gate"));
        }
        if(Foes[0].Arrival<1 || Foes[0].Wait>0) return;
        Check(SawGate && Foes[0].HP>0,TEXT("first encounter emerges from individual gate"));
        Photo(TEXT("03-Earth"));
        Next();return;
    }
    if(Stage>=4 && Stage<=7 && !SawAttack)
    {
        for(const auto& F:Foes) if(F.Attack>.06f && F.Attack<.48f && !F.Strikes().IsEmpty())
        {
            SawAttack=true;
            if(Stage==6 || Stage==7) Photo(TEXT("06-Telegraph"));
            break;
        }
    }
    if(Stage==4 && Snaps && FParse::Param(FCommandLine::Get(),TEXT("VMPlanetPictures")))
    {
        extern bool VMPlanetReview(AVMState*,AVMPilot*,APlayerController*,int32);
        if(!VMPlanetReview(this,P,PC,Step)) FPlatformMisc::RequestExitWithStatus(false,3);
        return;
    }
    if(Stage==4 && FParse::Param(FCommandLine::Get(),TEXT("VMImpactTest")))
    {
        bool Done=false;
        const bool Ok=VMImpactTest(this,P,PC,Step,Done);
        if(!Ok) ++Errors;
        if(!Ok || Done)
        {
            UE_LOG(LogTemp,Display,TEXT("VM IMPACT COMPLETE errors=%d"),Errors);
            Test=false;
            FPlatformMisc::RequestExitWithStatus(false,Errors?2:0);
        }
        return;
    }
    if(Stage==4 && FParse::Param(FCommandLine::Get(),TEXT("VMTerrainTest")))
    {
        bool Done=false;
        const bool Ok=VMTerrainTest(this,P,PC,Step,Done);
        if(!Ok) ++Errors;
        if(!Ok || Done)
        {
            UE_LOG(LogTemp,Display,TEXT("VM TERRAIN COMPLETE errors=%d"),Errors);
            Test=false;
            FPlatformMisc::RequestExitWithStatus(false,Errors?2:0);
        }
        return;
    }
    if(Stage==4 && FParse::Param(FCommandLine::Get(),TEXT("VMAbilityReview")))
    {
        if(!VMAbilityReview(this,P,PC,Step)) ++Errors;
        if(Step==(FParse::Param(FCommandLine::Get(),TEXT("VMOperatorCasts"))?1601:1401))
        {
            UE_LOG(LogTemp,Display,TEXT("VM REEL COMPLETE errors=%d"),Errors);
            Test=false;
            FPlatformMisc::RequestExitWithStatus(false,Errors?2:0);
        }
        return;
    }
    if(Stage==4 && FParse::Param(FCommandLine::Get(),TEXT("VMAbilityTest")))
    {
        Check(VMFlightTest(this,P),TEXT("grenade sweeps, fuses and shield contacts"));
        Check(VMAbilityTest(this,P),TEXT("spells, tactical actions and cooldowns"));
        UE_LOG(LogTemp,Display,TEXT("VM ABILITY COMPLETE errors=%d"),Errors);
        Test=false;
        FPlatformMisc::RequestExitWithStatus(false,Errors?2:0);
        return;
    }
    if(Stage==4 && FParse::Param(FCommandLine::Get(),TEXT("VMWeaponReview")))
    {
        if(!VMWeaponReview(this,P,PC,Step,Dt)) ++Errors;
        if(Step==12*276+1)
        {
            UE_LOG(LogTemp,Display,TEXT("VM ARMORY COMPLETE errors=%d"),Errors);
            Test=false;
            FPlatformMisc::RequestExitWithStatus(false,Errors?2:0);
        }
        return;
    }
    if(Stage==4 && FParse::Param(FCommandLine::Get(),TEXT("VMHandlingTest")))
    {
        Check(VMWeaponTest(this,P),TEXT("six weapon reloads, cues, contacts and interruptions"));
        Check(VMHandlingTest(this,P),TEXT("weapon and camera handling matrix"));
        UE_LOG(LogTemp,Display,TEXT("VM HANDLING COMPLETE errors=%d"),Errors);
        Test=false;
        FPlatformMisc::RequestExitWithStatus(false,Errors?2:0);
        return;
    }
    // A repeatable input take for first-person presentation reviews (fixed 60 Hz).
    // Keep the interval identical across revisions and use normal game controls.
    if(Stage==4 && FParse::Param(FCommandLine::Get(),TEXT("VMHandlingCapture")))
    {
        P->Auto=false;
        P->FOV=95; P->Shake=1; P->Sens=.10f;
        if(Step==6) {Key(EKeys::W,true); Key(EKeys::LeftShift,true);}
        if(Step==36) Key(EKeys::RightMouseButton,true);
        if(Step==41) {Key(EKeys::W,false); Key(EKeys::LeftShift,false);}
        if(Step==58) Key(EKeys::LeftMouseButton,true);
        if(Step==88) Key(EKeys::LeftMouseButton,false);
        if(Step==102) Key(EKeys::R,true);
        if(Step==105) Key(EKeys::R,false);
        if(Step==213) Key(EKeys::RightMouseButton,false);
        if(Step==228) Key(EKeys::SpaceBar,true);
        if(Step==233) Key(EKeys::SpaceBar,false);
        if(Step==266) Key(EKeys::RightMouseButton,true);
        if(Step<=300)
        {
            if(Step%2==0) Photo(FString::Printf(TEXT("Take-%03d"),Step/2));
            UE_LOG(LogTemp,Display,TEXT("VM TAKE frame=%d speed=%.2f aim=%.4f pitch=%.4f fov=%.2f ammo=%d reload=%.3f"),
                Step,P->GetVelocity().Size2D(),P->Aim,P->Recoil.Pitch,P->Eye->FieldOfView,P->Kit.Ammo,P->Reload);
        }
        if(Step==303)
        {
            Check(P->Aim==1 && P->Scoped && P->Weapon.SightVisible() && P->Kit.Shots>0 && P->Kit.Ammo==P->Kit.MaxAmmo(),TEXT("capture ends in ADS with reloaded magazine"));
            UE_LOG(LogTemp,Display,TEXT("VM TAKE COMPLETE errors=%d"),Errors);
            Test=false;
            FPlatformMisc::RequestExitWithStatus(false,Errors?2:0);
        }
        return;
    }
    if(Stage==4)
    {
        if(Step==1)
        {
            Check(VMTalents::Test(this,P),TEXT("operator specializations and inactive controls"));
            Check(VMTactics::Test(this,P),TEXT("operator tactical alternatives"));
            Check(VMTraits::Test(this,P),TEXT("operator passive alternatives"));
            Check(VMScore::Verify(),TEXT("thirteen stereo loops, combat transitions and recovery across ten destinations"));
            Check(VMGear::Test(this,P),TEXT("rolled gear and permanent unlocks"));
            Check(VMReward::Test(),TEXT("three distinct cards, rerolls, eligibility and path locks"));
            Check(VMFabricator::Test(),TEXT("fabricator stock, purchases, unlock pools and tactical cooldown"));
            Check(VMSurge::Test(*P),TEXT("surge draft, slot timing, locked pairs, evolution and secondary combat"));
            Check(VMPair::Test(*P),TEXT("six pair effects, covers, order, expiry, cooldown and ownership"));
            Check(VMFieldAudio::Test(*P),TEXT("directional combat sound and voice limits"));
            Check(VMHitPanel::Test(),TEXT("hit readout clearance and clutter cap"));
            Check(VMHit::Test(*P),TEXT("damage totals, flags, feedback and expiry"));
            Check(VMBlade::TestPowers(*this,*P),TEXT("five blade arts"));
            Check(VMBlade::TestArt(*this),TEXT("blade art visuals"));
            Check(VMComparePanel::Test(),TEXT("loadout comparisons preserve like-for-like stats"));
            Check(VMBlade::Test(*this,*P),TEXT("blade timing, contact, reflection and credit"));
            Check(VMCore::TestPowers(*this,*P),TEXT("twelve secondary ordnance effects"));
            Check(VMCore::Test(*this,*P),TEXT("shootable cores, targeting, expiry, room changes and credit"));
            Check(VMReport::Test(*this,*P),TEXT("damage breakdown, final hits and counter advice"));
            Check(VMWeaponTrait::Test(*this,*P),TEXT("found gun signatures, ownership and combat results"));
            Check(VMWeaponTraitFX::Test(*this),TEXT("weapon signature art and cleanup"));
            Check(LinkSounds.Num()==2 && !LinkSounds.Contains(nullptr),TEXT("link arm and release sounds"));
            Check(VMLink::Test(*this,*P),TEXT("elemental link activation, ownership and reset"));
            Check(VMLinkFX::Test(*this),TEXT("elemental link animation and cleanup"));
            Check(VMRedline::Test(*this,*P),TEXT("Redline module effects, protection and resets"));
            Check(VMRedlineShop::Test(),TEXT("Redline depot stock and receipts"));
            Check(VMRedlineFX::Test(*this,*P),TEXT("Redline animation and cleanup"));
            Check(VMCrown::Test(*P),TEXT("crown deck and power lifetime"));
            Check(VMCrown::TestCombat(*P),TEXT("six elite attacks and counterplay"));
            Check(VMCrown::TestArt(*this),TEXT("six crown models, charging and warnings"));
            Check(VMCrown::TestPower(*P),TEXT("six stolen squad powers"));
            Check(VMFollow::Test(*P),TEXT("class follow-up windows, controls and missed actions"));
            Check(VMFollow::TestPower(*P),TEXT("28 class moves, team targeting, walls, boss resistance"));
            Check(VMFollow::TestArt(*this),TEXT("class move effects and reduced motion"));
            Check(VMEvade::Test(*P),TEXT("one clean escape per dash"));
            Check(VMEvade::RewardTest(*P),TEXT("each operator has a dodge counter"));
            Check(VMEvade::ArtTest(*this),TEXT("counter silhouettes, sights and motion settings"));
            Check(VMMastery::TestArt(*this),TEXT("mastery visuals and sounds"));
            Check(VMMastery::Test(*P),TEXT("mastery impacts, movement and team shielding"));
            Check(VMPeriodic::Test(*P),TEXT("sustained fire and toxin tick timing"));
            Check(VMAwaken::TestArt(*this),TEXT("relic visuals, lifetime and reduced motion"));
            Check(VMAwaken::Test(*P),TEXT("relic awakenings and cooldowns"));
            Check(VMRupture::Test(*P),TEXT("boss attack counters and stagger window"));
            Check(VMRupture::TestShapes(),TEXT("distinct interruptible attacks and escape routes"));
            Check(VMRupture::TestArt(*this),TEXT("arena patterns, impact silhouettes and motion preferences"));
            Check(VMEvolution::TestChoices(),TEXT("class evolution offers, rank locks and legacy paths"));
            Check(VMEvolution::TestPower(*P),TEXT("evolved moves, both ranks and protected targets"));
            Check(VMEvolution::TestArt(*this),TEXT("evolved effects, sight clearance and reduced motion"));
            Check(VMReaction::Test(*P),TEXT("element pair matrix, cover, target limits and boss resistance"));
            Check(VMReaction::TestChain(*P),TEXT("primary reaction windows, co-op credit and chain guards"));
            Check(VMReaction::TestArt(*this),TEXT("reaction visual lifetimes and reduced motion"));
            Check(VMBuild::Test(),TEXT("branch forks, insight refund, paid exchange and varied discovery pool"));
            Check(VMGate::Test(),TEXT("ready thresholds, countdown cancellation, expiry and vote ties"));
            Check(VMEcho::Test(*P),TEXT("1000 Echo decks, timing, stale or invalid slots, trial outcomes and input zones"));
            Check(VMEchoPower::Test(*P),TEXT("18 Echo effects, chains, cooldowns, walls and boss control limits"));
        }
        P->Auto=false;
        if(Step==4) Key(EKeys::RightMouseButton,true);
        if(Step==11) Check(P->WantsScope && P->Aim>0,TEXT("right mouse via PlayerController"));
        PC->SetControlRotation((Puppets[0].Model.WeakSpot()-P->Origin()).Rotation());
        if(Step>=26 && P->Aim>=1)
        {
            Photo(TEXT("04-ADS"));
            Next();
        }
        return;
    }
    if(Stage==5 && Step>4)
    {
        FVector D=(Puppets[0].Model.WeakSpot()-P->Origin()).GetSafeNormal();
        PC->SetControlRotation(D.Rotation()); P->View(.017f,0,0);
        const float HP=Foes[0].HP+Foes[0].Shield;
        P->Act(0,0,P->Eye->GetForwardVector());
        Check(Foes[0].HP+Foes[0].Shield<HP && P->Kit.Ammo==P->Kit.MaxAmmo()-1,TEXT("sighted shot connects"));
        if(!Foes.IsEmpty() && Foes[0].HP>0)
        {
            const FVector Where=P->Eye->GetComponentLocation();
            if(Run.WaveBand>0)
            {
                TGuardValue<FVMKit> Kit(P->Kit,FVMKit());
                TGuardValue<FVMCombo> Combo(P->Combo,FVMCombo());
                TGuardValue<FVMFoe> Target(Foes[0],Foes[0]);
                TGuardValue<float> Delay(P->FireTimer,0);
                P->Kit.Surges=3<<VMSurge::Vortex;
                P->Eye->SetWorldLocation(Puppets[0].Model.WeakSpot()-D*56);
                Foes[0].Shield=0;
                Foes[0].HP=5000;
                P->Shoot(D);
                const float Plain=5000-Foes[0].HP;
                VMPair::Trigger(*P,VMSurge::Vortex,Foes[0].Pos);
                VMPair::Trigger(*P,VMSurge::Spike,Foes[0].Pos);
                const float Before=Foes[0].HP;
                P->FireTimer=0;
                P->Shoot(D);
                Check(Plain>0 && Before-Foes[0].HP>Plain && P->Kit.WeakHits==2,TEXT("Thunderhead boosts a real shot without double weak credit"));
                P->Eye->SetWorldLocation(Where);
            }
            const float Shield=Foes[0].Shield;
            Foes[0].Shield=100;
            P->Eye->SetWorldLocation(Puppets[0].Model.WeakSpot()-D*56);
            P->FireTimer=0;
            int WasWeak=P->Kit.WeakHits;
            P->Act(0,0,D);
            Check(P->Kit.WeakHits==WasWeak+1 && Foes[0].Shield<100 && Foes[0].Shield>0,TEXT("56cm camera shot lands on weak point and shield absorbs it"));
            P->Eye->SetWorldLocation(Where);
            Foes[0].Shield=Shield;
        }
        Key(EKeys::RightMouseButton,false);
        P->Act(1,0,D);
        Check(P->Reload>0,TEXT("manual reload initiated"));
        P->WantsScope=false;
        Next();return;
    }
    if(Stage==6)
    {
        if(Time>=.65f && Time-Dt<.65f) Photo(TEXT("05-Reload"));
        if(Time>2.1)
        {
            Check(P->Kit.Ammo==32 && P->Reload<=0,TEXT("reload finished"));
            P->WantsScope=true; P->Stance(false,true);
            Next();
        }
        return;
    }
    if(Stage==7)
    {
        if(Step==1) P->Kit.Gun=Index;
        if(Index==5 && !SawAttack && Time<6.f) return;
        if(Time>.4 && Step>10)
        {
            P->Kick=.79f; P->Land=1;
            P->View(.016f,21,-7);
            FVector Axis=P->Eye->GetForwardVector(), O=P->Origin();
            float A=((P->Weapon.Sight()-O)^Axis).Size();
            float B=((P->Weapon.SightFront()-O)^Axis).Size();
            UE_LOG(LogTemp,Display,TEXT("VM ADS family=%d center_cm=%.6f front_cm=%.6f fov=%.1f"),Index,A,B,P->Eye->FieldOfView);
            Check(A<.01 && B<.01 && (Axis|(P->Weapon.SightFront()-P->Weapon.Sight()))>1,TEXT("physical ADS during kick and turn"));
            if(Index==2) Photo(TEXT("06-Rail"));
            Step=0; Time=0;
            if(++Index==6)
            {
                Check(SawAttack,TEXT("live attack wind-up telegraphs damage"));
                P->WantsScope=false; P->Stance(true,false);
                P->Kit.Gun=0;
                PC->SetControlRotation(FRotator::ZeroRotator);
                Next();
            }
        }
        return;
    }
    if(Stage==8)
    {
        P->AddMovementInput(FVector::ForwardVector);
        if(Time>.42)
        {
            Check(P->GetVelocity().Size2D()>640 && P->GetActorLocation().X>Level.Start.X+120,TEXT("sprint acceleration"));
            P->Jump(); Next();
        }
        return;
    }
    if(Stage==9 && Time>.21)
    {
        static int Action=0;
        if(Action==1)
        {
            if(P->Swing>0) return;
            P->Act(3,0,FVector::ForwardVector);
            Check(Thrown.Num()==1 && Thrown[0].Age<0,TEXT("grenade waits for throw animation"));
            Action=2;
            return;
        }
        if(Action==2)
        {
            if(P->ThrowTime>0) return;
            P->Act(4,0,FVector::ForwardVector);
            Check(P->Grenade>0 && P->Skill>0 && P->TacticalTime>0,TEXT("melee ordnance and tactical"));
            Action=3;
            return;
        }
        if(Action==3)
        {
            if(!Thrown.IsEmpty() && Time<2.35f) return;
            Check(Thrown.IsEmpty() && Time>1.15f,TEXT("live grenade resolves after release and swept flight"));
            Next();return;
        }
        Action=1;
        Check(P->GetActorLocation().Z>135,TEXT("jump"));
        Check(P->GetVelocity().Size2D()>600,TEXT("release forward mid-jump retains sprint momentum"));
        P->StopJumping();P->Stance(false,false);
        P->Act(2,0,FVector::ForwardVector);
        P->Act(3,0,FVector::ForwardVector);
        Check(P->Swing>0 && P->Grenade<=0,TEXT("melee occupies support hand until re-grip"));
        P->GetCharacterMovement()->StopMovementImmediately();
        return;
    }

    if(Stage==10)
    {
        // Real ADS and a live attack were exercised above. Only accelerate
        // combat, leaving the reward, gate, shop and save flows intact.
        static int RewardStep=0,GateStep=0;
        static int TrialId=INDEX_NONE;
        static bool TestedTrial=false;
        static int CrewXP=0;
        P->Guard=120;
        if(Run.Stage==VM::Fight)
        {
            RewardStep=GateStep=0;
            Run.Countdown=0;
            if(!Run.WaveBand || (Run.WaveBand<3 && Run.Remaining==Pending)) StandAt(2);
            if(Pending>0) WaveClock=0;
            if(Run.Leg==2 && Run.WaveBand && !TestedTrial && TrialId!=INDEX_NONE)
            {
                TestedTrial=true;
                Check(P->Kit.EchoTrial==TrialId && P->Kit.EchoProgress==0,TEXT("resume keeps the chosen trial at room start"));
                // Exercise the full timed sequence through its ordinary events,
                // including a pilot with no equipped powers on their first run.
                for(int J=0;J<12;++J) for(int I=0;I<6;++I)
                    VMEchoPower::Fire(*P,VMEchoPower::EAction(I),P->Origin());
                Check(P->Kit.EchoProgress>0 && !P->Kit.EchoBank && !Run.SeenEchoes,
                    TEXT("a completed task waits for room clear before granting a power"));
            }
            if(Run.Hold() && !Run.Remaining)
            {
                VMObjective::DriveTest(this,P);
                VMObjective::Step(this,.075f);
            }
            for(int I=0;I<Foes.Num();I++)
            {
                if(Foes[I].HP<=0) continue;
                if(Foes[I].Boss && !SawBoss)
                {
                    if(Foes[I].Arrival<.68f || !Puppets.IsValidIndex(I) || !Puppets[I].Actor.IsValid()) continue;
                    SawBoss=true;
                    Check(FVector::Dist2D(Foes[I].Pos,Level.Spawns[0])<600,TEXT("boss enters through reserved open spawn"));
                    Photo(TEXT("06-Boss"));
                    continue;
                }
                DamageFoe(I,1.e4f,VM::Kinetic,P);
            }
            return;
        }
        if(Run.Stage==VM::Reward && !P->Kit.Claimed)
        {
            // Avoid stale stage transitions closing the menu on the next
            // player tick. Allow the opening melee animation to complete.
            if(P->LastStage!=VM::Reward || P->Swing>0) return;
            ++RewardStep;
            if(RewardStep==1)
            {
                StandAt(0);
                Prior=P->Kit;
                Check(P->Focus()==0,TEXT("chest focus"));
                if(Run.Leg>1) P->Interact();
            }
            if(Run.Leg==1)
            {
                P->Auto=false;
                if(RewardStep==2) Key(EKeys::E,true);
                if(RewardStep==4) Key(EKeys::E,false);
                if(RewardStep==6) Photo(TEXT("07-Loot"));
                if(RewardStep<9) return;
                P->Auto=true;
            }
            using namespace VMReward;
            const auto Hand=Deal(Run,P->Kit);
            int Slot=0;
            for(int I=0;I<3;++I)
            {
                const auto Kind=Hand[I].Kind;
                if(Run.Leg==1?Kind==EKind::Gun:Run.Boss()?Kind==EKind::Path:Kind==EKind::Upgrade || Kind==EKind::Artifact || Kind==EKind::Surge)
                {
                    Slot=I;
                    break;
                }
            }
            if(Run.Boss() && Snaps)
            {
                P->Selected=Slot;
                if(RewardStep==8) Photo(FString::Printf(TEXT("07-Path-%d"),Run.Leg));
                if(RewardStep<12) return;
            }
            Check(P->Screen==VM::Loot && P->Count()==3,TEXT("open three-card reward cache with interact"));
            if(P->Screen!=VM::Loot){FPlatformMisc::RequestExitWithStatus(false,2);return;}
            const auto Pick=Hand[Slot];
            P->Act(10+VM::Loot,3,FVector::ForwardVector);
            Check(!P->Kit.Claimed && P->Screen==VM::Loot,TEXT("reject obsolete fourth slot"));
            P->Choose(Slot);
            Check(P->Kit.Claimed && P->Screen==VM::None,TEXT("claim once and release menu input"));
            if(Run.Leg==1)
            {
                Acquired=P->Kit;
                Check(Acquired.Gun==Pick.Id && Acquired.Mod==Pick.Mod && Acquired.Tier==Pick.Tier &&
                    Acquired.GunRoll==Pick.Roll && Pick.Roll.Level>0,TEXT("offered weapon keeps modifier, tier and roll"));
            }
            return;
        }
        if(Run.Stage==VM::Gate)
        {
            if(Displayed!=VM::Gate || P->LastStage!=VM::Gate) return;
            ++GateStep;
            if(GateStep==1)
            {
                Check(Run.XP>CrewXP && Run.CanResume && Run.SavedLeg==Run.Leg,TEXT("cleared room grants XP and snapshots the gate"));
                CrewXP=Run.XP;
            }
            if(Run.Leg==1 && GateStep<=11)
            {
                P->Auto=false;
                if(GateStep==1)
                {
                    const bool Dropped=!Drops.IsEmpty() && Drops.Last().Gun==Prior.Gun && Drops.Last().Ammo==Prior.Ammo;
                    Check(Dropped,TEXT("previous gun and magazine discarded"));
                    if(Dropped) LookAtDrop(Drops.Last());
                }
                if(GateStep==2) Key(EKeys::E,true);
                if(GateStep==4) Key(EKeys::E,false);
                if(GateStep==6)
                {
                    Check(SameWeapon(P->Kit,Prior) && P->Kit.Ammo==Prior.Ammo,TEXT("E swaps back to floor weapon"));
                    if(!Drops.IsEmpty())
                    {
                        LookAtDrop(Drops.Last());
                        P->Interact();
                    }
                    Check(SameWeapon(P->Kit,Acquired),TEXT("swapping twice retains weapon roll"));
                    P->Menu(VM::None);
                }
                if(GateStep==9)
                {
                    StandAt(2);
                    P->Interact();
                    P->Choose(1);
                    Check(P->Screen==VM::EchoVault && P->Count()==3,TEXT("route offers two trials or skip"));
                    TrialId=VMEcho::Offer(Run,P->Kit,0);
                    P->Menu(VM::None);
                    Check(TrialId>=0 && P->Kit.EchoTrial<0 && !P->Kit.EchoBank && !P->GateBallot,
                        TEXT("previewing a trial leaves no commitment"));
                    Save(true);
                    const auto Before=Drops;
                    TArray<uint8> Bytes;
                    bool Wrote=UGameplayStatics::SaveGameToMemory(Profile,Bytes);
                    auto* Loaded=Wrote?Cast<UVMProfile>(UGameplayStatics::LoadGameFromMemory(Bytes)):nullptr;
                    Check(Loaded && Loaded->Crew.Num()==1 && Loaded->Kits.Num()==1 && Loaded->Field.Num()==Before.Num(),TEXT("engine save serialization retains crew, kits and pickups"));
                    if(Loaded) Profile=Loaded;
                    EnterBase(); Launch(0,true);
                    bool Restored=Before.Num()==Drops.Num();
                    if(Restored) for(int I=0;I<Drops.Num();I++)
                        Restored&=Before[I].ID==Drops[I].ID && Before[I].Pos==Drops[I].Pos && Before[I].Gun==Drops[I].Gun;
                    Check(Run.Stage==VM::Gate && Run.XP==CrewXP && SameWeapon(P->Kit,Acquired) && Restored,TEXT("restore cleared checkpoint and floor inventory without duplicate XP"));
                    Check(P->Kit.EchoTrial<0 && TrialId==VMEcho::Offer(Run,P->Kit,0),
                        TEXT("gate resume keeps the offers without readying the player"));
                }
                return;
            }
            if(Run.Leg==2 && GateStep<=(Snaps?24:6))
            {
                const FVMDrop* Crate=Drops.FindByPredicate([](const FVMDrop& D){return D.Cost>0;});
                if(GateStep==1)
                {
                    if(TrialId>=0)
                    {
                        const int Bit=1<<TrialId;
                        Check(TestedTrial && P->Kit.EchoTrial==INDEX_NONE && P->Kit.Echoes==Bit &&
                            P->Kit.EchoBank==Bit && Run.SeenEchoes==Bit && !VMEcho::Settle(*P),
                            TEXT("room clear pays the trial once and records the discovery"));
                        P->Menu(VM::Backpack); P->Panel=P->PageTabs()-1;
                        P->Choose(0);
                        Check(P->Kit.EchoBank==Bit && !P->Kit.Echoes && Profile->Kits.Num()==1 &&
                            !Profile->Kits[0].Echoes,TEXT("unsocketed Echo stays in the saved inventory"));
                        P->Choose(0);
                        Check(P->Kit.Echoes==Bit,TEXT("inventory reequips the learned power at a gate"));
                        P->Menu(VM::None);
                    }
                    Check(Crate!=nullptr,TEXT("seeded mystery relic present"));
                    if(Crate) LookAtDrop(*Crate);
                }
                if(GateStep==3) Photo(TEXT("08-Relic"));
                if(GateStep==4 && Crate)
                    Check(VMRelic::Test(this,P),TEXT("full relic collection buys a health shard once and preserves the gate snapshot"));
                if(GateStep==21) Photo(TEXT("08-Relic-Open"));
                if(GateStep==5 && Crate)
                {
                    const int Cost=Crate->Cost,Old=P->Kit.Money,ID=Crate->ID;
                    P->Interact();
                    Check(P->Kit.Relics!=0 && P->Kit.Money==Old-Cost &&
                        !Drops.ContainsByPredicate([ID](const auto& D){return D.ID==ID;}),TEXT("buy one relic and remove its crate"));
                }
                return;
            }
            if(Snaps && (Run.Leg==4 || Run.Leg==8) && GateStep<=4 &&
                (VMVisit::Patrol(Run,Run.Leg+1,1)!=VMVisit::EPatrol::None ||
                 VMVisit::Patrol(Run,Run.Leg+1,2)!=VMVisit::EPatrol::None))
            {
                if(GateStep==1)
                {
                    const FVector Spot=Level.Stations[0]+FVector(-190,-262,92);
                    P->SetActorLocation(Spot);
                    PC->SetControlRotation((Level.Stations[2]+FVector(0,0,135)-P->Origin()).Rotation());
                    P->HitMark=P->MessageTime=0;
                }
                if(GateStep==3) Photo(TEXT("42-Patrol"));
                return;
            }
            if(Run.Leg==4)
            {
                StandAt(0); P->Interact(); P->Choose(0);
                Check(P->Kit.Mag>1,TEXT("cache purchase"));
                P->Panel=1;
                Check(P->PageTabs()==4 && P->Count()==6,TEXT("six rotating offers alongside services, conversions and Redline"));
                const auto BeforeShop=P->Kit;
                const auto Stock=VMFabricator::Offer(Run,P->Kit,0);
                const int OldDrops=Drops.Num();
                P->Kit.Money=Stock.Price*2;
                P->Choose(0);
                P->Choose(0);
                Check(P->Kit.Gun==Stock.Card.Id && P->Kit.GunRoll==Stock.Card.Roll &&
                    P->Kit.Money==Stock.Price && P->Kit.ShopSpent==BeforeShop.ShopSpent+Stock.Price &&
                    Drops.Num()==OldDrops+1 && Drops.Last().Gun==BeforeShop.Gun &&
                    Drops.Last().Roll==BeforeShop.GunRoll,TEXT("buy once and drop the previous gun intact"));
                P->Kit=BeforeShop;
                Drops.SetNum(OldDrops);
                Save(true);
                P->Menu(VM::None);
            }
            if(Run.Departure() && P->Screen==VM::Departure)
            {
                // Screenshot requests resolve at the end of the frame.
                if(Snaps && GateStep<8)
                {
                    if(GateStep==3) Photo(TEXT("08-Ship"));
                    if(GateStep==4) P->Selected=1;
                    if(GateStep==6) Photo(TEXT("08-Push"));
                    return;
                }
                P->Selected=0;
                const int Balance=Run.Points;
                P->Choose(0);
                Check(Run.Stage==VM::Extracted && Run.Points==Balance+3 && Run.Settled==3 &&
                    Run.Stake==0 && !Run.CanResume,TEXT("Earth extraction banks the bonus and closes the expedition"));
                return;
            }
            const int Old=Run.Leg;
            StandAt(2);
            Check(P->Focus()==2,TEXT("focused exit portal"));
            P->Interact();
            if(Old<Run.RoomCount())
            {
                const int Choices=Run.Path(1)<3?3:1;
                Check(P->Screen==VM::RouteMap && Run.Leg==Old && P->RoutePreviews.Num()==Choices &&
                    P->Selected==Choices/2,TEXT("gate opens a forecast before committing"));
                P->Menu(VM::None);
                Check(Run.Stage==VM::Gate && Run.Leg==Old,TEXT("backing out keeps the checkpoint"));
                P->Interact();
                P->Choose(P->Selected);
                if(P->Screen==VM::EchoVault) P->Choose(Old==1?0:2);
            }
            Check(Run.Leg==Old+1 || (Old==Run.RoomCount() && P->Screen==VM::Departure && P->Count()==2 &&
                Run.Stage==VM::Gate && Run.CanResume),TEXT("gate advances or opens the ship decision"));
            if(Run.Leg==2 && Old==1)
            {
                const int Seed=Run.Layout();
                EnterBase(); Launch(0,true);
                Check(Run.Stage==VM::Fight && Run.Leg==2 && Run.Layout()==Seed && SameWeapon(P->Kit,Acquired),TEXT("restore checkpoint and weapon"));
            }
            return;
        }
        if(Run.Stage==VM::Extracted)
        {
            Check(SawBoss && Run.Points>=7 && Run.XP>0 && Run.Victories==1 && !Run.CanResume && Run.ClearMask==1 &&
                Run.Furthest==2 && Run.NextWorld==0,TEXT("first clear survives extraction and the next launch starts at depth zero"));
            Banked=P->Kit;
            Check(History.Num()==1 && History[0].Summary.Contains(TEXT("Earth")) &&
                History[0].Summary.Contains(TEXT("Extracted")) && History[0].Loadouts.Num()==1 &&
                History[0].Loadouts[0].Gear.Contains(Banked.Arm().Name) &&
                History[0].Difficulty==TEXT("Medium   /   Medium"),
                TEXT("debrief retains both gate choices across resume and the final loadout"));
            Check(Banked.Relics!=0 && Banked.Mag>1 && Run.LifetimeDamage>0 && Banked.Rank==2,TEXT("extraction retains relics, upgrades, paths and lifetime stats"));
            Photo(TEXT("08-Extraction"));
            Next();
        }
        return;
    }
    if(Stage==11)
    {
        if(Step==4) EnterBase();
        if(Step==9)
        {
            StandAt(2); P->Interact();
            Check(P->Screen==VM::Archive,TEXT("upgrade station"));
            const int Points=Run.Points;
            P->Choose(0);
            Check(Run.HasUnlock(0,0) && Run.Points==Points-VM::Price(0,0),TEXT("operator unlock applies correct point cost"));
        }
        if(Step==10){P->Panel=2;P->Selected=2;}
        if(Step==11)
        {
            Check(P->Stand.IsValid() && P->StandId==VMSuit::HiddenItemKey,TEXT("secret weapon uses sealed case"));
            P->Panel=0; P->Selected=0;
        }
        if(Step==12) Photo(TEXT("09-Upgrades"));
        if(Step==13)
        {
            P->Panel=4; P->Choose(1);
            Check(P->Kit.Coat==2 && Run.OwnsFinish(2),TEXT("Archive unlock equips Ice glass"));
            P->Menu(VM::None); StandAt(0); P->Interact(); P->Panel=1;
            const auto Choices=VMArmory::Extras(Run);
            P->Choose(Choices.Find(4)); P->Selected=Choices.Find(6);
            Check(P->Selected>=0 && !Choices.Contains(7),TEXT("equippable finishes exclude locked Orchid"));
        }
        if(Step==17)
        {
            Check(P->Screen==VM::Roster && P->Stand.IsValid() && P->StandId==128+P->Kit.Op &&
                P->Kit.Coat==0 && Profile->FinishFor(P->Participant)==0,TEXT("preview owned finish without equipping"));
            P->MessageTime=0;
            Photo(TEXT("09-Finish"));
        }
        if(Step==20)
        {
            P->Choose(P->Selected);
            P->Act(10+VM::Roster,107,FVector::ForwardVector);
            Check(P->Kit.Coat==2 && !Run.OwnsFinish(3) && Profile->FinishFor(P->Participant)==2,
                TEXT("equip owned finish and reject locked Orchid"));
        }
        if(Step==23)
        {
            P->Menu(VM::None);
            StandAt(3); P->Interact();
            Check(P->Screen==VM::Launch && P->Count()==6,TEXT("no Continue after extraction"));
            P->Choose(0);
            Check(Run.World==0 && Run.Stage==VM::Fight && !P->Kit.Relics && P->Kit.Mag==1 &&
                P->Kit.Path==-1 && !P->Kit.Rank && !Run.Stake && !Run.Pushes && Run.HasUnlock(0,0),
                TEXT("new Earth expedition resets the build and keeps account unlocks"));
        }
        if(Step==24) EnterBase();
        if(Step==26)
        {
            StandAt(3); P->Interact();
            Check(P->Screen==VM::Launch && P->Count()==7 && P->Selected==6,TEXT("suspended Earth defaults to Continue"));
            P->Choose(0);
            Check(P->Screen==VM::Restart && !P->Selected && Run.CanResume,TEXT("new expedition asks before replacing a live run"));
            Photo(TEXT("10-Restart"));
        }
        if(Step==27)
        {
            const int Seed=Run.Seed;
            P->Choose(0);
            Check(P->Screen==VM::Launch && Run.CanResume && Profile->Checkpoint.Seed==Seed,TEXT("cancel preserves the suspended checkpoint"));
        }
        if(Step==29) Photo(TEXT("10-Continue"));
        if(Step==31)
        {
            P->Choose(6);
            Check(Run.Stage==VM::Fight && Run.World==0 && Run.Leg==1 && Run.SavedWorld==0 && Run.Kills==0 &&
                P->Kit.HP==P->Kit.MaxHP() && P->Kit.Ammo==P->Kit.MaxAmmo() && !P->Kit.Relics &&
                Run.HasUnlock(0,0),TEXT("continue the new Earth checkpoint"));
            Check(P->Kit.Coat==2 && Run.ChoiceBits==0,TEXT("current finish overrides banked kit and new sector clears gate choices"));
            Index=1; Next();
        }
        return;
    }
    if(Stage==12)
    {
        if(Step==2)
        {
            // Isolate destination lighting without exposing a direct campaign launch.
            if(Index>1) Launch(0,false);
            Run.World=Index;
            SetRoom(1,1);
        }
        if(Step==5) Run.Countdown=0;
        if(Step==16)
        {
            Check(CheckSun(Lighting.Get()),TEXT("destination lights use distinct forward priorities"));
            Photo(FString::Printf(TEXT("Planet-%d"),Index));
        }
        if(Step>=21)
        {
            // A carried Second Heart can legitimately rescue the first hit.
            P->Guard=0;P->Wound(1000);
            if(P->Kit.HP<=0 || Step>23) Next();
        }
        return;
    }
    if(Stage==13 && Step>2)
    {
        Check(Run.Stage==VM::Lost && !Run.CanResume,TEXT("death clears the checkpoint and opens debrief"));
        Check(Run.OwnsFinish(2) && P->Kit.Coat==2 && Profile->FinishFor(P->Participant)==2 &&
            History.Num()==Index+1 && History[0].Summary.Contains(TEXT("Lost")) &&
            History[0].Summary.Contains(Run.PlaceName()),TEXT("wipe retains owned finish and records destination and loss"));
        if(++Index==6) { EnterBase(); Next(); }
        else {EnterBase();Step=0;Time=0;Stage=12;}
        return;
    }
    if(Stage==14)
    {
        if(Step==4)
        {
            Check(VMRecordTest(Profile),TEXT("mixed save migration preserves summaries and ownership after a wipe"));
            Check(VMCheckpoint::Test(),TEXT("checkpoint rotation, interruption, validation and newer save protection"));
            StandAt(4); P->Interact();
            Check(P->Screen==VM::Records && P->Count()==6 && P->Kit.Coat==2,TEXT("base records and equipped finish after wipe"));
            P->Selected=5; P->MessageTime=0;
        }
        if(Step==8) Photo(TEXT("11-Records"));
        if(Step==9)
        {
            P->Menu(VM::None);
            Launch(0,false);
            // A suspended Luna kit would lose two of its three exposed
            // points on a wipe. Intentionally replacing it costs the same.
            Run.World=1; Run.Pushes=1; Run.Stake=3;
            P->Kit.Relics=17;
            SetRoom(1,1);
            EnterBase();
        }
        if(Step==11)
        {
            const int Points=Run.Points;
            StandAt(3); P->Interact(); P->Choose(0); P->Choose(1);
            Check(Run.Stage==VM::Fight && Run.World==0 && Run.Points==Points+1 && Run.Pushes==0 &&
                Run.Stake==0 && !P->Kit.Relics && Run.SavedWorld==0 && Profile->Checkpoint.World==0 &&
                Profile->Account.Points==Points+1,TEXT("confirmed restart settles old bonus once and saves a fresh Earth kit"));
        }
        if(Step==12)
        {
            UE_LOG(LogTemp,Display,TEXT("VM VERIFY COMPLETE errors=%d"),Errors);
            FPlatformMisc::RequestExitWithStatus(false,Errors?2:0);
            Test=false;
        }
    }
}
#endif // !UE_BUILD_SHIPPING
