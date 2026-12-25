#include "VMBlade.h"
#if !UE_BUILD_SHIPPING
#include "VMGame.h"
#include "VMMove.h"
#include "VMRupture.h"

// Continue the two-process squad check after the final core receipt. The
// guest picks up a spear and swings via normal RPCs. Only the incoming dart
// is staged, so the server must see a real parry window to reflect it.
void VMBladeNetCheck(AVMState& S,AVMPilot& Captain,AVMPilot& Guest)
{
    enum EPhase {Setup,Pickup,Arm,Swing,Receipt,RuptureCheck,Done};
    struct FCheck
    {
        TWeakObjectPtr<AVMState> World;
        EPhase Phase=Setup;
        double Until=0;
        int32 Melee=0;
        bool SawFlash=false;
    };
    static FCheck T;
    if(T.World.Get()!=&S){T=FCheck();T.World=&S;}
    if(T.Phase==Done) return;
    if(T.Phase==RuptureCheck){VMRupture::NetCheck(S,Captain,Guest);return;}
    constexpr int32 Blade=2;
    constexpr float Life=8192.f;
    const bool Host=S.HasAuthority();
    const TCHAR* Peer=Host?TEXT("host"):TEXT("guest");
    const auto& O=Guest.Kit.Output;
    const auto& C=Captain.Kit.Output;
    auto Fail=[&](const TCHAR* Why)
    {
        UE_LOG(LogTemp,Error,TEXT("VM BLADE FAIL %s %s phase=%d blade=%d window=%.3f parries=%d/%d arts=%d/%d damage=%d flash=%d"),
            Peer,Why,int(T.Phase),Guest.Kit.Blade,Guest.ParryLeft,C.Parries,O.Parries,C.Arts,O.Arts,O.BladeDamage,int(T.SawFlash));
        T.Phase=Done;
    };
    if(S.Run.Stage!=VM::Fight || S.Run.Leg!=5) return Fail(TEXT("wrong encounter"));
    if(T.Phase!=Setup && S.GetWorld()->GetTimeSeconds()>T.Until) return Fail(TEXT("missing replicated step"));
    if(T.Phase==Setup)
    {
        if(Host)
        {
            const FVector Here=Guest.GetActorLocation();
            const FVector Dir=Guest.GetControlRotation().Vector().GetSafeNormal2D();
            const FVector Enemy=Here+Dir*900;
            if(Dir.IsNearlyZero() || !S.Clear(Here,Enemy)) return Fail(TEXT("blocked firing lane"));
            S.Pending=0;
            S.Run.Remaining=2;
            S.Foes.Reset();
            // No normal sweep can touch either enemy. Damage to the second
            // proves that Live wire fired in addition to the reflected dart.
            for(int32 I=0;I<2;++I)
            {
                auto& F=S.Foes.AddDefaulted_GetRef();
                F.Type=I?0:2;
                F.Pos=Enemy-Dir*(I*130)-FVector(0,0,I?42:100);
                F.Source=F.Pos;
                F.Target=Here;
                F.Arrival=1;
                F.Freeze=60;
                F.HP=F.MaxHP=Life;
            }
            S.Foes[0].Pattern=VMNav::Dart;
            S.Foes[0].Attack=.6f;
            S.Foes[0].Spent=0;
            Guest.Guard=0;
            VMBlade::Reset(Guest);
            FRandomStream Seed(75002);
            FVMDrop Drop;
            Drop.Blade=Blade;
            Drop.Roll=FVMRoll::Make(Seed,VMGear::Melee,Blade,1);
            S.Drops.Reset();
            S.AddDrop(Drop,Here+Dir*70);
            Guest.ForceNetUpdate();
            S.ForceNetUpdate();
        }
        T.Until=S.GetWorld()->GetTimeSeconds()+6.;
        T.Phase=Pickup;
    }
    if(T.Phase==Pickup)
    {
        if(S.Foes.Num()!=2 || S.Foes[0].MaxHP!=Life || S.Drops.Num()!=1 || S.Drops[0].Blade!=Blade) return;
        if(!Host) Guest.Act(9,S.Drops[0].ID,FVector::ForwardVector);
        T.Phase=Arm;
        return;
    }
    if(S.Foes.Num()!=2) return Fail(TEXT("targets lost"));
    auto& Caster=S.Foes[0];
    auto& Other=S.Foes[1];
    if(T.Phase==Arm)
    {
        if(Guest.Kit.Blade!=Blade || Guest.Kit.BladeRoll.Level!=1 || Guest.Casting() || (!Host && Guest.Swing>0)) return;
        if(!VMBlade::Enabled(Guest) || Guest.BladeHits || O.Parries || O.Arts || O.BladeDamage ||
            Caster.HP!=Life || Other.HP!=Life) return Fail(TEXT("invalid starting state"));
        T.Melee=O.Melee;
        T.Phase=Swing;
        if(!Host)
        {
            const FVector Aim=(Caster.Pos-Guest.GetActorLocation()).GetSafeNormal2D();
            Guest.Act(2,0,Aim);
            T.Phase=Receipt;
            return;
        }
    }
    if(T.Phase==Swing)
    {
        if(Guest.ParryLeft<=0 || Guest.Swing<=0) return;
        const FVector Here=Guest.GetActorLocation();
        const FVector Dir=(Caster.Pos-Here).GetSafeNormal2D();
        if((Dir|Guest.ParryDir)<.99 || O.Melee!=T.Melee) return Fail(TEXT("unexpected swing direction or contact"));
        const FVector Begin=Here+Dir*270;
        const FVector End=Here+Dir*140;
        const auto Party=S.Team();
        Caster.Freeze=0;
        if(!VMBlade::Intercept(S,0,0,Begin,End,Party)) return Fail(TEXT("missed incoming dart"));
        if(!(Caster.Spent&1) || Guest.ParryLeft>0 || VMBlade::Intercept(S,0,0,Begin,End,Party))
            return Fail(TEXT("dart or parry window reused"));
        Caster.Freeze=60;
        Guest.ForceNetUpdate();
        S.ForceNetUpdate();
        T.Phase=Receipt;
    }
    // The multicast, foe array and guest pilot can arrive on different frames.
    if(C.Parries || C.Arts || C.BladeDamage || O.Parries>1 || O.Arts>1) return Fail(TEXT("wrong owner or repeated art"));
    if(Captain.ParryFlash>0 || Captain.ArtFlash>0 || (Host && (Guest.ParryFlash>0 || Guest.ArtFlash>0)))
        return Fail(TEXT("private feedback leaked"));
    if(!Host && Guest.ParryFlash>0 && Guest.ArtFlash>0 && Guest.LastBlade==Blade) T.SawFlash=true;
    if((!Host && !T.SawFlash) || !O.Parries || !O.Arts || Caster.HP>=Life || Other.HP>=Life) return;
    if(O.BladeDamage<=0 || O.BladeDamage!=O.Melee-T.Melee || !O.Valid(Guest.Kit.DamageDone) || Guest.BladeHits)
        return Fail(TEXT("invalid melee credit"));
    UE_LOG(LogTemp,Display,TEXT("VM BLADE PASS %s room=%d blade=%d parries=0/1 arts=0/1 damage=%d private=1"),
        Peer,S.Run.Serial,Blade,O.BladeDamage);
    T.Phase=RuptureCheck;
}
#endif
