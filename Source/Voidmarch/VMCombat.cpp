#include "VMGame.h"
#include "VMAwaken.h"
#include "VMBuild.h"
#include "VMArchive.h"
#include "VMSurge.h"
#include "VMPair.h"
#include "VMReaction.h"
#include "VMFollow.h"
#include "VMCrown.h"
#include "VMRupture.h"
#include "VMRange.h"
#include "VMEchoPower.h"
#include "VMJunction.h"
#include "VMConversion.h"
#include "VMHandling.h"
#include "VMMelee.h"
#include "VMOrdnance.h"
#include "VMObjective.h"
#include "VMEconomy.h"
#include "VMNav.h"
#include "VMTalents.h"
#include "VMTraits.h"
#include "Camera/CameraComponent.h"

float VMMelee::Damage(const FVMKit& K)
{
    return Stats[K.Blade].Damage*K.Damage*K.BladeRoll.Strength();
}

float VMMelee::Radius(const FVMKit& K)
{
    return VMTalents::MeleeRadius(K,Stats[K.Blade].Radius)*K.BladeRoll.Radius();
}

void AVMState::DamageFoe(int32 I,float Amount,int32 SourceElement,AVMPilot* P,bool Critical,bool Periodic)
{
    if(!Foes.IsValidIndex(I) || Foes[I].HP<=0 || Run.Stage!=VM::Fight) return;
    // Keep the original element for kill credit. Ticks deal neutral damage so they cannot refresh themselves.
    const int32 Element=Periodic?VM::Kinetic:SourceElement;
    FVMFoe& F=Foes[I];
    if(F.Boss && (F.RupturePhase || F.BrokenTime>0))
        Amount*=VMRupture::Strike(*this,F,P,Critical,Periodic,Amount);
    if(F.CrownCast>0 && P && Amount>0 && !Periodic && !P->Proc && (Critical || P->IsMelee))
        VMCrown::Break(*this,F,*P);
    const int32 Reaction=P && !Periodic && !P->Proc && Amount>0?
        VMReaction::Prime(*this,*P,F,Element):INDEX_NONE;
    const auto Setter=F.PrimedBy;
    const bool Shielded=F.Shield>0;
    const bool FreshTarget=F.HP>=F.MaxHP && F.Shield>=F.MaxShield;
    const int32 BaseTrait=P && !P->Kit.Trait?P->Kit.Op:INDEX_NONE;
    if(P && !P->Proc && !Periodic)
    {
        Amount=VMTalents::Hit(*P,F,Amount);
        Amount=VMTraits::Hit(*P,F,Amount,Element,Critical);
    }
    if(Critical) Amount*=(P && P->Kit.Has(9)?2.392f:1.84f)*(P?1.f+.01f*P->Kit.Precision:1.f);
    if(P && Shielded) Amount*=1.f+.01f*P->Kit.ShieldBreach;
    if(Element==VM::Heat || Element==VM::Toxic)
    {
        // Keep the original first tick (11 heat pulses or 6 toxin pulses).
        // The latest hit owns the remaining damage, even across elements.
        if(F.Burn<=0) F.BurnTick=Element==VM::Heat?.10f:.25f;
        F.Burn=Element==VM::Heat?2.6f:1.5f;
        F.BurnDamage=3.f*(P?P->Kit.Damage:1.f);
        F.ElementMarks=(F.ElementMarks&~3)|(Element==VM::Heat?1:2);
        F.Instigator=P;
        if(BaseTrait==3 && Element==VM::Heat) Amount*=1.35f;
    }
    if(Element==VM::Cold || Element==VM::Void)
    {
        F.Slow=Element==VM::Cold?(BaseTrait==7?2.8f:1.45f):.44f;
        F.ElementMarks=(F.ElementMarks&~12)|(Element==VM::Cold?4:8);
        if(BaseTrait==4 && Element==VM::Void) P->Skill=FMath::Max(0.f,P->Skill-.45f);
    }
    if(P && P->FirstShot && P->Kit.Has(3) && !P->Proc && !Periodic)
    {
        F.Freeze=F.Boss?.32f:1.3f;
        P->FirstShot=false;
    }
    if(P && P->Buff>0) Amount*=1.35f;
    float Initial=F.Shield+F.HP;
    if(F.Shield>0)
    {
        float Factor=Element==VM::Shock?(BaseTrait==6?3.5f:2.1f):Element==VM::Void?1.4f:.83f;
        float Used=FMath::Min(Amount*Factor,F.Shield);
        F.Shield-=Used;
        Amount=FMath::Max(0.f,Amount-Used/Factor);
        if(F.Shield<=0 && P && P->Kit.Has(11)) P->Guard=FMath::Max(2.f,P->Guard);
    }
    if(F.Type==1 && !Critical) Amount*=(Element==VM::Toxic || Element==VM::Cold)?1.33f:.83f;
    if(F.Type==2 && Element==VM::Shock) Amount*=1.46f;
    if(F.Type==0 && Element==VM::Heat) Amount*=1.41f;
    F.HP=FMath::Max(0.f,F.HP-Amount);
    F.Flinch=1;
    FVector Core=F.Pos+FVector(0,0,52*F.Size());
    if(P)
    {
        float Applied=Initial-F.Shield-F.HP;
        const uint8 Flags=(Critical?VMHit::Weak:0)|(F.HP<=0?VMHit::Kill:0)|
            (Shielded?VMHit::Shield:0)|(Shielded && F.Shield<=0?VMHit::Broken:0)|
            (F.Type==1 && !Shielded && !Critical?VMHit::Armor:0)|
            (Periodic?VMHit::Periodic:0)|(P->Proc?VMHit::Secondary:0);
        const FVector Anchor=F.Pos+FVector(0,0,(F.Type==0?44:F.Type==1?105:125)*F.Size());
        VMHit::Record(*P,I,Anchor,Applied,SourceElement,Flags);
        if(VMRange::Active(*this))
        {
            P->RangeDamage+=Applied;
            P->Kit.DamageDone=FMath::RoundToInt(P->RangeDamage);
        }
        else
        {
            const int32 Loss=FMath::RoundToInt(Applied);
            P->Kit.DamageDone+=Loss;
            // Each point has one owner. Damage over time and chained hits
            // are effects even when they fire inside a direct attack.
            EVMSource Source=P->DamageSource;
            if(Periodic || (P->Proc && Source!=EVMSource::Trait && Source!=EVMSource::BankShot &&
                Source!=EVMSource::OrdnanceCore && Source!=EVMSource::BladeArt))
                Source=EVMSource::Effects;
            P->Kit.Output.Add(Source,Loss);
        }
        if(Critical){++P->Kit.WeakHits;if(!VMRange::Active(*this)) VMArchive::OnWeakHit(*P);}
    }
    bool Detonate=false;
    if(F.HP<=0 && VMRange::Active(*this))
        FX(Core,Core,VM::Tints[Element],F.Size()*79,-1);
    else if(F.HP<=0)
    {
        if(P)
        {
            auto& K=P->Kit;
            K.Frags++;
            VMArchive::OnKill(*P,F.Boss,SourceElement,Critical);
            if(!F.Reinforcement) VMEconomy::Payout(this,P,F.Boss);
            if(K.HP>0)
            {
                if(BaseTrait==10) K.Shield(3);
                if(K.Has(0)) K.Shield(5);
                if(K.Has(2)) P->Grenade=FMath::Max(0.f,P->Grenade-1.2f);
                if(K.Has(4)) P->Rush=FMath::Max(P->Rush,2.5f);
                if(BaseTrait==8 && Element==VM::Void) P->Guard=FMath::Max(1.8f,P->Guard);
                if(BaseTrait==12) P->Energy=1;
                if(P->IsMelee && !P->Proc)
                {
                    if(BaseTrait==9) K.Ammo=K.MaxAmmo();
                    if(K.Has(10)) P->Skill=0;
                }
                Detonate=K.Has(6) && K.Frags%5==0;
            }
        }
        Run.Remaining--;
        Run.Kills++;
        if(F.Boss && Run.FinalBoss()) SecureWorld();
        if(!F.Reinforcement) RollDrop(F);
        if(F.Crown>=0) CrownFX(F.Crown,VMCrown::Taken,Core,P,Run.Serial);
        else if(P && !Periodic && !P->Proc) VMCrown::Use(*P,VMCrown::Kill,I);
        FX(Core,Core,VM::Tints[Element],F.Size()*79,-1);
    }
    // A finishing pulse still counts toward kill perks. Suppress on-hit
    // effects on all other pulses and keep the normal secondary hit guard.
    if(!P || P->Proc || (Periodic && F.HP>0)) return;
    const bool DirectKill=F.HP<=0;
    const bool Broken=Shielded && F.Shield<=0;
    if(F.HP<=0)
    {
        const bool Third=P->Kit.Frags%3==0;
        if(P->IsMelee) VMSurge::Trigger(*P,VMSurge::Spike,Core,I);
        if(Third) VMSurge::Trigger(*P,VMSurge::Bloom,Core,I);
    }
    VMTraits::Resolve(*P,F,SourceElement,Critical,Shielded && F.Shield<=0);
    if(Critical && P->Kit.WeakHits%3==0) VMSurge::Trigger(*P,VMSurge::Spool,Core,I);
    if(Broken) VMSurge::Trigger(*P,VMSurge::Blood,Core);
    TGuardValue<bool> Chain(P->Proc,true);
    VMTalents::Resolve(*P,F,SourceElement,Critical,Shielded && F.Shield<=0);
    if(Detonate) Burst(Core,465,124,VM::Heat,P);
    if(Critical && P->Kit.Has(1))
    {
        float Radius=780; int32 Target=-1;
        for(int J=0;J<Foes.Num();J++)
        {
            if(I==J || Foes[J].HP<=0) continue;
            float Range=FVector::Dist(F.Pos,Foes[J].Pos);
            if(Range<Radius && Clear(Core,Foes[J].Pos+FVector(0,0,60))) {Target=J;Radius=Range;}
        }
        if(Target!=-1)
        {
            FX(Core,Foes[Target].Pos+FVector(0,0,60),VM::Ice,0,-1);
            DamageFoe(Target,43*P->Kit.Damage,VM::Shock,P);
        }
    }
    // Resolve after the original hit and kill hooks. Secondary damage must
    // not steal the primary kill, advance the trial or trigger more reactions.
    if(Reaction!=INDEX_NONE)
    {
        const FVector Origin=F.Pos+FVector(0,0,(F.Type==0?42:100)*F.Size());
        VMReaction::Resolve(*this,*P,I,Reaction,Origin);
        ReactionFX(P,Setter.Get(),Reaction,Origin,Run.Serial);
    }
    if(!Periodic && P->Kit.Awakened && Initial>F.HP+F.Shield)
        VMAwaken::Hit(*P,I,Critical,FreshTarget,DirectKill);
}
void AVMState::Burst(FVector Point,float Radius,float Damage,int32 Element,AVMPilot* P,bool Pull,bool Quiet,const FVMRoll& Roll)
{
    if(!HasAuthority()) return;
    // Reactive blasts and tactical sweeps have their own damage budgets.
    const bool Blade=P && P->IsMelee && P->Swing>0 && !P->Proc;
    if(!Quiet && !Blade) FX(Point,Point,VM::Tints[Element],Radius,11);
    int BladeContact=INDEX_NONE;
    float Nearest=BIG_NUMBER;
    for(int32 I=0;I<Foes.Num();I++)
    {
        auto& F=Foes[I];
        FVector V=F.Pos+FVector(0,0,(F.Type==0?42:100)*F.Size());
        float Dist=FVector::Dist(V,Point);
        if(F.HP<=0 || Dist>Radius+45*F.Size() || !Clear(Point,V)) continue;
        if(Blade && Dist<Nearest){BladeContact=I;Nearest=Dist;}
        if(Pull && !F.Vaulting())
        {
            FVector Toward=FMath::Lerp(FVector(F.Pos),FVector(Point.X,Point.Y,0),.58);
            Toward.Z=Level.Floor(Toward);
            if(VMNav::Walkable(Level,F.Pos,Toward,58*F.Size())) F.Pos=Toward;
            F.Slow=2.45f;
        }
        Roll.Affect(F);
        const float Falloff=Blade?VMMelee::Contact(Dist,Radius):1-.35f*FMath::Min(1.f,Dist/Radius);
        DamageFoe(I,Damage*Falloff,Element,P);
    }
    if(BladeContact!=INDEX_NONE)
    {
        // A swing in empty air shouldn't look or sound like an explosion.
        // A small contact spark keeps the returning bolt and its art readable.
        if(!Quiet)
        {
            const auto& Hit=Foes[BladeContact];
            const FVector At=Hit.Pos+FVector(0,0,(Hit.Type==0?42:100)*Hit.Size());
            FX(At,At,VM::Tints[Element],0,9);
        }
        VMRedline::Melee(*P,BladeContact);
        VMLink::Arm(*P,2);
        VMFollow::Try(*P,VMFollow::Melee,BladeContact);
        VMCrown::Use(*P,VMCrown::Melee,BladeContact);
    }
    if(BladeContact!=INDEX_NONE)
        VMEchoPower::Fire(*P,VMEchoPower::Melee,Point,BladeContact,
            (Point-P->Origin()+FVector(0,0,38)).GetSafeNormal(UE_SMALL_NUMBER,P->GetActorForwardVector()));
    if(BladeContact!=INDEX_NONE) VMBlade::Contact(*P,BladeContact);
}
void AVMPilot::Wound(float Damage,const FVMThreat& Threat)
{
    // An attack that actually connected is never a dodge, even with guard.
    if(Damage>0) VMEvade::Cancel(*this);
    if(Kit.HP<=0 || Guard>0 || State->Run.Stage!=VM::Fight) return;
    if(Kit.Overclocked()) Damage*=1.25f;
    Damage=VMTraits::Incoming(*this,Damage);
    if(VMJunction::Protected(*this)) Damage*=.5f;
    Damage/=1.f+.01f*Kit.Armor;
    if(Kit.Has(8)) Damage*=.85f;
    Damage=VMTalents::Wound(*this,Damage);
    // Only damage that reaches flesh contributes to injury triggers, the
    // postmortem and lethal-hit saves. Retain the usual impact grace period.
    const float BeforeShield=Damage;
    Damage=Kit.Absorb(Damage);
    RedlineAbsorbed+=FMath::RoundToInt(BeforeShield-Damage);
    if(Damage<=0){Guard=.35f;return;}
    const int32 Loss=FMath::RoundToInt(FMath::Min(Kit.HP,Damage));
    Kit.DamageTaken+=Loss;
    if(Kit.HP<=Damage && Kit.Has(5))
    {
        Kit.HP=35; Guard=3;
        VMAwaken::Fire(*this,VMAwaken::Heart);
        Kit.Relics&=~(1<<5);
        if(Kit.Awakened==6) Kit.Awakened=0;
        VMReport::Record(*this,Threat,Loss,true,false);
        Tell(TEXT("Second heart consumed   /   Guard active"),13);
        return;
    }
    Kit.HP=FMath::Max(0.f,Kit.HP-Damage);
    if(Damage>0) VMReport::Record(*this,Threat,Loss,false,Kit.HP<=0);
    Guard=.35f;
    if(Damage>0 && Kit.HP>0) VMAwaken::Fire(*this,VMAwaken::Wound);
    if(Damage>0 && Kit.HP>0) VMTraits::Injured(*this);
    if(Damage>0 && Kit.HP>0) VMSurge::Trigger(*this,VMSurge::Thorns,Origin());
    Tell(Kit.HP>0?FString():FString(TEXT("Downed   /   Signal for help")),8);
    if(Kit.HP<=0) {++Kit.Downs; Rescue.Reset(); Revive=0; Combo={};}
}
float AVMPilot::ConeDegrees(bool Aimed) const
{
    const auto& Arm=Kit.Arm();
    // Single projectiles follow the optic. Pellets retain their own pattern.
    float Cone=Arm.Lanes==1?0.f:.72f*Arm.Spread;
    if(!Aimed)
    {
        const float Speed=FMath::Min(1.f,float(GetVelocity().Size2D())/750.f);
        const float Rest=Arm.Lanes==1?FMath::Max(.24f,.46f*Arm.Spread):.88f*Arm.Spread;
        const float Heat=HipSpread.Read(Kit.Gun,State->Run.Serial);
        Cone=Rest+(.36f+.18f*Rest)*Speed+(1.15f+.17f*Rest)*Heat;
        if(bIsCrouched) Cone*=.9f;
    }
    if(Kit.Op==11 && !Kit.Trait) Cone*=Aimed && FocusedShot()?.35f:.72f;
    return Cone/Kit.Stability();
}

