#include "VMMasteryNet.h"
#if !UE_BUILD_SHIPPING
#include "VMGame.h"
#include "VMBuild.h"
#include "VMMastery.h"
#include "VMEvadeNet.h"

// The guest's reliable stance changes acknowledge earlier purchase RPCs.
// In particular the host must see the rejected stale click before buying
// its own mastery, which unlocks the guest's next request in this replay.
void VMMastery::NetCheck(AVMState& S,AVMPilot& Captain,AVMPilot& Guest)
{
    enum EStep {Setup,Gate,First,Stale,Upgrade,Fight,Receipt,RefundDash,Done,Failed};
    struct FCheck
    {
        TWeakObjectPtr<AVMState> World;
        EStep Step=Setup;
        double Deadline=0;
        int HostDamage=0,GuestDamage=0,HostEffects=0,GuestEffects=0;
    };
    static FCheck T;
    if(T.World.Get()!=&S){T=FCheck();T.World=&S;}
    if(T.Step==Done){VMEvade::NetCheck(S,Captain,Guest);return;}
    if(T.Step==Failed) return;
    constexpr int Tree=VMBuild::Class;
    constexpr int Complete=(1<<0)|(1<<1)|(1<<3)|(1<<7)|(1<<8)|(1<<11)|(1<<14)|(1<<15)|(1<<18);
    constexpr int Base=Tree*32+VMBuild::FirstMastery;
    constexpr int HostLife=30,Damage=300,ShieldAmount=27;
    const bool Host=S.HasAuthority();
    const TCHAR* Peer=Host?TEXT("host"):TEXT("guest");
    auto& R=S.Run;
    auto& C=Captain.Kit;
    auto& G=Guest.Kit;
    auto Match=[](const FVMKit& K,int Path,int Rank,int Balance)
    {
        return K.Insights==Balance && VMBuild::Mastery(K,Tree)==Path &&
            VMBuild::Rank(K,Tree)==Rank && K.Growth.IsValidIndex(Tree) &&
            (K.Growth[Tree]&Complete)==Complete;
    };
    auto Fail=[&](const TCHAR* Why)
    {
        UE_LOG(LogTemp,Error,TEXT("VM MASTERY FAIL %s %s step=%d room=%d stage=%d choices=%d/%d ranks=%d/%d insight=%d/%d hp=%.1f/%.1f effects=%d/%d flash=%.2f"),
            Peer,Why,int(T.Step),R.Serial,R.Stage,VMBuild::Mastery(C,Tree),VMBuild::Mastery(G,Tree),
            VMBuild::Rank(C,Tree),VMBuild::Rank(G,Tree),C.Insights,G.Insights,C.HP,G.HP,
            C.Output.Effects-T.HostEffects,G.Output.Effects-T.GuestEffects,Guest.MasteryFlash);
        T.Step=Failed;
    };
    if(R.Leg!=5) return Fail(TEXT("unexpected room"));
    const double Now=S.GetWorld()->GetTimeSeconds();
    if(T.Deadline==0) T.Deadline=Now+8.;
    if(Now>T.Deadline) return Fail(TEXT("missing replicated step"));

    if(T.Step==Setup)
    {
        // Keep the Carapace damage intact until both peers have checked it.
        if(!Host) Guest.Stance(true,false);
        else
        {
            if(!Guest.Sprinting) return;
            R.Stage=VM::Gate;
            S.Pending=R.Remaining=0;
            S.Foes.Reset();
            for(auto* Pilot:{&Captain,&Guest})
            {
                auto& K=Pilot->Kit;
                K.Path=0; K.Rank=3; K.Evolution=1;
                K.Surges=0;
                K.Growth.Init(0,Tree+1);
                K.Growth[Tree]=Complete;
                K.Insights=17;
                K.Money=100;
                K.ClearBarrier(); K.HP=Pilot==&Captain?HostLife:K.MaxHP();
                K.Damage=1;
                Pilot->Buff=0;
                Pilot->LastMastery.Reset();
                Pilot->ForceNetUpdate();
            }
            S.ForceNetUpdate();
        }
        T.Step=Gate;
        return;
    }
    if(T.Step==Gate)
    {
        if(R.Stage!=VM::Gate || C.HP!=HostLife || G.HP!=G.MaxHP() ||
            !Match(C,0,0,17) || !Match(G,0,0,17)) return;
        if(!Host) Guest.Act(91,Base+2,FVector::ForwardVector);
        T.Step=First;
        return;
    }
    if(T.Step==First)
    {
        if(!Match(G,3,1,10)) return;
        if(!Match(C,0,0,17)) return Fail(TEXT("first purchase leaked"));
        UE_LOG(LogTemp,Display,TEXT("VM MASTERY FIRST %s room=%d guest=3 rank=1 insight=10"),Peer,R.Serial);
        if(!Host)
        {
            Guest.Act(91,Base+2,FVector::ForwardVector); // Duplicate first click.
            Guest.Act(91,Base+3,FVector::ForwardVector); // Upgrade on a different path.
            Guest.Stance(false,false);
        }
        T.Step=Stale;
        return;
    }
    if(T.Step==Stale)
    {
        if(Host)
        {
            if(Guest.Sprinting) return;
            if(!Match(G,3,1,10)) return Fail(TEXT("stale purchase or wrong branch accepted"));
            Captain.Act(91,Base,FVector::ForwardVector);
        }
        if(!Match(C,1,1,10)) return;
        if(!Match(G,3,1,10)) return Fail(TEXT("wrong guest rank"));
        if(!Host) Guest.Act(91,Base+5,FVector::ForwardVector);
        T.Step=Upgrade;
        return;
    }
    if(T.Step==Upgrade)
    {
        if(!Match(G,3,2,0) || (Host && !Guest.Sprinting)) return;
        if(!Match(C,1,1,10) || R.Stage!=VM::Gate || G.Money!=100 || C.Money!=100)
            return Fail(TEXT("purchase balance"));
        UE_LOG(LogTemp,Display,TEXT("VM MASTERY GATE %s room=%d choices=1/3 ranks=1/2 insight=10/0 stale=blocked"),Peer,R.Serial);
        T.HostDamage=C.DamageDone; T.GuestDamage=G.DamageDone;
        T.HostEffects=C.Output.Effects; T.GuestEffects=G.Output.Effects;
        if(!Host) Guest.Stance(true,false);
        else
        {
            R.Stage=VM::Fight;
            R.Countdown=0;
            R.WaveBand=3;
            R.Remaining=3;
            const FVector Here=Guest.GetActorLocation();
            const FVector Dir=Guest.GetControlRotation().Vector().GetSafeNormal2D();
            for(int I=0;I<3;++I)
            {
                auto& F=S.Foes.AddDefaulted_GetRef();
                F.Pos=Here+Dir*(420+140*I)-FVector(0,0,42);
                F.Arrival=1;
                F.HP=F.MaxHP=1000;
                F.Freeze=60;
            }
            S.ForceNetUpdate();
        }
        T.Step=Fight;
        return;
    }
    if(T.Step==RefundDash)
    {
        // Simulate the owner's predicted cooldown. Both server changes
        // happen in one frame, leaving DashCooldown at its pre-dash value.
        if(Host)
        {
            if(!Guest.Sprinting) return;
            G.Surges=G.SurgeBank=1<<VMSurge::Wake;
            G.Growth[VMSurge::Wake]=Complete|(2<<21);
            Guest.DashCooldown=2;
            VMMastery::Trigger(Guest,VMSurge::Wake,Guest.GetActorLocation());
        }
        else if(Guest.MasteryLast!=2) return;
        if(Guest.DashCooldown!=0 || (Host && Guest.MasteryFlash>0)) return Fail(TEXT("predicted dash not refunded"));
        UE_LOG(LogTemp,Display,TEXT("VM MASTERY DASH %s room=%d refunded=1"),Peer,R.Serial);
        T.Step=Done;
        return;
    }
    if(!Match(C,1,1,10) || !Match(G,3,2,0) || G.Money!=100)
        return Fail(TEXT("mastery changed in fight"));
    if(T.Step==Fight)
    {
        if(R.Stage!=VM::Fight || S.Foes.Num()!=3 || S.Foes[0].HP!=1000) return;
        if(!Host)
        {
            Guest.Act(91,32*Tree+VMBuild::Refund,FVector::ForwardVector);
            Guest.Stance(false,false);
        }
        else
        {
            if(Guest.Sprinting) return;
            Trigger(Guest,Tree,Guest.GetActorLocation());
            Trigger(Guest,Tree,Guest.GetActorLocation()); // Same tree still cooling down.
            S.ForceNetUpdate();
        }
        T.Step=Receipt;
    }
    if(C.DamageDone!=T.HostDamage || C.Output.Effects!=T.HostEffects || Captain.MasteryFlash>0 ||
       (Host && Guest.MasteryFlash>0)) return Fail(TEXT("host credit or private feedback leaked"));
    // Each pilot, the targets and the cosmetic multicast arrive independently.
    if(S.Foes.Num()!=3) return Fail(TEXT("lost target"));
    if(G.Output.Effects==T.GuestEffects || !C.Barrier || (!Host && Guest.MasteryFlash<=0)) return;
    for(const auto& F:S.Foes)
    {
        if(F.HP==1000) return;
        if(F.HP!=900) return Fail(TEXT("drain amount"));
    }
    if((!Host && Guest.MasteryLast!=3) || G.Output.Effects-T.GuestEffects!=Damage ||
        G.DamageDone-T.GuestDamage!=Damage || !G.Output.Valid(G.DamageDone) ||
        C.HP!=HostLife || C.Barrier!=ShieldAmount || G.Barrier!=0 || G.HP!=G.MaxHP()) return Fail(TEXT("drain credit or ally shield"));
    UE_LOG(LogTemp,Display,TEXT("VM MASTERY PASS %s room=%d combat=blocked effects=0/%d shield=%d/0 hp=%d local=%d"),
        Peer,R.Serial,Damage,ShieldAmount,int(C.HP),int(Guest.MasteryFlash>0));
    if(!Host)
    {
        Guest.DashCooldown=2;
        Guest.Stance(true,false);
    }
    T.Step=RefundDash;
}
#endif
