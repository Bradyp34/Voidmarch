#include "VMCrown.h"
#if !UE_BUILD_SHIPPING
#include "VMGame.h"
#include "VMHit.h"
#include "VMWeaponTrait.h"
#include "VMRouteMap.h"
#include "Sound/SoundWave.h"

bool VMCrown::Test(AVMPilot& P)
{
    if(!P.State || !P.State->Test || P.GetNetMode()!=NM_Standalone) return false;
    auto& S=*P.State;
    TGuardValue<FVMRun> Run(S.Run,FVMRun());
    TGuardValue<TArray<FVMFoe>> Enemies(S.Foes,{});
    auto& R=S.Run;
    if(S.CrownSounds.Num()!=3) return false;
    for(const auto& Cue:S.CrownSounds) if(!Cue || Cue->GetDuration()<.4f) return false;
    int Hunts=0;
    for(int V=0;V<=FVMRun::CurrentVisit;++V)
    for(int Seed=100000; Seed<100256; ++Seed)
    {
        R.Seed=Seed;
        R.VisitVersion=V;
        int Masks[2]={};
        for(int World=0;World<6;++World)
        {
            R.World=World;
            const int Cycle=R.ShortVisit()?6:3;
            if(!(World%Cycle)) Masks[0]=Masks[1]=0;
            int Seen=0;
            for(int Gate:{4,8})
            {
                R.Leg=Gate;
                R.ChoiceBits=0;
                R.Stage=VM::Gate;
                if(Gate>=R.RoomCount())
                {
                    if(Offer(R,Gate+1,1)!=INDEX_NONE) return false;
                    continue;
                }
                {
                    for(int Route=0;Route<3;++Route)
                    {
                        const auto Forecast=VMRouteMap::Next(R,Route);
                        const int Id=Offer(Forecast,Forecast.Leg,Forecast.Route);
                        if(V<5 || Route==0){if(Id!=INDEX_NONE) return false; continue;}
                        if(Id<0 || Id>=Count || (Seen&(1<<Id)) || R.ChoiceBits) return false;
                        Seen|=1<<Id;
                        Masks[Route-1]|=1<<Id;
                        ++Hunts;
                        TGuardValue<FVMRun> Room(R,Forecast);
                        S.Foes.Reset();
                        if(Active(S)!=INDEX_NONE) return false;
                        for(int I=0;I<8;++I)
                        {
                            auto& F=S.Foes.AddDefaulted_GetRef();
                            F.HP=F.MaxHP=200;
                            Equip(R,F,I);
                            if(F.Crown!=(I==2?Id:INDEX_NONE)) return false;
                            const float HP=F.HP;
                            Equip(R,F,I);
                            if(F.HP!=HP) return false;
                        }
                        if(Active(S)!=INDEX_NONE) return false;
                        S.Foes[2].HP=0;
                        if(Active(S)!=Id) return false;
                        S.Foes.Reset();
                        R.Stage=VM::Gate;
                        if(Active(S)!=Id) return false;
                        for(int Next=1;Next<=(R.ShortVisit()?1:3);++Next)
                        {
                            R=VMRouteMap::Next(R,Seed%3);
                            if(Active(S)!=Id) return false;
                            R.Stage=VM::Gate;
                        }
                        if(Gate==4 && Active(S)!=Id) return false;
                        R.Stage=VM::Base;
                        if(Active(S)!=INDEX_NONE) return false;
                        R.Leg=1;
                        R.Stage=VM::Fight;
                        if(Active(S)!=INDEX_NONE) return false;
                    }
                }
            }
            if(V>=5 && World%Cycle==Cycle-1 && (Masks[0]!=63 || Masks[1]!=63)) return false;
        }
    }
    UE_LOG(LogTemp,Display,TEXT("VM CROWN DECK seeds=256 hunts=%d sounds=3 errors=0"),Hunts);
    return true;
}

