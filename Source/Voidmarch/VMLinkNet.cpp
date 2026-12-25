#include "VMLink.h"
#if !UE_BUILD_SHIPPING
#include "VMGame.h"
#include "VMConversion.h"
#include "VMWeaponTrait.h"
#include "Engine/World.h"

// The guest acknowledges the preceding evade with ADS. The host then arms
// both players on the same weapon. Only the guest sends a live fire request.
void VMLink::NetCheck(AVMState& S,AVMPilot& Captain,AVMPilot& Guest)
{
    enum EStep {Setup,Charge,Aim,Receipt,Done};
    struct FCheck
    {
        TWeakObjectPtr<AVMState> World;
        EStep Step=Setup;
        double Deadline=0;
        int32 HostBursts=0,GuestBursts=0;
    };
    static FCheck T;
    if(T.World.Get()!=&S){T=FCheck();T.World=&S;}
    if(T.Step==Done) return;
    const bool Host=S.HasAuthority();
    const TCHAR* Peer=Host?TEXT("host"):TEXT("guest");
    const auto& R=S.Run;
    auto& C=Captain.Kit;
    auto& G=Guest.Kit;
    constexpr float Life=3000.f;
    const FVector Height(0,0,42);
    auto Fail=[&](const TCHAR* Why)
    {
        UE_LOG(LogTemp,Error,TEXT("VM LINK FAIL %s %s step=%d room=%d charge=%d/%d shots=%d effects=%d rest=%.2f bursts=%d/%d"),
            Peer,Why,int(T.Step),R.Serial,Captain.LinkCharge.Slot,Guest.LinkCharge.Slot,G.Shots,G.Output.Effects,
            Rest(Guest),Captain.LinkBursts-T.HostBursts,Guest.LinkBursts-T.GuestBursts);
        T.Step=Done;
    };
    if(R.Stage!=VM::Fight || R.Leg!=5 || !R.WaveBand || R.Countdown>0) return Fail(TEXT("wrong encounter"));
    const double Now=S.GetWorld()->GetTimeSeconds();
    if(!T.Deadline)
    {
        T.Deadline=Now+6.;
        T.HostBursts=Captain.LinkBursts;
        T.GuestBursts=Guest.LinkBursts;
    }
    if(Now>T.Deadline) return Fail(TEXT("missing replicated step"));
    if(T.Step==Setup)
    {
        if(!Host) Guest.Stance(false,true);
        else
        {
            if(!Guest.Scoped || Guest.GetVelocity().Size2D()>120.) return;
            const auto Forward=Guest.GetControlRotation().Vector();
            const auto Side=Guest.GetControlRotation().Quaternion().GetAxisY();
            const FVector Here=Guest.Origin();
            // The exact endpoint of a dash can vary with frame timing.
            // Find two visible targets, keeping the second clear of the sight.
            FVector Center=Here,Other=Here;
            for(double Distance:{350.,260.,180.,120.})
            {
                Center=Here+Forward*Distance;
                if(!S.Clear(Here,Center)) continue;
                Other=Center+Side*(S.Clear(Center,Center+Side*150.)?150.:-150.);
                if(S.Clear(Center,Other)) break;
                Other=Here;
            }
            if(Other.Equals(Here)) return Fail(TEXT("blocked test lane"));
            S.Pending=0;
            S.Run.Remaining=2;
            S.Foes.Reset();
            for(const FVector& At:{Center,Other})
            {
                auto& F=S.Foes.AddDefaulted_GetRef();
                F.Pos=At-Height;
                F.Arrival=1;
                F.HP=F.MaxHP=Life;
                F.Freeze=60;
            }
            for(auto* Pilot:{&Captain,&Guest})
            {
                Pilot->Kit=FVMKit();
                Equip(Pilot->Kit,VM::Kinetic);
                VMConversion::Reset(*Pilot);
                VMWeaponTrait::Reset(*Pilot);
                Pilot->Buff=Pilot->FireTimer=Pilot->Reload=Pilot->Swing=0;
                Pilot->LinkCharge={};
                Pilot->ForceNetUpdate();
            }
            // The initial observer tracer replay owns shot 1 of this room.
            G.Shots=1;
            S.LinkImpact(&Guest,R.Serial-1,VM::Kinetic,Center,Center);
            S.ForceNetUpdate();
        }
        T.Step=Host?Charge:Aim;
        return;
    }
    if(T.Step==Charge)
    {
        // Refresh the two live collision models before giving the guest a
        // replicated signal to shoot, even on a zero-latency loopback.
        Arm(Captain,1);
        Arm(Guest,1);
        T.Step=Aim;
    }
    if(!Host && Captain.LinkCharge.Room!=INDEX_NONE) return Fail(TEXT("host charge leaked to guest"));
    if(Captain.LinkBursts!=T.HostBursts || Guest.LinkBursts>T.GuestBursts+1) return Fail(TEXT("wrong owner or duplicate burst"));
    if(T.Step==Aim)
    {
        if(S.Foes.Num()!=2 || S.Foes[0].MaxHP!=Life || S.Foes[1].MaxHP!=Life ||
            C.Op || G.Op || C.GunRoll.Level!=1 || G.GunRoll.Level!=1 || !Guest.Scoped ||
            G.Shots!=1 || !Charged(Guest)) return;
        if(Guest.LinkCharge.Slot!=1 || Charged(Captain)!=Host || C.DamageDone || G.DamageDone ||
            Guest.LinkBursts!=T.GuestBursts) return Fail(TEXT("arming or stale impact"));
        UE_LOG(LogTemp,Display,TEXT("VM LINK ARM %s room=%d guest=1 captain=%d"),Peer,R.Serial,int(Charged(Captain)));
        if(!Host)
        {
            Guest.Act(0,0,(S.Foes[0].Pos+Height-Guest.Origin()).GetSafeNormal());
            Guest.Stance(false,false);
        }
        T.Step=Receipt;
        return;
    }
    if(S.Foes.Num()!=2 || Charged(Captain)!=Host || C.DamageDone) return Fail(TEXT("host charge or credit changed"));
    if(G.Shots<2 || Guest.Scoped) return;
    if(Host)
    {
        // Try an immediate second charge and hit with a different matching slot.
        Arm(Guest,2);
        Hit(Guest,0);
        S.ForceNetUpdate();
    }
    // The two kits, enemies and cosmetic multicast arrive independently.
    if(!Host && (Guest.LinkBursts==T.GuestBursts || S.Foes[1].HP==Life || Rest(Guest)<=0)) return;
    const auto& Out=G.Output;
    const float Splash=90.f*G.Strength();
    const float Bonus=220.f*G.Strength()+Splash;
    if(G.Shots!=2 || G.Ammo!=G.MaxAmmo()-1 || Charged(Guest) || Rest(Guest)<=0 || Rest(Guest)>Cooldown ||
        Guest.LinkBursts!=T.GuestBursts+1 || Out.Gun<=0 || !Out.Valid(G.DamageDone) ||
        FMath::Abs(Out.Effects-Bonus)>1.f || G.DamageDone!=Out.Gun+Out.Effects ||
        !FMath::IsNearlyEqual(Life-S.Foes[1].HP,Splash,.01f) ||
        FMath::Abs(Life-S.Foes[0].HP-220.f*G.Strength()-Out.Gun)>.51f)
        return Fail(TEXT("shot credit, cooldown or multiplicity"));
    UE_LOG(LogTemp,Display,TEXT("VM LINK PASS %s room=%d shots=1 bursts=0/1 effects=0/%d splash=%d cooling=1"),
        Peer,R.Serial,Out.Effects,FMath::RoundToInt(Splash));
    T.Step=Done;
}
#endif
