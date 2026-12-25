#include "VMEvadeNet.h"
#if !UE_BUILD_SHIPPING
#include "VMEvade.h"
#include "VMLink.h"
#include "VMGame.h"
#include "VMMove.h"
#include "Engine/World.h"

// Both peers must have observed Flash step in the previous exercise. The
// guest then requests an ordinary dash. Only the host stages the impacts.
void VMEvade::NetCheck(AVMState& S,AVMPilot& Captain,AVMPilot& Guest)
{
    enum EStep {Setup,Ready,Travel,Impact,Receipt,Links,Done};
    struct FCheck
    {
        TWeakObjectPtr<AVMState> World;
        EStep Step=Setup;
        double Deadline=0;
        int HostDamage=0,HostEffects=0;
    };
    static FCheck T;
    if(T.World.Get()!=&S){T=FCheck();T.World=&S;}
    if(T.Step==Links){VMLink::NetCheck(S,Captain,Guest);return;}
    if(T.Step==Done) return;
    const bool Host=S.HasAuthority();
    const TCHAR* Peer=Host?TEXT("host"):TEXT("guest");
    auto& C=Captain.Kit;
    auto& G=Guest.Kit;
    const auto& R=S.Run;
    constexpr int Bastion=13;
    auto Fail=[&](const TCHAR* Why)
    {
        UE_LOG(LogTemp,Error,TEXT("VM EVADE FAIL %s %s step=%d op=%d hp=%.1f dash=%.3f room=%d window=%d travel=%.1f dealt=%d flash=%.2f"),
            Peer,Why,int(T.Step),G.Op,G.HP,Guest.DashCooldown,R.Serial,Guest.Evade.Room,
            FVector::Dist2D(Guest.GetActorLocation(),Guest.Evade.Start),G.DamageDone,Guest.EvadeFlash);
        T.Step=Done;
    };
    const double Now=S.GetWorld()->GetTimeSeconds();
    if(!T.Deadline) T.Deadline=Now+6.;
    if(Now>T.Deadline) return Fail(TEXT("missing replicated step"));
    if(R.Stage!=VM::Fight || R.Leg!=5 || !R.WaveBand) return Fail(TEXT("wrong encounter"));
    if(T.Step==Setup)
    {
        T.HostDamage=C.DamageDone;
        T.HostEffects=C.Output.Effects;
        if(!Host)
        {
            Guest.Menu(VM::None);
            Guest.Stance(false,false);
        }
        T.Step=Ready;
        return;
    }
    if(T.Step==Ready)
    {
        if(Host)
        {
            if(Guest.Sprinting) return;
            // Isolate the counter from all earlier dash bonuses and relics.
            G=FVMKit();
            G.Op=Bastion;
            G.HP=100;
            Guest.Guard=Guest.Buff=0;
            Captain.Guard=5;
            Guest.ResetDash();
            S.Pending=0;
            S.Run.Remaining=2;
            S.Foes.Reset();
            for(int I=0;I<2;++I)
            {
                auto& F=S.Foes.AddDefaulted_GetRef();
                F.Pos=Guest.GetActorLocation()-FVector(0,0,42);
                F.Arrival=1;
                F.HP=F.MaxHP=1000;
                F.Freeze=30;
            }
            Guest.ForceNetUpdate();
            S.ForceNetUpdate();
            T.Step=Travel;
        }
        else
        {
            if(G.Op!=Bastion || G.HP!=100 || G.DamageDone || S.Foes.Num()!=2 || !Guest.CanDash()) return;
            if(!Guest.TryDash(1,0)) return Fail(TEXT("guest dash request"));
            UE_LOG(LogTemp,Display,TEXT("VM EVADE REQUEST guest room=%d"),R.Serial);
            T.Step=Receipt;
        }
        return;
    }
    if(S.Foes.Num()!=2 || G.Op!=Bastion || G.HP!=100) return Fail(TEXT("guest hit or target lost"));
    if(T.Step==Travel)
    {
        if(!Armed(Guest)) return;
        const auto& E=Guest.Evade;
        const double Distance=FVector::Dist2D(E.Start,Guest.GetActorLocation());
        if(Distance<155) return;
        // Both bites cover the previous capsule. Resolve through the real
        // enemy tick, including range, line of sight and height checks.
        for(auto& F:S.Foes)
        {
            F.Pos=E.Feet;
            F.Source=F.Pos;
            F.Target=E.Feet;
            F.Freeze=0;
            F.Pattern=VMNav::Bite;
            F.Attack=.75f;
        }
        UE_LOG(LogTemp,Display,TEXT("VM EVADE TRAVEL host room=%d distance=%.1f"),R.Serial,Distance);
        T.Step=Impact;
        return;
    }
    if(T.Step==Impact)
    {
        for(auto& F:S.Foes)
        {
            if(!(F.Spent&1)) return Fail(TEXT("bite did not resolve"));
            F.Freeze=30;
        }
        if(Guest.Evade.Room!=INDEX_NONE) return Fail(TEXT("dash window not consumed"));
        S.ForceNetUpdate();
        T.Step=Receipt;
    }
    if(C.DamageDone!=T.HostDamage || C.Output.Effects!=T.HostEffects || Captain.EvadeFlash>0 ||
       (Host && Guest.EvadeFlash>0)) return Fail(TEXT("private result leaked"));
    // Host and guest kits, targets and the owner receipt arrive separately.
    if(!Host && (!G.DamageDone || !Guest.EvadeFlash || S.Foes[0].HP+S.Foes[1].HP==2000)) return;
    if(G.DamageDone!=100 || G.Output.Effects!=100 || !G.Output.Valid(G.DamageDone) ||
       S.Foes[0].HP+S.Foes[1].HP!=1900 || (!Host && Guest.EvadeId!=Bastion))
        return Fail(TEXT("expected a single guest counter"));
    UE_LOG(LogTemp,Display,TEXT("VM EVADE PASS %s room=%d bites=2 damage=0/100 hp=100 local=%d"),
        Peer,R.Serial,int(Guest.EvadeFlash>0));
    T.Step=Links;
}
#endif
