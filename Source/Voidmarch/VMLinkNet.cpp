#include "VMLink.h"
#if !UE_BUILD_SHIPPING
#include "VMGame.h"
#include "VMNav.h"
#include "VMConversion.h"
#include "VMRedline.h"
#include "VMWeaponTrait.h"
#include "Engine/World.h"

// The guest acknowledges the preceding evade with ADS. The host then arms
// both players on the same weapon. Only the guest sends a live fire request.
void VMLink::NetCheck(AVMState& S,AVMPilot& Captain,AVMPilot& Guest)
{
    enum EStep {Setup,Charge,Aim,Receipt,RedlineCheck,Done};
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
    if(T.Step==RedlineCheck){VMRedline::NetCheck(S,Captain,Guest);return;}
    const bool Host=S.HasAuthority();
    const TCHAR* Peer=Host?TEXT("host"):TEXT("guest");
    const auto& R=S.Run;
    auto& C=Captain.Kit;
    auto& G=Guest.Kit;
    constexpr float Life=3000.f;
    const FVector Height(0,0,44);
    auto Fail=[&](const TCHAR* Why)
    {
        UE_LOG(LogTemp,Error,TEXT("VM LINK FAIL %s %s step=%d room=%d charge=%d/%d shots=%d effects=%d rest=%.2f bursts=%d/%d ammo=%d/%d"),
            Peer,Why,int(T.Step),R.Serial,Captain.LinkCharge.Slot,Guest.LinkCharge.Slot,G.Shots,G.Output.Effects,
            Rest(Guest),Captain.LinkBursts-T.HostBursts,Guest.LinkBursts-T.GuestBursts,G.Ammo,G.MaxAmmo());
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
            // The AI grounds frozen enemies before each tick. Place both
            // bodies on that surface before the guest gets the first packet.
            for(double Distance:{710.,590.,460.,350.,280.,220.})
            {
                Center=VMNav::Project(Here+Forward*Distance,S.Level,36.f)+Height;
                if(((Center-Here).GetSafeNormal()|Forward)<.84 || !S.Clear(Here,Center)) continue;
                for(double Offset:{160.,-160.,230.,-230.})
                {
                    const FVector Try=VMNav::Project(Center+Side*Offset,S.Level,36.f)+Height;
                    if(FMath::Abs((Try-Center)|Side)<120. || FVector::Dist(Center,Try)>400.) continue;
                    if(S.Clear(Center,Try)){Other=Try;break;}
                }
                if(!Other.Equals(Here)) break;
            }
            if(Other.Equals(Here)) return Fail(TEXT("blocked test lane"));
            S.Pending=0;
            S.Run.Remaining=2;
            // Reused indices still have the previous encounter's animated hit
            // volumes until Visuals sees a new generation for those indices.
            int32 Generation=1;
            for(const auto& F:S.Foes) Generation=FMath::Max(Generation,F.Reinforcement+1);
            S.Foes.Reset();
            for(const FVector& At:{Center,Other})
            {
                auto& F=S.Foes.AddDefaulted_GetRef();
                F.Reinforcement=Generation;
                F.Pos=At-Height;
                F.Source=Here;
                F.Arrival=1;
                F.HP=F.MaxHP=Life;
                F.Freeze=60;
            }
            for(auto* Pilot:{&Captain,&Guest})
            {
                Pilot->Kit=FVMKit();
                Equip(Pilot->Kit,VM::Kinetic);
                // Previous exercises share this room. Clear their pending
                // follow-ups so only the rifle and Hammerfall can deal damage.
                Pilot->Follow={};
                Pilot->Combo={};
                Pilot->CrownUntil=0;
                VMCore::Reset(*Pilot);
                VMBlade::Reset(*Pilot);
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
        if(S.Puppets.Num()!=2 || !S.Puppets[0].Actor.IsValid() ||
           S.Puppets[0].Reinforcement!=S.Foes[0].Reinforcement) return;
        const FVector Ray=(S.Foes[0].Pos+Height-S.Foes[0].Source).GetSafeNormal();
        float Weak;
        const float HitRange=VMConversion::Intersect(S.Foes[0],S.Puppets[0].Model,Guest.Origin(),Ray,0,Weak);
        if(HitRange>=S.Trace(Guest.Origin(),Ray,10000.f))
            return Fail(TEXT("target not on the scoped firing line"));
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
            // Use the replicated start of the lane so both processes test
            // the same ray while the camera finishes smoothing the dash.
            Guest.Act(0,0,(S.Foes[0].Pos+Height-S.Foes[0].Source).GetSafeNormal());
            Guest.Stance(false,false);
        }
        T.Step=Receipt;
        return;
    }
    if(S.Foes.Num()!=2 || Charged(Captain)!=Host || C.DamageDone) return Fail(TEXT("host charge or credit changed"));
    if(G.Shots<2 || Guest.Scoped) return;
    if(Host)
    {
        // Prove the actual gunshot consumed the charge before attempting
        // to bypass the cooldown. A missed shot must fail this check.
        if(Charged(Guest) || G.Output.Gun<=0 || Guest.LinkBursts!=T.GuestBursts+1)
            return Fail(TEXT("scoped shot missed or did not release"));
        // Try an immediate second charge and hit with a different matching slot.
        Arm(Guest,2);
        Hit(Guest,0);
        S.ForceNetUpdate();
    }
    // The two kits, enemies and cosmetic multicast arrive independently.
    if(!Host && (Guest.LinkBursts==T.GuestBursts || S.Foes[1].HP==Life || Rest(Guest)<=0)) return;
    const auto& Out=G.Output;
    // Health is floating point. DamageFoe rounds each hit separately for
    // the report. The scoped rifle may hit the weak spot on the near target.
    const float Strength=G.Strength();
    const float Bullet=G.Arm().Impact*Strength*(G.WeakHits?1.84f:1.f);
    const float Direct=220.f*Strength,Splash=90.f*Strength;
    const int32 Bonus=FMath::RoundToInt(Direct)+FMath::RoundToInt(Splash);
    if(G.Shots!=2 || G.Ammo!=G.MaxAmmo()-1 || Charged(Guest) || Rest(Guest)<=0 || Rest(Guest)>Cooldown ||
       Guest.LinkBursts!=T.GuestBursts+1) return Fail(TEXT("shot count or cooldown"));
    if(G.WeakHits>1 || Out.Gun!=FMath::RoundToInt(Bullet) || Out.Effects!=Bonus ||
       !Out.Valid(G.DamageDone) || G.DamageDone!=Out.Gun+Out.Effects ||
       !FMath::IsNearlyEqual(S.Foes[0].HP,Life-Bullet-Direct,.01f) ||
       !FMath::IsNearlyEqual(S.Foes[1].HP,Life-Splash,.01f))
    {
        UE_LOG(LogTemp,Display,TEXT("VM LINK DAMAGE %s strength=%.3f gun=%d/%.2f effects=%d/%d total=%d losses=%.3f/%.3f"),
            Peer,Strength,Out.Gun,Bullet,Out.Effects,Bonus,G.DamageDone,Life-S.Foes[0].HP,Life-S.Foes[1].HP);
        return Fail(TEXT("damage credit or target health"));
    }
    UE_LOG(LogTemp,Display,TEXT("VM LINK PASS %s room=%d shots=1 bursts=0/1 effects=0/%d splash=%d cooling=1"),
        Peer,R.Serial,Out.Effects,FMath::RoundToInt(Splash));
    T.Step=RedlineCheck;
}
#endif