void AVMPilot::Shoot(FVector D)
{
    if(FireTimer>(IsLocallyControlled()?0.f:.03f) || Reload>0 || Swing>0 || Kit.Ammo<=0) return;
    const auto& Arm=Kit.Arm();
    TGuardValue<EVMSource> SourceScope(DamageSource,EVMSource::Gun);
    TGuardValue<bool> SealScope(StruckSeal,false);
    const bool Settled=FireTimer<-.080f || Kit.Ammo==Kit.MaxAmmo();
    const bool Continuous=IsLocallyControlled()?HeldTrigger:!Settled;
    FireTimer=VMHandling::AfterShot(FireTimer,Kit.Period()*(Buff>0?.77f:1),Continuous);
    const bool Practice=State->Run.Stage==VM::Base;
    if(!Practice) Kit.Shots++;
    TGuardValue<bool> Fresh(FirstShot,Kit.Ammo==Kit.MaxAmmo());
    const bool OpeningRound=FirstShot && !Practice && VMSurge::Owned(Kit,VMSurge::Sun);
    Kit.Ammo--;
    const bool MagazineEnd=Kit.Ammo==0;
    const bool LastRound=!Kit.Ammo && !Practice && VMSurge::Owned(Kit,VMSurge::Vortex);
    const FVector Start=Origin();
    const bool Piercing=Arm.Family==2 || Arm.Family==4 || (FocusedShot() && Arm.Family!=5);
    const float Strength=Arm.Impact*Kit.Strength();
    const bool Storm=VMPair::Charged(*this);
    auto ContactDamage=[&](int32 I,float Power,bool Weak)
    {
        State->DamageFoe(I,Power,Arm.Element,this,Weak);
        if(Storm && State->Foes[I].HP>0)
        {
            TGuardValue<bool> Secondary(Proc,true);
            State->DamageFoe(I,Power*.4f,VM::Shock,this);
        }
    };
    const float Cone=FMath::DegreesToRadians(ConeDegrees(Scoped));
    if(!Scoped) HipSpread.Fire(Kit.Gun,State->Run.Serial);
    TArray<FVMContact> Contacts;
    Contacts.Reserve(Arm.Lanes>1?3:1);
    const auto& Run=State->Run;
    const bool Aimed=Run.Hold() && Run.Stage==VM::Fight && Run.Countdown<=0 && Run.Charge<1 &&
        VMObjective::Shootable(Run);
    const auto Targets=Aimed?VMObjective::Nodes(State):TArray<VMObjective::FNode>();
    bool Triggered=false;
    int WeakContact=INDEX_NONE;
    VMConversion::FShot Shot;
#if !UE_BUILD_SHIPPING
    // Keep multi-projectile spread paired in automated replays. A local
    // stream isolates the comparison from unrelated effects and menu time.
    static const bool Replay=FParse::Param(FCommandLine::Get(),TEXT("VMEconomy")) ||
        FParse::Param(FCommandLine::Get(),TEXT("VMLinkPilot"));
    FRandomStream Spread;
    if(Replay && State->Test)
        Spread.Initialize(int32(uint32(Run.Seed) ^ (uint32(Kit.Shots)*0x9e3779b9u) ^ (uint32(Run.World)<<24)));
#endif
    for(int32 Lane=0;Lane<Arm.Lanes;Lane++)
    {
        FVector Ray=D;
        if(Lane!=0 || (!Scoped && Arm.Lanes==1))
        {
#if !UE_BUILD_SHIPPING
            if(Replay && State->Test) Ray=Spread.VRandCone(D,Cone);
            else
#endif
                Ray=FMath::VRandCone(D,Cone);
        }
        FVector Normal=FVector::ZeroVector;
        float Wall=State->Trace(Start,Ray,10000,&Normal);
        const VMObjective::FNode* Target=nullptr;
        for(const auto& Node:Targets)
        {
            if(!VMObjective::BlocksShot(Run,Node)) continue;
            const FVector At=VMObjective::Center(Run,Node);
            // Nonblocking props can enclose the camera. Never catch an
            // outbound shot at distance zero while the pilot looks away.
            if(((At-Start)|Ray)<=0) continue;
            const float Hit=VMConversion::Sphere(Start,Ray,At,Node.Radius);
            if(Hit>=Wall) continue;
            Wall=Hit;
            Normal=(Start+Ray*Hit-At).GetSafeNormal(UE_SMALL_NUMBER,-Ray);
            Target=&Node;
        }
        float Limit=Wall;
        int32 Best=INDEX_NONE;
        bool WeakHit=false;
        // Base rounds only trace scenery for cosmetic contacts. Never enter
        // hit resolution, including the explosive launcher's area damage.
        for(int I=0;!Practice && I<State->Foes.Num();I++)
        {
            FVMFoe& F=State->Foes[I];
            if(F.HP<=0 || !State->Puppets.IsValidIndex(I) || !State->Puppets[I].Actor.IsValid()) continue;
            auto& Model=State->Puppets[I].Model;
            float Weak;
            const float Hit=VMConversion::Intersect(F,Model,Start,Ray,Piercing?6:0,Weak);
            if(Hit>=Limit) continue;
            if(Piercing)
            {
                Shot.Record(Lane,I,Hit,Start+Ray*Hit,Weak<Wall);
                if(Contacts.Num()<8)
                {
                    auto& C=Contacts.AddDefaulted_GetRef();
                    C.End=Start+Ray*Hit;
                    C.Normal=-Ray;
                    C.Foe=C.Pierced=true;
                }
                Kit.GunRoll.Affect(F);
                if(Weak<Wall && WeakContact==INDEX_NONE) WeakContact=I;
                ContactDamage(I,Strength,Weak<Wall);
            }
            else {Best=I; Limit=Hit; WeakHit=Weak<Wall;}
        }
        FVector Point=Start+Ray*FMath::Max(0.f,Limit-1.f);
        // Resolve at most one objective per trigger, even with multiple pellets.
        if(Target && Best==INDEX_NONE && !Triggered)
        {
            VMObjective::Strike(this,*Target);
            Triggered=true;
        }
        if(Best!=INDEX_NONE)
        {
            Shot.Record(Lane,Best,Limit,Point,WeakHit);
            const float Range=Arm.Family==1?FMath::Clamp(1.25f-Limit/3400,.38f,1.f):1;
            Kit.GunRoll.Affect(State->Foes[Best]);
            if(WeakHit && WeakContact==INDEX_NONE) WeakContact=Best;
            ContactDamage(Best,Strength*Range*(Arm.Family==5?.42f:1.f),WeakHit);
        }
        const bool HitBody=Best!=INDEX_NONE;
        const bool Contact=HitBody || Wall<10000;
        const bool Reflected=Lane==0 && !Target && Shot.Foe==INDEX_NONE && Kit.Conversion==VMConversion::Bank &&
            VMConversion::Bounce(*this,Ray,Wall,Normal,WeakContact);
        const int32 Blast=FMath::RoundToInt(Kit.GunRoll.Radius()*(Arm.Family==5 && Contact && !Reflected?320:Arm.Family==3 && Lane==0 && HitBody?170:0));
        // Sample up to three pellets as before. Every pellet still deals
        // damage, and piercing shots carry intervening contacts separately.
        if(Lane<3)
        {
            auto& C=Contacts.AddDefaulted_GetRef();
            C.End=Point;
            C.Normal=HitBody?-Ray:Contact?Normal:FVector::ZeroVector;
            C.Foe=HitBody;
            C.Blast=Blast;
        }
        if(Blast && !Practice) State->Burst(Point,Blast,Arm.Family==5?Strength:Strength*.58f,Arm.Element,this,false,true,Kit.GunRoll);
        // A reflected center ray spends the whole volley. Additional pellets
        // must not also hit enemies along the original line of fire.
        if(Reflected) break;
    }
    // Credit one primary contact per trigger, including a killing shot.
    // Splash, burns and the follow-up projectiles never charge a trait.
    if(Shot.Foe!=INDEX_NONE)
        VMWeaponTrait::Record(*this,WeakContact!=INDEX_NONE?WeakContact:Shot.Foe,WeakContact!=INDEX_NONE);
    if(Shot.Foe!=INDEX_NONE) VMLink::Hit(*this,Shot.Foe);
    Shot.Resolve(*this);
    VMRedline::Shot(*this,Shot.Foe!=INDEX_NONE && WeakContact!=INDEX_NONE?WeakContact:Shot.Foe,
        WeakContact!=INDEX_NONE,MagazineEnd);
    if(WeakContact!=INDEX_NONE)
    {
        VMFollow::Try(*this,VMFollow::Eye,WeakContact);
        VMCrown::Use(*this,VMCrown::Eye,WeakContact);
    }
    else if(Shot.Foe!=INDEX_NONE) VMFollow::Try(*this,VMFollow::Shot,Shot.Foe);
    State->Trail(this,Storm?int32(VM::Shock):int32(Arm.Element),State->Run.Serial,Contacts);
#if !UE_BUILD_SHIPPING
    // Compare the tracer and the barrel in the same pose. The next pilot
    // tick can already have moved the remote body away from the shot.
    if(!IsLocallyControlled() && Kit.Shots==1)
    {
        extern void VMCheckObserverTrail(AVMState&,const AVMPilot&);
        VMCheckObserverTrail(*State,*this);
    }
#endif
    // A shotgun blast or piercing shot earns one action, including fatal hits.
    if(WeakContact!=INDEX_NONE)
        VMEchoPower::Fire(*this,VMEchoPower::Weak,State->Puppets[WeakContact].Model.WeakSpot(),WeakContact);
    if(LastRound) for(const FVMContact& C:Contacts)
        if(C.Foe || !C.Normal.IsNearlyZero())
        {
            VMSurge::Trigger(*this,VMSurge::Vortex,C.End);
            break;
        }
    // A single center-line core check per trigger. Bullets still follow their normal trajectory.
    if(!Practice) VMCore::Shoot(*this,Start,D,10000.f);
    // Only a single detonation per pull, even from pellet guns.
    if(OpeningRound) for(const FVMContact& C:Contacts)
        if(C.Foe || !C.Normal.IsNearlyZero())
        {
            VMSurge::Trigger(*this,VMSurge::Sun,C.End);
            break;
        }
}
void AVMPilot::UseSkill(int32 Which,FVector D)
{
    if(!HasAuthority() || Casting() || Swing>0) return;
    const FVector Here=Origin();
    if(Which==2 && Swing<=0)
    {
        const auto& Blade=VMMelee::Stats[Kit.Blade];
        Swing=Blade.Interval;
        VMBlade::Begin(*this,D);
        Reload=0;
        const float Reach=FMath::Clamp(State->Trace(Here,D,240)-3.f,0.f,Blade.Reach);
        FVector Impact=Here+D*Reach-FVector(0,0,38);
        // Keep the contact effect and damage origin above the floor
        // when the player looks down at a short enemy.
        Impact.Z=FMath::Max(Impact.Z,State->Level.Floor(Impact)+8.);
        VMSurge::Trigger(*this,VMSurge::Edge,Impact);
        TGuardValue<EVMSource> SourceScope(DamageSource,EVMSource::Melee);
        TGuardValue<bool> Melee(IsMelee,true);
        VMObjective::Melee(this,D);
        State->Burst(Impact,VMMelee::Radius(Kit),VMMelee::Damage(Kit)*(1+.01f*Kit.EdgePower),Blade.Element,this,false,false,Kit.BladeRoll);
    }
    if(Which==3 && Grenade<=0)
    {
        const int32 I=Kit.Power;
        if(I<0 || I>=int32(UE_ARRAY_COUNT(VM::Powers))) return;
        const bool Thrown=VM::IsGrenade(I);
        const int32 Cue=VMAbility::PowerId(I);
        Reload=0;
        Scoped=Sprinting=false;
        ThrowTime=.55f;
        CastPower=I;
        Grenade=VMOrdnance::Cooldown(I,Kit.PowerRoll,Kit.OrdnanceRate);
        VMRedline::Arm(*this,VMRedline::Rimeburst);
        VMLink::Arm(*this,1);
        VMTalents::Ordnance(*this);
        VMFollow::Try(*this,VMFollow::Ordnance);
        VMCrown::Use(*this,VMCrown::Cast);
        VMAwaken::Fire(*this,VMAwaken::Ordnance);
        VMSurge::Trigger(*this,VMSurge::Meteor,Here);
        if(I==VMOrdnance::Mender)
        {
            State->AbilityCast(this,Cue,Here,State->Run.Serial);
            for(auto* Ally:State->Team())
                VMTalents::Shield(Kit,*Ally,VMOrdnance::Profiles[I].Amount(1.f,Kit.PowerRoll));
            VMCore::Create(*this,I,Here,Kit.Payload,Kit.PowerRoll);
            State->AbilityImpact(this,Cue,Here,0,State->Run.Serial,FVector::UpVector);
            VMEchoPower::Fire(*this,VMEchoPower::Ordnance,Here);
            return;
        }
        float Range=State->Trace(Here,D,1850);
        for(const auto& F:State->Foes) if(F.HP>0)
        {
            // The spell can burst just ahead of its target. A physical
            // grenade must enter the swept volume before its range fuse.
            const FVector Core=F.Pos+FVector(0,0,(F.Type==0?42:100)*F.Size());
            if(Thrown)
            {
                if(VMConversion::Sphere(Here,D,Core,(F.Type==0?42:F.Type==1?64:48)*F.Size())<=Range)
                    Range=FMath::Min(Range,float((Core-Here)|D));
            }
            else Range=FMath::Min(Range,VMConversion::Sphere(Here,D,F.Pos+FVector(0,0,F.Type==0?47:110),91*F.Size()));
        }
        const FVector Point=Here+D*FMath::Max(0.f,Range-(Thrown?2.f:9.f));
        State->AbilityCast(this,Cue,Point,State->Run.Serial);
        VMEchoPower::Fire(*this,VMEchoPower::Ordnance,Point);
        if(Thrown)
        {
            FVector Hand=Here+D*42-GetActorRightVector()*15-FVector(0,0,12);
            if(Range<83 || !State->Clear(Here,Hand)) Hand=Here;
            State->Toss(this,Hand,Point,I,State->Run.Serial);
            return;
        }
        // Keep the cast's original aim and payload through the wind-up.
        PendingRoom=State->Run.Serial;
        PendingSpell=I;
        SpellPoint=Point;
        SpellFactor=Kit.Payload;
        SpellRoll=Kit.PowerRoll;
    }
    if(Which==4 && Skill<=0)
    {
        CastTactical(D);
        if(Skill>0)
        {
            VMRedline::Arm(*this,VMRedline::SkyVolley);
            VMLink::Arm(*this,3);
            VMFollow::Arm(*this);
            VMAwaken::Fire(*this,VMAwaken::Tactical);
            VMEchoPower::Fire(*this,VMEchoPower::Tactical,Here);
            VMBuild::Activate(*this,VMBuild::Class,Here);
            VMSurge::Trigger(*this,VMSurge::Choir,Here);
        }
    }
}

