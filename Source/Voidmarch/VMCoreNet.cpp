#include "VMCore.h"
#if !UE_BUILD_SHIPPING
#include "VMGame.h"

void VMBladeNetCheck(AVMState&,AVMPilot&,AVMPilot&);

// Follow the rifle swap in the existing two-process replay. The guest must
// acquire and cast both drops via RPC, then acknowledge seeing each crystal.
// The host fires two actual rounds at the same point to test consumption.
void VMCoreNetCheck(AVMState& S,AVMPilot& Captain,AVMPilot& Guest)
{
    enum EPhase {Setup,Pickup,Cast,Ready,Repeat,Receipt,BladeCheck,Done};
    struct FCheck
    {
        TWeakObjectPtr<AVMState> World;
        EPhase Phase=Setup;
        int32 Round=0,Ammo=0,Damage=0;
        uint32 Token=0;
        FVector Point=FVector::ZeroVector;
        double Until=0;
    };
    static FCheck T;
    if(T.World.Get()!=&S){T=FCheck();T.World=&S;}
    if(T.Phase==Done) return;
    if(T.Phase==BladeCheck){VMBladeNetCheck(S,Captain,Guest);return;}
    const bool Host=S.HasAuthority();
    const TCHAR* Peer=Host?TEXT("host"):TEXT("guest");
    const int32 Id=T.Round?7:3;
    const auto& Output=Guest.Kit.Output;
    const auto& C=Guest.OrdnanceCore;
    auto Fail=[&](const TCHAR* Why)
    {
        UE_LOG(LogTemp,Error,TEXT("VM CORE FAIL %s %s phase=%d spell=%d core=%d credit=%d/%d damage=%d ammo=%d guard=%.2f/%.2f"),
            Peer,Why,int(T.Phase),Id,C.Id,Captain.Kit.Output.Cores,Output.Cores,Output.CoreDamage,
            Captain.Kit.Ammo,Captain.Guard,Guest.Guard);
        T.Phase=Done;
    };
    if(S.Run.Stage!=VM::Fight || S.Run.Leg!=5 || S.Foes.Num()!=3) return Fail(TEXT("wrong encounter"));
    if(T.Phase!=Setup && S.GetWorld()->GetTimeSeconds()>T.Until) return Fail(TEXT("missing replicated step"));
    if(Captain.Kit.Output.Cores || Captain.Kit.Output.CoreDamage || VMCore::Live(Captain) || Output.Cores>T.Round+1)
        return Fail(TEXT("wrong owner or repeated release"));
    if(T.Phase==Setup)
    {
        if(Host)
        {
            FRandomStream Seed(73000+Id);
            FVMDrop Drop;
            Drop.Power=Id;
            Drop.Roll=FVMRoll::Make(Seed,VMGear::Ordnance,Id,1);
            S.Drops.Reset();
            S.AddDrop(Drop,Guest.GetActorLocation()+FVector(70,0,0));
            Guest.Grenade=Guest.Guard=Captain.Guard=0;
            Guest.Scoped=false;
            Guest.Kit.Payload=1;
            Captain.Kit.ClearBarrier(); Guest.Kit.ClearBarrier();
            if(T.Round) Guest.Kit.HP=Captain.Kit.HP=10;
            Guest.ForceNetUpdate();
            Captain.ForceNetUpdate();
            S.ForceNetUpdate();
        }
        T.Until=S.GetWorld()->GetTimeSeconds()+6.;
        T.Phase=Pickup;
    }
    if(T.Phase==Pickup)
    {
        if(S.Drops.Num()!=1 || S.Drops[0].Power!=Id || S.Drops[0].Roll.Level!=1) return;
        if(!Host) Guest.Act(9,S.Drops[0].ID,FVector::ForwardVector);
        T.Phase=Cast;
        return;
    }
    if(T.Phase==Cast)
    {
        if(Guest.Kit.Power!=Id || Guest.Kit.PowerRoll.Level!=1) return;
        if(!Host && (Guest.Casting() || Guest.Grenade>0)) return;
        if(!Host)
        {
            const FVector Aim=(S.Foes[1].Pos+FVector(0,0,42)-Guest.Origin()).GetSafeNormal();
            Guest.Act(3,0,Aim);
        }
        T.Phase=Ready;
        return;
    }
    if(T.Phase==Ready)
    {
        if(!VMCore::Live(Guest) || Guest.Casting() || (Host && !Guest.Scoped)) return;
        if(C.Id!=Id || !C.Token || C.Token==T.Token || Output.Cores!=T.Round || Guest.Grenade<=0 ||
            C.Point.ContainsNaN() || C.Point.IsNearlyZero()) return Fail(TEXT("stale or invalid crystal"));
        if(T.Round)
        {
            // Pilot channels can arrive in either order. Wait for the primary shield
            // on both players before another shot can mask its amount.
            const float Primary=36.f*Guest.Kit.PowerRoll.Strength();
            if(Captain.Kit.HP!=10 || Guest.Kit.HP!=10 || !FMath::IsNearlyEqual(Captain.Kit.Barrier,Primary,.01f) ||
                !FMath::IsNearlyEqual(Guest.Kit.Barrier,Primary,.01f)) return;
            if(Captain.Guard>0 || Guest.Guard>0) return Fail(TEXT("guard before release"));
        }
        T.Point=C.Point;
        T.Token=C.Token;
        T.Ammo=Captain.Kit.Ammo;
        T.Damage=Output.CoreDamage;
        UE_LOG(LogTemp,Display,TEXT("VM CORE LIVE %s room=%d guest=%d token=%u point=%d/%d/%d"),Peer,S.Run.Serial,
            Id,T.Token,FMath::RoundToInt(T.Point.X),FMath::RoundToInt(T.Point.Y),FMath::RoundToInt(T.Point.Z));
        if(!Host)
        {
            Guest.Stance(false,true);
            T.Phase=Receipt;
            return;
        }
        Captain.Stance(false,true);
        Captain.Act(0,0,(T.Point-Captain.Origin()).GetSafeNormal());
        if(VMCore::Live(Guest) || Output.Cores!=T.Round+1 || Captain.Kit.Ammo!=T.Ammo-1)
            return Fail(TEXT("host shot failed"));
        if(T.Round && (Captain.Guard!=2 || Guest.Guard!=2))
            return Fail(TEXT("missing guard on teammates"));
        T.Phase=Repeat;
        return;
    }
    if(T.Phase==Repeat)
    {
        if(Captain.FireTimer>0) return;
        Captain.Act(0,0,(T.Point-Captain.Origin()).GetSafeNormal());
        Captain.Stance(false,false);
        if(Captain.Kit.Ammo!=T.Ammo-2) return Fail(TEXT("second shot rejected"));
        Captain.ForceNetUpdate();
        Guest.ForceNetUpdate();
        S.ForceNetUpdate();
        T.Phase=Receipt;
    }
    if(Captain.Kit.Ammo!=T.Ammo-2 || C.Id!=INDEX_NONE || Output.Cores!=T.Round+1) return;
    if(Output.CoreDamage<=0 || Output.CoreDamage>Output.Ordnance ||
        (T.Round?Output.CoreDamage!=T.Damage:Output.CoreDamage<=T.Damage))
        return Fail(TEXT("wrong damage attribution"));
    if(T.Round)
    {
        const float Final=60.f*Guest.Kit.PowerRoll.Strength();
        for(auto* P:{&Captain,&Guest})
            if(P->Guard<=0 || P->Kit.HP!=10 || !FMath::IsNearlyEqual(P->Kit.Barrier,FMath::Min(Final,FVMKit::BarrierCap),.01f))
                return Fail(TEXT("missing squad shield or guard"));
    }
    // Hold the resulting kits until both peers have validated the receipt.
    if(Host && Guest.Scoped) return;
    if(!Host) Guest.Stance(false,false);
    UE_LOG(LogTemp,Display,TEXT("VM CORE PASS %s room=%d guest=%d token=%u shots=2 live=0 credit=0/%d damage=%d guard=%d"),
        Peer,S.Run.Serial,Id,T.Token,Output.Cores,Output.CoreDamage,T.Round*2);
    T.Phase=++T.Round==2?BladeCheck:Setup;
}
#endif
