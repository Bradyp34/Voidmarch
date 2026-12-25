#include "VMAwaken.h"
#if !UE_BUILD_SHIPPING
#include "VMGame.h"
#include "VMMasteryNet.h"

// Continue after the guest interrupts a boss. Stance and Act are reliable
// RPCs on the same pilot. Each sprint change acknowledges the preceding
// request, including a rejected choice that produces no replicated update.
void VMAwaken::NetCheck(AVMState& S,AVMPilot& Captain,AVMPilot& Guest)
{
    enum EStep {Setup,Gate,Equip,Selected,Fight,Receipt,Done,Failed};
    struct FCheck
    {
        TWeakObjectPtr<AVMState> World;
        EStep Step=Setup;
        double Deadline=0;
        int32 HostDamage=0,GuestDamage=0,HostEffects=0,GuestEffects=0;
    };
    static FCheck T;
    if(T.World.Get()!=&S){T=FCheck();T.World=&S;}
    if(T.Step==Done){VMMastery::NetCheck(S,Captain,Guest);return;}
    if(T.Step==Failed) return;
    constexpr int32 Web=1,Carapace=8,Spare=0;
    constexpr int32 HostMask=1<<Web,GuestMask=(1<<Carapace)|(1<<Spare);
    constexpr int32 Power=145;
    constexpr float Life=1000.f;
    const bool Host=S.HasAuthority();
    const TCHAR* Peer=Host?TEXT("host"):TEXT("guest");
    auto& R=S.Run;
    auto& C=Captain.Kit;
    auto& G=Guest.Kit;
    auto Fail=[&](const TCHAR* Why)
    {
        UE_LOG(LogTemp,Error,TEXT("VM AWAKE FAIL %s %s step=%d room=%d stage=%d masks=%d/%d picks=%d/%d cooldown=%.3f/%.3f flash=%.3f/%.3f effects=%d/%d foe=%.1f"),
            Peer,Why,int(T.Step),R.Serial,R.Stage,C.Relics,G.Relics,int(C.Awakened),int(G.Awakened),
            Captain.AwakeTime,Guest.AwakeTime,Captain.AwakeFlash,Guest.AwakeFlash,
            C.Output.Effects-T.HostEffects,G.Output.Effects-T.GuestEffects,S.Foes.IsEmpty()?-1.f:S.Foes[0].HP);
        T.Step=Failed;
    };
    if(R.Leg!=5) return Fail(TEXT("unexpected room"));
    const double Now=S.GetWorld()->GetTimeSeconds();
    if(T.Deadline==0) T.Deadline=Now+7.;
    if(Now>T.Deadline) return Fail(TEXT("missing replicated step"));
    if(T.Step==Setup)
    {
        if(!Host) Guest.Stance(true,false);
        else
        {
            // Preserve the broken boss until the guest has verified it too.
            if(!Guest.Sprinting || Guest.Swing>0) return;
            R.Stage=VM::Gate;
            S.Pending=R.Remaining=0;
            S.Foes.Reset();
            C.Relics=HostMask;
            G.Relics=GuestMask;
            G.Damage=1;
            for(auto* P:{&Captain,&Guest})
            {
                P->Kit.Claimed=true;
                P->Kit.Awakened=0;
                P->Kit.HP=P->Kit.MaxHP();
                P->Kit.ClearBarrier();
                P->Guard=P->Buff=P->AwakeTime=0;
                P->ForceNetUpdate();
            }
            S.ForceNetUpdate();
        }
        T.Step=Gate;
        return;
    }
    if(T.Step==Gate)
    {
        if(R.Stage!=VM::Gate || C.Relics!=HostMask || G.Relics!=GuestMask) return;
        if(!Host)
        {
            Guest.Act(96,Web,FVector::ForwardVector); // Only the host owns it.
            Guest.Stance(false,false);
        }
        else
        {
            if(Guest.Sprinting) return;
            if(C.Awakened || G.Awakened || Active(G)!=INDEX_NONE)
                return Fail(TEXT("accepted unowned relic"));
            Captain.Act(96,Web,FVector::ForwardVector);
            if(Active(C)!=Web || G.Awakened) return Fail(TEXT("host selection"));
        }
        T.Step=Equip;
        return;
    }
    if(C.Relics!=HostMask || G.Relics!=GuestMask) return Fail(TEXT("ownership changed"));
    if(T.Step==Equip)
    {
        if(Active(C)!=Web) return;
        if(!Host)
        {
            if(G.Awakened) return Fail(TEXT("guest inherited host choice"));
            Guest.Act(96,Carapace,FVector::ForwardVector);
        }
        T.Step=Selected;
    }
    if(T.Step==Selected)
    {
        if(Active(G)!=Carapace || (Host && !Guest.Sprinting)) return;
        if(R.Stage!=VM::Gate || Active(C)!=Web || C.Awakened!=Web+1 || G.Awakened!=Carapace+1 ||
           Guest.AwakeTime>0 || Captain.AwakeTime>0)
            return Fail(TEXT("gate selection"));
        UE_LOG(LogTemp,Display,TEXT("VM AWAKE GATE %s room=%d choices=%d/%d unowned=blocked"),Peer,R.Serial,Active(C),Active(G));
        T.HostDamage=C.DamageDone;
        T.GuestDamage=G.DamageDone;
        T.HostEffects=C.Output.Effects;
        T.GuestEffects=G.Output.Effects;
        if(!Host) Guest.Stance(true,false);
        else
        {
            R.Stage=VM::Fight;
            R.Remaining=1;
            R.Countdown=0;
            Guest.Proc=false;
            Guest.Guard=0;
            auto& F=S.Foes.AddDefaulted_GetRef();
            F.Pos=Guest.GetActorLocation()+Guest.GetControlRotation().Vector().GetSafeNormal2D()*410.;
            F.Pos.Z=S.Level.Floor(F.Pos);
            F.Arrival=1;
            F.Freeze=60;
            F.HP=F.MaxHP=Life;
            S.ForceNetUpdate();
        }
        T.Step=Fight;
        return;
    }
    if(Active(C)!=Web || Active(G)!=Carapace) return Fail(TEXT("selection changed during combat"));
    if(T.Step==Fight)
    {
        if(R.Stage!=VM::Fight || S.Foes.Num()!=1 || S.Foes[0].HP!=Life) return;
        if(!Host)
        {
            Guest.Act(96,Spare,FVector::ForwardVector); // Owned, but the gate is closed.
            Guest.Stance(false,false);
        }
        else
        {
            if(Guest.Sprinting) return;
            Guest.Wound(30,FVMThreat::Enemy(R,S.Foes[0]));
            if(Guest.AwakeTime!=5.f) return Fail(TEXT("missing five-second Carapace cooldown"));
            Guest.ForceNetUpdate();
            S.ForceNetUpdate();
        }
        T.Step=Receipt;
    }
    // The wound, enemy health and owner-only feedback use independent channels.
    if(C.DamageDone!=T.HostDamage || C.Output.Effects!=T.HostEffects || C.HP!=C.MaxHP() ||
       Captain.AwakeTime>0 || Captain.AwakeFlash>0 || (Host && Guest.AwakeFlash>0))
        return Fail(TEXT("host damage or private feedback leaked"));
    if(S.Foes.Num()!=1) return Fail(TEXT("lost target"));
    if(!Host && Guest.AwakeFlash<=0) return;
    if(Guest.AwakeTime<=0 || G.HP>=G.MaxHP() || S.Foes[0].HP>=Life || G.Output.Effects==T.GuestEffects) return;
    const int32 Damage=G.Output.Effects-T.GuestEffects;
    if(Guest.AwakeTime>5.f || (!Host && Guest.AwakeLast!=Carapace) || G.HP<=0 ||
       Damage!=Power || G.DamageDone-T.GuestDamage!=Damage || S.Foes[0].HP!=Life-Damage || !G.Output.Valid(G.DamageDone))
        return Fail(TEXT("Carapace cooldown, damage or ownership"));
    UE_LOG(LogTemp,Display,TEXT("VM AWAKE PASS %s room=%d choices=%d/%d combat=blocked effects=0/%d hp=%d local=%d"),
        Peer,R.Serial,Active(C),Active(G),Damage,int(S.Foes[0].HP),int(Guest.AwakeFlash>0));
    T.Step=Done;
}
#endif
