#include "VMGame.h"
#if !UE_BUILD_SHIPPING
#include "VMImpact.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "UnrealClient.h"

namespace VMImpactReview
{
// One representative single-lane firearm for each damage type, in enum order.
constexpr int32 Guns[]={0,2,5,7,20,4};
constexpr int32 Powers[]={0,1,2,3,4,5};
constexpr int32 GunTicks=72,BlastTicks=108,Total=6*(GunTicks+BlastTicks);

static bool Exercise(AVMState* S,AVMPilot* P)
{
    int32 Checks=0,Errors=0;
    auto Check=[&](bool Ok,const TCHAR* Name)
    {
        ++Checks;
        if(!Ok)
        {
            ++Errors;
            UE_LOG(LogTemp,Error,TEXT("VM IMPACT FAIL %s"),Name);
        }
    };
    // The fixture stands 496 cm straight ahead. A floor hit directly in
    // front of it can leave a burn long after the surface blast retires.
    const FVector Floor=S->Level.Start+FVector(0,436,0);
    const FVector Axis=(Floor-P->Origin()).GetSafeNormal();
    const FVector Foe=S->Puppets[0].Model.Core();
    const FVector ToBody=(Foe-P->Origin()).GetSafeNormal();
    Check(S->Trace(P->Origin(),FVector::UpVector,10000)==10000,TEXT("open sky"));
    VMImpact::Clear(S);
    for(float Motion:{1.f,0.f})
    {
        P->Shake=Motion;
        for(int32 E=0;E<6;++E)
        {
            auto& K=P->Kit;
            // Each element gets a fresh target for the isolated mark test.
            S->Foes[0].Primer=INDEX_NONE;
            S->Foes[0].ReactAfter=0;
            K=FVMKit();
            K.Gun=Guns[E];
            Check(K.Arm().Element==E,TEXT("element fixture"));
            auto Fire=[&](FVector D)
            {
                P->FireTimer=0;
                K.Ammo=K.MaxAmmo();
                P->Shoot(D);
                Check(K.Ammo==K.MaxAmmo()-1,TEXT("real shot"));
            };
            Fire(FVector::UpVector);
            Check(!VMImpact::Active(S),TEXT("no sky residue"));
            Fire(Axis);
            VMImpact::Tick(S,.07f);
            Check(VMImpact::Active(S)==1 && VMImpact::Quads(S)>0,TEXT("floor contact rendered"));
            VMImpact::Tick(S,.68f);
            Check(VMImpact::Active(S)==1 && VMImpact::Quads(S)>0,TEXT("surface residue remains visible"));
            VMImpact::Tick(S,2);
            Check(!VMImpact::Active(S) && !VMImpact::Quads(S),TEXT("round retired"));
            if(E==VM::Heat)
            {
                const FVector NearTarget=S->Level.Start+FVector(436,0,0);
                Fire((NearTarget-P->Origin()).GetSafeNormal());
                VMImpact::Tick(S,2);
                auto& Target=S->Foes[0];
                Check(!VMImpact::Active(S) && Target.Burn>0 && Target.ElementMarks==1 && VMImpact::Quads(S)>0,
                    TEXT("incendiary splash leaves a visible burn after the blast ends"));
                Target.Burn=0;
                Target.ElementMarks=0;
                VMImpact::Tick(S,.016f);
                Check(!VMImpact::Quads(S),TEXT("splash burn retired"));
            }
            S->Foes[0].Shield=9999;
            Fire(ToBody);
            VMImpact::Tick(S,.06f);
            const int32 Hits=VMImpact::Active(S);
            Check(S->Foes[0].Shield<9999 && Hits>0 && VMImpact::Quads(S)>0,TEXT("body hit rendered"));
            if(K.Arm().Family==2 || K.Arm().Family==4)
                Check(Hits==2,TEXT("pierced creature plus terminal surface"));
            constexpr uint8 Marks[]={0,0,1,4,2,8};
            auto& F=S->Foes[0];
            Check(F.ElementMarks==Marks[E],TEXT("shot sets matching enemy status"));
            VMImpact::Tick(S,.25f);
            Check(VMImpact::Quads(S)>0,TEXT("sustained contact"));
            VMImpact::Tick(S,2);
            // The target is frozen for this fixture. Advance only the
            // presentation to separate status visuals from the shot.
            Check(!VMImpact::Active(S) && (VMImpact::Quads(S)>0)==(Marks[E]!=0),TEXT("status outlasts shot"));
            F.Burn=F.Slow=0;
            F.ElementMarks=0;
            VMImpact::Tick(S,.016f);
            Check(!VMImpact::Quads(S),TEXT("expired status cleared"));
            S->AbilityImpact(P,Powers[E],Floor+FVector(0,0,6),440,S->Run.Serial,FVector::UpVector);
            VMImpact::Tick(S,.14f);
            Check(VMImpact::Active(S)==1 && VMImpact::Quads(S)>0,TEXT("ordnance impact rendered"));
            VMImpact::Tick(S,2);
            Check(!VMImpact::Active(S) && !VMImpact::Quads(S),TEXT("blast retired"));
        }
    }
    P->Shake=1;
    // A tight shotgun cluster should cost no more than one full-size hit.
    VMImpact::Spawn(S,Floor,FVector::UpVector,VM::Cold,0,false);
    VMImpact::Tick(S,.01f);
    const int32 Single=VMImpact::Quads(S);
    VMImpact::Spawn(S,Floor,FVector::UpVector,VM::Cold,0,false);
    VMImpact::Tick(S,.01f);
    Check(Single>0 && VMImpact::Quads(S)==Single,TEXT("overlapping impacts coalesced"));
    for(int32 I=0;I<100;++I) VMImpact::Spawn(S,Floor+FVector(0,I*18,0),FVector::UpVector,I%6,0,false);
    Check(VMImpact::Active(S)==24,TEXT("bullet budget"));
    for(int32 I=0;I<20;++I) VMImpact::Spawn(S,Floor+FVector(0,I*64,0),FVector::UpVector,I%6,470,false);
    VMImpact::Tick(S,.08f);
    Check(VMImpact::Active(S)==32 && VMImpact::Quads(S)>0 && VMImpact::Quads(S)<=4096,TEXT("combined geometry budget"));
    const int32 Peak=VMImpact::Quads(S);
    const int32 Old=S->Run.Serial;
    S->SetRoom(2,1,false);
    Check(!VMImpact::Active(S) && !VMImpact::Quads(S),TEXT("room cleanup"));
    S->AbilityImpact(P,0,Floor,470,Old,FVector::UpVector);
    Check(!VMImpact::Active(S),TEXT("reject stale impact"));
    UE_LOG(LogTemp,Display,TEXT("VM IMPACT checks=%d errors=%d stress_quads=%d"),Checks,Errors,Peak);
    return !Errors;
}
}

