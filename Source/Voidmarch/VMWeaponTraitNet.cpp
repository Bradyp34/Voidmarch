#include "VMWeaponTrait.h"
#if !UE_BUILD_SHIPPING
#include "VMGame.h"
#include "VMConversion.h"

void VMCoreNetCheck(AVMState&,AVMPilot&,AVMPilot&);

// Continue after the guest's shield receipt. The captain holds one hit on the
// same gun while the guest fires six times and swaps through the normal RPC.
void VMWeaponTrait::NetCheck(AVMState& S,AVMPilot& Captain,AVMPilot& Guest)
{
    enum EPhase { Setup,CaptainShot,Volley,AwaitSwap,CoreCheck,Done };
    struct FCheck
    {
        TWeakObjectPtr<AVMState> World;
        EPhase Phase=Setup;
        int32 Round=0;
        double Deadline=0;
    };
    static FCheck T;
    if(T.World.Get()!=&S){T=FCheck();T.World=&S;}
    if(T.Phase==Done) return;
    if(T.Phase==CoreCheck)
    {
        ::VMCoreNetCheck(S,Captain,Guest);
        return;
    }
    const bool Host=S.HasAuthority();
    const TCHAR* Peer=Host?TEXT("host"):TEXT("guest");
    auto Fail=[&](const TCHAR* Why)
    {
        UE_LOG(LogTemp,Error,TEXT("VM TRAIT FAIL %s %s phase=%d round=%d charge=%d/%d pulses=%d/%d"),Peer,Why,
            int(T.Phase),T.Round,Captain.TraitProgress.Hits,Guest.TraitProgress.Hits,Captain.TraitPulses,Guest.TraitPulses);
        T.Phase=Done;
    };
    if(T.Phase!=Setup && S.GetWorld()->GetTimeSeconds()>T.Deadline) return Fail(TEXT("missing replicated step"));
    if(S.Run.Stage!=VM::Fight || S.Run.Leg!=5) return Fail(TEXT("wrong encounter"));
    if(!Host && Captain.TraitProgress.Hits) return Fail(TEXT("captain charge leaked"));
    if(Captain.TraitPulses || Guest.TraitPulses>1) return Fail(TEXT("wrong owner or duplicate burst"));
    constexpr float Health=5000.f;
    if(T.Phase==Setup)
    {
        if(Host)
        {
            // Use two frozen targets. The offset target can only be hit by
            // the fifth shot's burst, never by the single scoped ray.
            S.Foes.SetNum(3);
            S.Run.Remaining=2;
            for(int I:{1,2})
            {
                auto& F=S.Foes[I];
                F=FVMFoe();
                F.Pos=S.Level.Start+FVector(820,I==1?0:160,0);
                F.Arrival=1;
                F.Freeze=60;
                F.HP=F.MaxHP=Health;
            }
            FRandomStream Roll(71081);
            for(auto* Pilot:{&Captain,&Guest})
            {
                VMConversion::Reset(*Pilot);
                auto& K=Pilot->Kit;
                K.Gun=K.Conversion=K.Surges=K.Echoes=K.Relics=K.Rank=0;
                K.Path=INDEX_NONE;
                K.Tier=1;
                K.Mod=2;
                K.GunRoll=FVMRoll::Make(Roll,VMGear::Firearm,0,1);
                K.Ammo=K.MaxAmmo();
                Pilot->Scoped=false;
                Pilot->Buff=Pilot->FireTimer=0;
                Reset(*Pilot);
                Pilot->ForceNetUpdate();
            }
            S.Drops.Reset();
            FVMDrop Spare;
            Spare.Gun=1;
            Spare.Mod=2;
            Spare.Tier=1;
            Spare.Roll=FVMRoll::Make(Roll,VMGear::Firearm,Spare.Gun,1);
            Spare.Ammo=5;
            S.AddDrop(Spare,Guest.GetActorLocation()+FVector(70,0,0));
            S.WeaponPulse(&Guest,S.Run.Serial-1,0,S.Foes[1].Pos,S.Foes[2].Pos);
            S.ForceNetUpdate();
        }
        T.Deadline=S.GetWorld()->GetTimeSeconds()+7.;
        T.Phase=CaptainShot;
        return;
    }
    if(S.Foes.Num()!=3 || S.Foes[2].MaxHP!=Health) return;
    const auto Aim=[&](const AVMPilot& P)
    {
        return (S.Foes[1].Pos+FVector(0,0,42)-P.Origin()).GetSafeNormal();
    };
    if(T.Phase==CaptainShot)
    {
        if(Host)
        {
            Captain.Stance(false,true);
            Captain.Act(0,0,Aim(Captain));
            Captain.Stance(false,false);
            Captain.ForceNetUpdate();
            if(Hits(Captain)!=1 || Hits(Guest)) return Fail(TEXT("captain opening hit"));
        }
        // The enemy array and both kits can arrive in different packets.
        if(Captain.Kit.GunRoll.Level!=1 || Captain.Kit.Ammo!=Captain.Kit.MaxAmmo()-1 ||
            Guest.Kit.GunRoll.Level!=1 || Guest.Kit.Ammo!=Guest.Kit.MaxAmmo() || S.Drops.Num()!=1) return;
        T.Phase=Volley;
    }
    if(Host && Hits(Captain)!=1) return Fail(TEXT("captain charge changed"));
    if(T.Phase==Volley)
    {
        const int32 Fired=Guest.Kit.MaxAmmo()-Guest.Kit.Ammo;
        if(Fired!=T.Round) return;
        if(!Enabled(Guest) || Hits(Guest)!=Fired%5) return Fail(TEXT("wrong per-shot charge"));
        if(Fired<5)
        {
            if(Guest.TraitPulses || S.Foes[2].HP!=Health) return Fail(TEXT("premature burst"));
        }
        else
        {
            // The multicast is independent of both replicated properties.
            if(!Guest.TraitPulses || S.Foes[2].HP==Health) return;
            if(S.Foes[2].HP!=Health-65.f) return Fail(TEXT("unexpected splash damage"));
        }
        // A replicated ADS flag allows the guest to send the next real shot
        // only when the host's fire timer is ready. No wall-clock sleeps.
        if(Host)
        {
            if(Guest.FireTimer>0) return;
            Guest.Stance(false,true);
            Guest.ForceNetUpdate();
            S.ForceNetUpdate();
        }
        else if(!Guest.Scoped) return;
        if(Fired==4)
            UE_LOG(LogTemp,Display,TEXT("VM TRAIT ARM %s room=%d guest=4 captain=%d"),Peer,S.Run.Serial,Captain.TraitProgress.Hits);
        if(!Host)
        {
            if(Fired==6 && (S.Drops.Num()!=1 || S.Drops[0].Gun!=1)) return Fail(TEXT("missing swap weapon"));
            if(Fired==6) Guest.Act(9,S.Drops[0].ID,FVector::ForwardVector);
            else Guest.Act(0,0,Aim(Guest));
            Guest.Stance(false,false);
        }
        if(Fired==6) T.Phase=AwaitSwap;
        else ++T.Round;
        return;
    }
    if(Guest.Kit.Gun!=1) return;
    if(Hits(Guest) || Guest.TraitProgress.Hits || Guest.TraitPulses!=1) return Fail(TEXT("swap carried charge"));
    UE_LOG(LogTemp,Display,TEXT("VM TRAIT PASS %s room=%d shots=6 pulses=0/1 splash=%d swap=0 private=1"),
        Peer,S.Run.Serial,FMath::RoundToInt(Health-S.Foes[2].HP));
    T.Phase=CoreCheck;
}
#endif