void AVMPilot::ReleaseSpell()
{
    if(!HasAuthority() || PendingSpell==INDEX_NONE || ThrowTime>.315f) return;
    const int32 Id=PendingSpell;
    PendingSpell=INDEX_NONE;
    if(!State || PendingRoom!=State->Run.Serial || Kit.HP<=0 || State->Run.Stage>=VM::Lost) return;
    if(uint32(Id)>=UE_ARRAY_COUNT(VMOrdnance::Profiles) || VM::IsGrenade(Id) || Id==VMOrdnance::Mender) return;
    const auto& Spell=VMOrdnance::Profiles[Id];
    const float Radius=Spell.Radius(SpellFactor,SpellRoll);
    float Damage=Spell.Amount(SpellFactor,SpellRoll);
    // A target already ignited by a teammate or a gun fuels the whole
    // eruption. Read the prior marks before applying any new burning.
    if(Id==11)
        for(const auto& F:State->Foes)
        {
            if(F.HP<=0 || F.Burn<=0 || (F.ElementMarks&3)!=1) continue;
            const FVector Core=F.Pos+FVector(0,0,(F.Type==0?42:100)*F.Size());
            if(FVector::Dist(SpellPoint,Core)>Radius+45*F.Size() || !State->Clear(SpellPoint,Core)) continue;
            Damage*=1.65f;
            break;
        }
    State->AbilityImpact(this,VMAbility::PowerId(Id),SpellPoint,Radius,PendingRoom,State->Level.FloorNormal(SpellPoint));
    TGuardValue<EVMSource> SourceScope(DamageSource,EVMSource::Ordnance);
    State->Burst(SpellPoint,Radius,Damage,VM::PowerElements[Id],this,Id==5 || Id==6,true,SpellRoll);
    VMCore::Create(*this,Id,SpellPoint,SpellFactor,SpellRoll);
}
