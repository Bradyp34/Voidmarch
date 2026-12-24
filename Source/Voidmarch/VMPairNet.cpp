#include "VMPair.h"
#if !UE_BUILD_SHIPPING
#include "VMGame.h"
#include "VMSurge.h"

// Continue the two-process test after the depot and conversion shot. The guest
// waits for the actual follow-up prompt before using the normal melee RPC.
void VMPair::NetCheck(AVMState& S)
{
    enum EPhase { Start,Dash,Melee,Burst,WaitAgain,DashBack,CheckReset,Done };
    struct FCheck
    {
        TWeakObjectPtr<AVMState> World;
        EPhase Phase=Start;
        double RetryAt=0;
    };
    static FCheck T;
    if(T.World.Get()!=&S){T=FCheck();T.World=&S;}
    if(T.Phase==Done) return;
    const auto Crew=S.Team();
    if(Crew.Num()!=2) return;
    const bool Host=S.HasAuthority();
    auto* Local=Crew[0]->IsLocallyControlled()?Crew[0]:Crew[1];
    auto* Remote=Local==Crew[0]?Crew[1]:Crew[0];
    if(!Local->IsLocallyControlled() || !Local->State || !Remote->State) return;
    auto* Captain=Host?Local:Remote;
    auto* Guest=Host?Remote:Local;
    const TCHAR* Peer=Host?TEXT("host"):TEXT("guest");
    const auto& R=S.Run;
    constexpr int SunMask=(1<<VMSurge::Sun)|(1<<VMSurge::Spool);
    constexpr int IceMask=(1<<VMSurge::Wake)|(1<<VMSurge::Edge);
    constexpr int Icebreaker=VMSurge::Edge/2;
    auto Fail=[&](const TCHAR* Why){
        UE_LOG(LogTemp,Error,TEXT("VM PAIR FAIL %s %s phase=%d room=%d wave=%d bursts=%d/%d"),
            Peer,Why,int(T.Phase),R.Leg,R.WaveBand,Captain->ComboBursts,Guest->ComboBursts);
        T.Phase=Done;
    };
    if(R.Stage!=VM::Fight || R.Leg!=5 || VMSurge::Slots(R)<2) return Fail(TEXT("wrong encounter"));
    if(T.Phase==Start)
    {
        if(Host)
        {
            for(auto* P:Crew) P->Guard=60;
            if(!R.WaveBand){Captain->AddMovementInput(FVector::ForwardVector);return;}
            if(S.Foes.IsEmpty() || R.Countdown>0) return;
            Captain->Kit.Surges=Captain->Kit.SurgeBank=SunMask;
            Guest->Kit.Surges=Guest->Kit.SurgeBank=IceMask;
            VMSurge::Trigger(*Captain,VMSurge::Sun,S.Foes[0].Pos+FVector(0,0,60));
            for(auto* P:Crew) P->ForceNetUpdate();
        }
        else if(!R.WaveBand || Captain->Kit.Surges!=SunMask || Guest->Kit.Surges!=IceMask) return;
        T.Phase=Dash;
    }
    // The captain's own prompt must stay intact throughout the guest's combo.
    // Its private timer must never reach the guest. Both see the same burst.
    float Time=0;
    if(!Host && (Captain->Combo.Need!=INDEX_NONE || Captain->Combo.Until!=0))
        return Fail(TEXT("private captain countdown leaked"));
    if(T.Phase>=WaitAgain)
    {
        if(Captain->ComboBursts) return Fail(TEXT("captain received a guest burst"));
        if(T.Phase==WaitAgain)
        {
            if(S.GetWorld()->GetTimeSeconds()<T.RetryAt) return;
            if(!Host) Guest->Act(2,0,Guest->GetControlRotation().Vector());
            T.Phase=DashBack;
        }
        if(T.Phase==DashBack)
        {
            if(Primed(*Guest,Time)!=VMSurge::Wake) return;
            if(!Host)
            {
                if(!Guest->GetMovementBase()) return;
                if(!Guest->TryDash(-1,0)) return Fail(TEXT("second dash rejected"));
            }
            T.Phase=CheckReset;
            return;
        }
        if(Guest->ComboBursts<2 || Finished(*Guest,Time)!=Icebreaker) return;
        if(Guest->ComboBursts!=2 || Guest->DashCooldown>0) return Fail(TEXT("predicted cooldown not cleared"));
        UE_LOG(LogTemp,Display,TEXT("VM PAIR RETURN %s guest=melee+dash bursts=2 cooldown=0"),Peer);
        T.Phase=Done;
        return;
    }
    if(Primed(*Captain,Time)!=(Host?int(VMSurge::Spool):INDEX_NONE) || (Host && Time<=0) ||
        Finished(*Captain,Time)!=INDEX_NONE || Captain->ComboBursts) return Fail(TEXT("captain state"));
    if(T.Phase==Dash)
    {
        if(Guest->ComboBursts || Primed(*Guest,Time)!=INDEX_NONE || Finished(*Guest,Time)!=INDEX_NONE)
            return Fail(TEXT("guest started with a prompt"));
        if(!Host)
        {
            if(!Guest->GetMovementBase()) return;
            if(!Guest->TryDash(1,0)) return Fail(TEXT("dash rejected"));
        }
        T.Phase=Melee;
        return;
    }
    if(T.Phase==Melee)
    {
        const int Next=Primed(*Guest,Time);
        if(Next==INDEX_NONE) return;
        if(Next!=VMSurge::Edge || Time<=0 || Time>Info(Icebreaker).Window || Guest->ComboBursts) return Fail(TEXT("dash prompt"));
        UE_LOG(LogTemp,Display,TEXT("VM PAIR PRIME %s guest needs melee, %.2f seconds"),Peer,Time);
        if(!Host) Guest->Act(2,0,Guest->GetControlRotation().Vector());
        T.Phase=Burst;
        return;
    }
    const int Result=Finished(*Guest,Time);
    if(Result==INDEX_NONE || !Guest->ComboBursts) return;
    if(Result!=Icebreaker || Time<=0 || Guest->ComboBursts!=1 || Primed(*Guest,Time)!=INDEX_NONE)
        return Fail(TEXT("guest finish"));
    UE_LOG(LogTemp,Display,TEXT("VM PAIR PASS %s room=%d builds=%d/%d guest=dash+melee pair=%d bursts=%d/%d"),
        Peer,R.Serial,Captain->Kit.Surges,Guest->Kit.Surges,Result,Captain->ComboBursts,Guest->ComboBursts);
    T.Phase=WaitAgain;
    T.RetryAt=S.GetWorld()->GetTimeSeconds()+Rest+.35;
}
#endif
