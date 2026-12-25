#include "VMRupture.h"
#if !UE_BUILD_SHIPPING
#include "VMGame.h"
#include "VMAwaken.h"
#include "VMFamily.h"

// Continue the two-process blade replay. The encounter ticks before this
// observer, so a replicated countdown can already have advanced. Compare
// the locked field and the guest's actual melee damage on both peers.
void VMRupture::NetCheck(AVMState& S,AVMPilot& Captain,AVMPilot& Guest)
{
    enum EStep {Setup,Ready,Channel,Result,Done,Failed};
    struct FCheck
    {
        TWeakObjectPtr<AVMState> World;
        EStep Step=Setup;
        double Deadline=0;
        int32 HostMelee=0,GuestMelee=0;
    };
    static FCheck T;
    if(T.World.Get()!=&S){T=FCheck();T.World=&S;}
    if(T.Step==Done){VMAwaken::NetCheck(S,Captain,Guest);return;}
    if(T.Step==Failed) return;
    const bool Host=S.HasAuthority();
    const TCHAR* Peer=Host?TEXT("host"):TEXT("guest");
    constexpr float Health=6000.f;
    auto Fail=[&](const TCHAR* Why)
    {
        UE_LOG(LogTemp,Error,TEXT("VM RUPTURE FAIL %s %s step=%d room=%d foes=%d hostDelta=%d guestDelta=%d"),
            Peer,Why,int(T.Step),S.Run.Serial,S.Foes.Num(),
            Captain.Kit.Output.Melee-T.HostMelee,Guest.Kit.Output.Melee-T.GuestMelee);
        if(!S.Foes.IsEmpty())
        {
            const auto& Boss=S.Foes[0];
            UE_LOG(LogTemp,Display,TEXT("VM RUPTURE STATE %s boss=%d phase=%d cast=%.4f/%.4f resolve=%d/%d stagger=%.4f hp=%.4f loss=%d zones=%d"),
                Peer,int(Boss.Boss),int(Boss.RupturePhase),Boss.RuptureTime,Boss.RuptureWindow,
                int(Boss.Resolve),int(Boss.MaxResolve),Boss.BrokenTime,Boss.HP,
                FMath::RoundToInt(Health-Boss.HP),Field(S,Boss).Num());
        }
        T.Step=Failed;
    };
    if(S.Run.Stage!=VM::Fight || S.Run.Leg!=5 || (T.Step==Setup && S.Foes.Num()!=2))
        return Fail(TEXT("wrong encounter"));
    const double Now=S.GetWorld()->GetTimeSeconds();
    if(T.Step!=Setup && Now>T.Deadline) return Fail(TEXT("missing replicated step"));
    if(T.Step==Setup)
    {
        T.Deadline=Now+6.;
        // Acknowledge receipt of the blade result before replacing its target.
        if(!Host) Guest.Stance(true,false);
        T.Step=Ready;
    }
    if(T.Step==Ready)
    {
        if(Host)
        {
            if(!Guest.Sprinting || Guest.Swing>0) return;
            const FVector Dir=Guest.GetControlRotation().Vector().GetSafeNormal2D();
            if(Dir.IsNearlyZero()) return Fail(TEXT("invalid aim"));
            // Snap once on the server. Quantization must not give a peer a
            // slightly different line or move a circle across a cover edge.
            const auto Feet=[&](FVector P)
            {
                P.Z=S.Level.Floor(P);
                return P.GridSnap(1.);
            };
            // Retire both blade targets. The spear sweep can only hit this
            // boss, so every point of new melee credit must match its loss.
            S.Pending=0;
            S.Run.Remaining=1;
            S.Foes.Reset();
            auto& F=S.Foes.AddDefaulted_GetRef();
            F.Boss=true;
            F.Family=VMFamily::At(S.Run.Destination());
            const auto* Clan=VMFamily::Find(F.Family);
            if(!Clan) return Fail(TEXT("invalid family"));
            F.Type=Clan->Leaders[0].Body;
            F.Pos=Feet(Guest.GetActorLocation()+Dir*215);
            F.Arrival=1;
            F.HP=Health;
            F.MaxHP=10000;
            F.RuptureSource=F.Pos;
            F.RuptureTarget=Feet(Guest.GetActorLocation());
            F.LastRupture=F.RupturePhase=1;
            F.RuptureTime=F.RuptureWindow=3.f;
            F.Resolve=1;
            F.MaxResolve=4;
            S.ForceNetUpdate();
        }
        T.Step=Channel;
    }
    if(T.Step==Channel && !Host && S.Foes.Num()==2) return;
    if(S.Foes.Num()!=1) return Fail(TEXT("expected an isolated boss"));
    auto& F=S.Foes[0];
    if(T.Step==Channel)
    {
        if(!F.Boss || !F.RupturePhase) return;
        if(F.HP!=Health || F.Phase()!=1 || F.RupturePhase!=1 || F.RuptureTime<=0 || F.RuptureTime>3.f ||
           F.RuptureWindow!=3.f || F.Resolve!=1 || F.MaxResolve!=4 || F.BrokenTime>0 ||
           F.Family!=VMFamily::At(S.Run.Destination()) || Second(S,F) || F.RuptureSource!=F.Pos)
            return Fail(TEXT("wrong locked attack"));
        const auto Pattern=Field(S,F);
        if(Pattern.IsEmpty() || Pattern[0].Delay!=0 ||
            FVector::DistSquared2D(Pattern[0].At,F.RuptureTarget)>1)
            return Fail(TEXT("missing threatened center"));
        FString Signature;
        for(const auto& Z:Pattern)
            Signature+=FString::Printf(TEXT("%d,%d,%d,%d,%d|"),FMath::RoundToInt(Z.At.X*10),
                FMath::RoundToInt(Z.At.Y*10),FMath::RoundToInt(Z.At.Z*10),
                FMath::RoundToInt(Z.Radius),FMath::RoundToInt(Z.Delay*100));
        UE_LOG(LogTemp,Display,TEXT("VM RUPTURE LIVE %s room=%d phase=1 resolve=1/4 zones=%d field=%s"),
            Peer,S.Run.Serial,Pattern.Num(),*Signature);
        T.HostMelee=Captain.Kit.Output.Melee;
        T.GuestMelee=Guest.Kit.Output.Melee;
        if(!Host)
        {
            Guest.Stance(false,false);
            Guest.Act(2,0,(F.Pos-Guest.GetActorLocation()).GetSafeNormal2D());
        }
        T.Step=Result;
        return;
    }
    // Foe and pilot data replicate on different actor channels.
    const int Damage=Guest.Kit.Output.Melee-T.GuestMelee;
    if(Host && Damage>0) Guest.ForceNetUpdate();
    if(!Damage || F.BrokenTime<=0) return;
    // A guest RPC can run before the host simulates this frame (capped at
    // 75 ms). Replication of the two actor channels can take longer still.
    if(!F.Boss || F.RuptureTime!=0 || F.RupturePhase || F.Resolve || F.BrokenTime>Stagger ||
       (Host && F.BrokenTime<Stagger-.075f) || !Field(S,F).IsEmpty())
        return Fail(TEXT("incorrect broken state"));
    if(F.HP<=0 || Damage<=0 || Damage!=FMath::RoundToInt(Health-F.HP) || Captain.Kit.Output.Melee!=T.HostMelee)
        return Fail(TEXT("incorrect melee attribution"));
    UE_LOG(LogTemp,Display,TEXT("VM RUPTURE PASS %s room=%d breaker=guest phase=0 resolve=0 damage=%d stagger=%.4f"),
        Peer,S.Run.Serial,Damage,F.BrokenTime);
    T.Step=Done;
}
#endif