// Continue in the same assault as the follow-up test. Both players must see
// the windup before the kill and receive the power before starting a reload.
void VMCrown::NetCheck(AVMState& S,AVMPilot& Captain,AVMPilot& Guest)
{
    enum EPhase {Setup,Windup,Claim,Charged,ResetHits,ShieldReady,HitSent,TraitCheck,Done};
    struct FCheck {TWeakObjectPtr<AVMState> World; EPhase Phase=Setup;};
    static FCheck T;
    if(T.World.Get()!=&S){T=FCheck();T.World=&S;}
    if(T.Phase==Done) return;
    if(T.Phase==TraitCheck){VMWeaponTrait::NetCheck(S,Captain,Guest);return;}
    const bool Host=S.HasAuthority();
    const TCHAR* Peer=Host?TEXT("host"):TEXT("guest");
    auto& Local=Host?Captain:Guest;
    const auto& R=S.Run;
    auto Fail=[&](const TCHAR* Why)
    {
        UE_LOG(LogTemp,Error,TEXT("VM CROWN FAIL %s %s phase=%d room=%d bursts=%d/%d"),
            Peer,Why,int(T.Phase),R.Serial,Captain.CrownBursts,Guest.CrownBursts);
        T.Phase=Done;
    };
    if(R.Stage!=VM::Fight || R.Leg!=5 || R.VisitVersion<5) return Fail(TEXT("wrong assault"));
    if(!Host && Captain.CrownUntil!=0) return Fail(TEXT("captain cooldown leaked"));
    if(T.Phase>=ResetHits)
    {
        auto HitFail=[&](const TCHAR* Why)
        {
            UE_LOG(LogTemp,Error,TEXT("VM HIT FAIL %s %s phase=%d hits=%d/%d"),Peer,Why,
                int(T.Phase),Captain.HitNumbers.Num(),Guest.HitNumbers.Num());
            T.Phase=Done;
        };
        if(S.Foes.Num()!=2) return HitFail(TEXT("target lost"));
        auto& Target=S.Foes[1];
        if(T.Phase==ResetHits)
        {
            // Isolate the volley from the previous kill on both peers.
            VMHit::Reset(Captain);
            VMHit::Reset(Guest);
            if(Host)
            {
                Guest.Scoped=false;
                Guest.Kit.Evolution=Guest.Kit.Rank=Guest.Kit.Trait=Guest.Kit.ShieldBreach=0;
                Target.HP=Target.MaxHP=4096;
                Target.Shield=Target.MaxShield=83;
                S.ForceNetUpdate();
            }
            T.Phase=ShieldReady;
        }
        if(!Captain.HitNumbers.IsEmpty() || (Host && !Guest.HitNumbers.IsEmpty()))
            return HitFail(TEXT("guest damage visible to a non-owner"));
        if(T.Phase==ShieldReady)
        {
            // Wait for the guest to see the intact shield before damaging it.
            if(Target.HP!=4096 || Target.Shield!=83) return;
            if(!Host) Guest.Stance(false,true);
            else
            {
                if(!Guest.Scoped) return;
                Guest.Buff=0;
                // Both impacts land in one frame. 100 raw kinetic damage
                // removes 83 shield. The other 20 comes out of health.
                S.DamageFoe(1,60,VM::Kinetic,&Guest);
                if(Target.Shield<=0 || Target.HP!=4096) return HitFail(TEXT("first pellet"));
                S.DamageFoe(1,60,VM::Kinetic,&Guest);
                if(Target.Shield!=0 || Target.HP!=4076) return HitFail(TEXT("second pellet"));
                S.ForceNetUpdate();
            }
            T.Phase=HitSent;
            return;
        }
        if(Host)
        {
            if(Guest.Scoped) return; // The guest acknowledges only after checking its receipt.
        }
        else
        {
            // The owner RPC and foe replication travel independently.
            if(Guest.HitNumbers.IsEmpty() || Target.Shield!=0 || Target.HP!=4076) return;
            const auto& Hit=Guest.HitNumbers[0];
            if(Guest.HitNumbers.Num()!=1 || Hit.Target!=1 || Hit.Count!=2 || Hit.Element!=VM::Kinetic ||
                !Hit.Shield || !Hit.Broken || Hit.Kill || Hit.Weak || Hit.Periodic || Hit.Secondary ||
                !FMath::IsNearlyEqual(Hit.Damage,103.f,.01f)) return HitFail(TEXT("wrong volley or shield break"));
            Guest.Stance(false,false);
        }
        UE_LOG(LogTemp,Display,TEXT("VM HIT PASS %s room=%d owner=guest contacts=2 applied=103 break=1 local=%d"),
            Peer,R.Serial,Local.HitNumbers.Num());
        T.Phase=TraitCheck;
        return;
    }
    if(T.Phase==Setup)
    {
        if(Host)
        {
            if(Guest.Casting() || Captain.Casting()) return;
            for(auto* P:{&Captain,&Guest})
            {
                P->Scoped=false;
                P->Kit.Gun=P->Kit.Mod=0;
                P->Kit.GunRoll=FVMRoll();
                P->Kit.Loading=1;
                P->Kit.Ammo=P->Kit.MaxAmmo()-1;
                P->Guard=P->Buff=0;
                P->ForceNetUpdate();
            }
            S.Pending=0;
            S.Run.Remaining=2;
            S.Foes.Reset();
            for(int32 I=0;I<2;++I)
            {
                auto& F=S.Foes.AddDefaulted_GetRef();
                F.Pos=S.Level.Start+FVector(400,I?180:-180,0);
                F.Arrival=1;
                F.HP=F.MaxHP=5000;
                if(I){F.Freeze=60;continue;}
                F.Crown=Bastion;
                F.CrownCast=.01f;
                F.CrownPoint=F.Pos;
            }
            S.CrownFX(Bastion,Proc,Guest.Origin(),&Guest,R.Serial-1);
            S.ForceNetUpdate();
        }
        T.Phase=Windup;
    }
    if(Captain.CrownBursts>1 || Guest.CrownBursts>1 ||
        (T.Phase<Charged && (Captain.CrownBursts || Guest.CrownBursts)))
        return Fail(TEXT("stale, early or duplicate burst"));
    if(T.Phase==Windup)
    {
        if(S.Foes.Num()!=2 || S.Foes[0].Crown!=Bastion) return;
        const auto& F=S.Foes[0];
        if(F.HP<=0 || F.CrownCast<=0 || Active(S)!=INDEX_NONE || Local.CrownUntil!=0)
            return Fail(TEXT("live elite or premature power"));
        // The stance RPC acknowledges the replicated windup. Never kill
        // the elite before the guest has seen it, even on a slow frame.
        if(Host && !Guest.Scoped){S.Foes[0].CrownCast=.01f;return;}
        UE_LOG(LogTemp,Display,TEXT("VM CROWN LIVE %s room=%d elite=Bastion"),Peer,R.Serial);
        if(!Host) Guest.Stance(false,true);
        else
        {
            S.DamageFoe(0,20000,VM::Kinetic,&Captain,true);
            S.ForceNetUpdate();
        }
        T.Phase=Claim;
        return;
    }
    if(T.Phase==Claim)
    {
        // The multicast, pilot loadout and foe array are independent.
        if(Active(S)!=Bastion || Local.CrownReceipt!=Bastion || Local.CrownSerial!=R.Serial ||
            Local.Kit.Gun!=0 || Local.Kit.Ammo!=Local.Kit.MaxAmmo()-1 || Local.Casting()) return;
        Local.Act(1,0,Local.GetControlRotation().Vector());
        T.Phase=Charged;
        return;
    }
    if(!Captain.CrownBursts || !Guest.CrownBursts || !Local.CrownUntil) return;
    for(auto* P:{&Captain,&Guest})
    {
        if(P->Reload>0 || P->Kit.Ammo!=P->Kit.MaxAmmo() || P->Guard<=0 || P->Buff<=0) return;
        if(P->CrownReceipt!=Bastion || P->CrownSerial!=R.Serial ||
            ((Host || P==&Local) && P->CrownUntil<=Now(S))) return Fail(TEXT("wrong receipt or cooldown"));
        if(Host) Use(*P,Reload);
    }
    if(Active(S)!=Bastion || Captain.CrownBursts!=1 || Guest.CrownBursts!=1)
        return Fail(TEXT("shared power or cooldown"));
    UE_LOG(LogTemp,Display,TEXT("VM CROWN PASS %s room=%d elite=Bastion reloads=2 bursts=1/1 private=1"),Peer,R.Serial);
    T.Phase=ResetHits;
}
#endif
