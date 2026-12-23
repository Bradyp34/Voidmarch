#include "VMAbility.h"
#if !UE_BUILD_SHIPPING
#include "VMGame.h"
#include "Camera/CameraComponent.h"

// One world per process. This fixture runs only with -VMNetCheck -VMFourCheck.
// Guests send their own commands through the same server RPC used by gameplay.
void VMAbility::NetReview(AVMState* State,float Dt)
{
    struct FReview
    {
        TWeakObjectPtr<AVMState> World;
        int32 Step=0,ImpactMask=0,Peak=0;
        bool SawMotion=false,ValidScale=true;
        float Wait=0;
    };
    static FReview Test;
    if(Test.World.Get()!=State)
    {
        Test=FReview();
        Test.World=State;
    }
    const bool Host=State->HasAuthority();
    const bool Zero=FParse::Param(FCommandLine::Get(),TEXT("VMZeroMotion"));
    if(Test.Step==3)
    {
        // Allow replicas to finish and disconnect before the host goes away.
        Test.Wait+=Dt;
        if(Test.Wait>(Host?5.f:1.5f)) FPlatformMisc::RequestExitWithStatus(false,0);
        return;
    }
    const auto Squad=State->Team();
    AVMPilot* Local=nullptr;
    for(auto* P:Squad)
    {
        if(Host) P->Guard=60;
        if(P->IsLocallyControlled() && P->GetController())
        {
            Local=P;
            P->Auto=true;
            P->Shake=Zero?0.f:1.f;
        }
    }
    if(!Local || Squad.Num()!=4) return;

    // Four independent ordnance and tactical IDs. Avoid the operators who
    // intentionally reset ordnance cooldowns when casting their tactical.
    constexpr int32 Operators[]={0,1,5,6};
    constexpr int32 Powers[]={8,9,10,11};
    if(State->Run.Stage==VM::Base && Host)
    {
        TSet<FString> Profiles;
        for(auto* P:Squad) if(!P->Participant.IsEmpty()) Profiles.Add(P->Participant);
        if(Profiles.Num()!=4) return;
        Test.Wait+=Dt;
        if(Test.Wait<1.f) return;
        for(int32 I=0;I<4;++I)
        {
            Squad[I]->Kit.Power=Powers[I];
            Squad[I]->Kit.Op=Operators[I];
            Squad[I]->ForceNetUpdate();
        }
        State->Launch(0,false);
        Test.Wait=0;
        return;
    }
    if(State->Run.Stage!=VM::Fight || State->Run.Countdown>0) return;
    int32 Spells=0;
    for(int32 Power:Powers) Spells|=1<<PowerId(Power);
    int32 Expected=Spells,Ready=0,Active=0;
    for(int32 Op:Operators) Expected|=1<<(TacticalBase+Op);
    for(auto* P:Squad)
    {
        Ready|=(1<<PowerId(P->Kit.Power)) | (1<<(TacticalBase+P->Kit.Op));
        if(P->Grenade>0) Active|=1<<PowerId(P->Kit.Power);
        if(P->Skill>0) Active|=1<<(TacticalBase+P->Kit.Op);
    }
    if(Ready!=Expected) return;

    // Cast notifications alone cannot satisfy the test. The marker must be
    // a live world actor produced by each corresponding impact.
    int32 Live=0;
    for(const auto& Mark:State->Markers)
        if(Mark.Actor.IsValid() && Mark.Id>=0 && Mark.Id<Count)
        {
            Test.ImpactMask|=1<<Mark.Id;
            if(Mark.Age>0)
            {
                const FVector Scale=Mark.Actor->GetActorScale3D();
                if(Zero) Test.ValidScale&=Scale.Equals(FVector::OneVector,0.001);
                else if(Scale.Z<0.995) Test.SawMotion=true;
            }
            ++Live;
        }
    Test.Peak=FMath::Max(Test.Peak,Live);
    Test.Wait+=Dt;
    if(Test.Step==0)
    {
        Local->Act(3,0,Local->Eye->GetForwardVector());
        Test.Step=1;
    }
    else if(Test.Step==1 && Local->Grenade>0 && !Local->Casting() && (Active&Spells)==Spells)
    {
        Local->Act(4,0,Local->Eye->GetForwardVector());
        Test.Step=2;
    }
    else if(Test.Step==2 && Active==Expected && State->AbilityEvents>=8 &&
        Test.ValidScale && (Zero || Test.SawMotion) &&
        (State->AbilityMask&Expected)==Expected && (Test.ImpactMask&Expected)==Expected && Test.Peak>=2)
    {
        UE_LOG(LogTemp,Display,TEXT("VM FOUR PASS %s motion=%d layout=%d spell=%d op=%d cooldowns=8 events=%d impacts=%x peak=%d"),
            Host?TEXT("host"):TEXT("guest"),int32(Local->Shake),State->Run.Layout(),Local->Kit.Power,
            Local->Kit.Op,State->AbilityEvents,uint32(Test.ImpactMask),Test.Peak);
        Test.Step=3;
        Test.Wait=0;
    }
    else if(Test.Wait>8.f)
    {
        UE_LOG(LogTemp,Error,TEXT("VM FOUR FAIL step=%d active=%x events=%d mask=%x impacts=%x peak=%d"),
            Test.Step,uint32(Active),State->AbilityEvents,uint32(State->AbilityMask),uint32(Test.ImpactMask),Test.Peak);
        FPlatformMisc::RequestExitWithStatus(false,2);
    }
}
#endif // !UE_BUILD_SHIPPING