// Record real weapon and ability actions from a fixed position. The target is
// frozen so its movement cannot change the comparison between scenes.
bool VMImpactTest(AVMState* S,AVMPilot* P,APlayerController* PC,int32 Step,bool& Done)
{
    using namespace VMImpactReview;
    if(!S->Test || S->GetNetMode()!=NM_Standalone) return false;
    static bool Capture=FParse::Param(FCommandLine::Get(),TEXT("VMImpactCapture"));
    static FString Dir;
    static bool SawImpact=false;
    const int32 Tick=Step-1;
    if(Tick>=Total){Done=true;return true;}
    if(!Tick)
    {
        S->Pending=0;
        S->Run.Remaining=1;
        S->Foes.SetNum(1);
        Dir=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Impacts"));
        if(Capture) IFileManager::Get().MakeDirectory(*Dir,true);
        P->WantsScope=P->WantsSprint=false;
        P->FOV=90;
    }
    const bool Ordnance=Tick>=GunTicks*6;
    const int32 Frame=Ordnance?(Tick-GunTicks*6)%BlastTicks:Tick%GunTicks;
    const int32 E=Ordnance?(Tick-GunTicks*6)/BlastTicks:Tick/GunTicks;
    auto& F=S->Foes[0];
    if(Frame==0)
    {
        VMImpact::Clear(S);
        SawImpact=false;
        F.Pos=S->Level.Start+FVector(Ordnance?735:496,0,0);
        F.HP=F.MaxHP=18000;
        F.Shield=F.MaxShield=E==1?2100:0;
        F.Freeze=100;
        F.Wait=90;
        F.Arrival=1;
        F.Attack=F.Flinch=F.Burn=F.Slow=0;
        F.ElementMarks=0;
        F.Primer=INDEX_NONE;
        F.ReactAfter=0;
        F.Yaw=180;
        P->Kit=FVMKit();
        P->Kit.Gun=Ordnance?0:Guns[E];
        P->Kit.Power=Ordnance?Powers[E]:0;
        P->Kit.Ammo=P->Kit.MaxAmmo();
        P->Skill=P->Grenade=P->CueTime=P->HitMark=P->Guard=P->FireTimer=0;
        P->Shake=1;
        const FVector Target=F.Pos+FVector(0,0,42);
        PC->SetControlRotation((Target-P->Origin()).Rotation());
    }
    if(!Capture && Step==5)
    {
        Done=true;
        return Exercise(S,P);
    }
    if(!Capture) return true;
    if(Frame==10 || (!Ordnance && (E==0 || E==4) && (Frame==19 || Frame==28)))
    {
        const FVector Target=Ordnance?F.Pos+FVector(0,0,42):S->Puppets[0].Model.Core();
        P->Act(Ordnance?3:0,0,(Target-P->Origin()).GetSafeNormal());
    }
    if(VMImpact::Quads(S)>0) SawImpact=true;
    if(Tick%2==1)
        FScreenshotRequest::RequestScreenshot(Dir/FString::Printf(TEXT("Hit-%04d.png"),Tick/2),false,false);
    if(Frame==(Ordnance?BlastTicks:GunTicks)-1)
    {
        UE_LOG(LogTemp,Display,TEXT("VM IMPACT scene=%d contact=%d damage=%d"),E+(Ordnance?6:0),int(SawImpact),P->Kit.DamageDone);
        if(!SawImpact || P->Kit.DamageDone<=0) return false;
    }
    return true;
}
#endif // !UE_BUILD_SHIPPING
