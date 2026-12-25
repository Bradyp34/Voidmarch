#include "VMGame.h"
#if !UE_BUILD_SHIPPING
#include "VMAbilityPose.h"
#include "Camera/CameraComponent.h"

// This route exits immediately after the test. Drive the real authority and
// both rendered rigs with the world stopped, so no AI ticks alter a fixture.
bool VMAbilityTest(AVMState* S,AVMPilot* P)
{
    if(!S->Test || S->GetNetMode()!=NM_Standalone || S->Run.Stage!=VM::Fight ||
       !P->IsLocallyControlled() || S->Run.Countdown>0) return false;
    TGuardValue<TArray<FVMFoe>> Enemies(S->Foes,{});
    TGuardValue<TArray<FBox>> Walls(S->Level.Solids,{});
    TGuardValue<TArray<FVMDrop>> Loot(S->Drops,{});
    TGuardValue<FVMKit> Original(P->Kit,FVMKit());
    TGuardValue<float> Volume(P->Volume,0),Motion(P->Shake,0);
    TGuardValue<int32> DropId(S->DropId,0);
    const FVector Axis=FVector::ForwardVector;
    int32 Checks=0,Errors=0,Id=0,Samples=0,Peak=0;
    double FirstMax=0,ObserverMax=0;
    auto Check=[&](bool Pass,const TCHAR* Label)
    {
        ++Checks;
        if(Pass) return;
        ++Errors;
        UE_LOG(LogTemp,Error,TEXT("VM ABILITY FAIL id=%d motion=%.1f %s"),Id,P->Shake,Label);
    };
    Check(VMAbility::ValidateAccents(),TEXT("all ability meshes animate within vertex budget"));
    auto TickPose=[&](float Dt)
    {
        P->Drive(Dt);
        P->View(Dt,0,0);
        P->Body.Update(P,Dt);
        const double A=P->Weapon.ContactError(),B=P->Body.ContactError();
        if(!(A<.01 && B<.01)) Check(false,TEXT("support or sleeve contact lost"));
        FirstMax=FMath::Max(FirstMax,A);
        ObserverMax=FMath::Max(ObserverMax,B);
        Peak=FMath::Max(Peak,S->Markers.Num());
        ++Samples;
    };
    auto& K=P->Kit;
    // Both action types must respect the entrance countdown.
    P->ThrowTime=P->TacticalTime=P->Swing=P->Grenade=P->Skill=0;
    {
        TGuardValue<float> Countdown(S->Run.Countdown,1.f);
        K.Power=2;
        P->Act(3,0,Axis);
        P->Act(4,0,Axis);
        Check(!P->Casting() && !P->Skill && !P->Grenade,TEXT("entry gate"));
    }

    const int32 Begin=S->AbilityEvents;
    for(float Shake:{0.f,1.f})
    {
        P->Shake=Shake;
        for(Id=0;Id<VMAbility::Count;++Id)
        {
            const int32 Power=VMAbility::PowerIndex(Id);
            const bool Tactical=!VMAbility::IsPower(Id);
            if(!Tactical) Check(VMAbility::PowerId(Power)==Id,TEXT("inventory to cue round trip"));
            if(VM::IsGrenade(Power))
            {
                const auto Held=VMArmory::SampleAbility(Power,false,.3f,Shake);
                const auto Released=VMArmory::SampleAbility(Power,false,.265f/.55f,Shake);
                Check(Held.Scale>0 && Released.Scale==0 && Released.Palm.Equals(FVector(42,-15,-12),.001),
                    TEXT("throw meets projectile origin without a duplicate prop"));
                continue; // Swept flight and the actual impacts run in VMFlightTest.
            }
            const bool Spell=!Tactical && Id!=7;
            const int32 Op=Tactical?Id-VMAbility::TacticalBase:0;
            const int32 Action=Tactical?4:3;
            const auto Early=VMArmory::SampleAbility(Tactical?Op:Power,Tactical,.31f,Shake);
            const auto Late=VMArmory::SampleAbility(Tactical?Op:Power,Tactical,.52f,Shake);
            const bool Still=Early.Palm.Equals(Late.Palm) && Early.Wrist.Equals(Late.Wrist)
                && Early.Face.Equals(Late.Face) && FMath::IsNearlyEqual(Early.Scale,Late.Scale);
            Check(Early.Scale>0 && Late.Scale>0 && Still==(Shake==0),TEXT("motion setting and readable gesture"));
            K=FVMKit(); K.Op=Op; K.Gun=VM::Ops[Op].Gun; K.Blade=VM::Ops[Op].Blade;
            K.Power=Tactical?7:Power; K.HP=20; K.Ammo=1;
            if(Power==10)
            {
                K.PowerRoll.Level=2;
                K.PowerRoll.First=VMGear::Radius*100+20;
                K.PowerRoll.Second=VMGear::Cooldown*100+10;
            }
            if(Power==7 && Shake>0)
            {
                K.PowerRoll.Level=3;
                K.PowerRoll.First=VMGear::Power*100+10;
                K.PowerRoll.Second=VMGear::Cooldown*100+20;
            }
            P->Energy=.25f;
            P->Skill=P->Grenade=P->Buff=P->Guard=P->Reload=P->Rush=0;
            P->WantsScope=P->WantsSprint=false;
            P->Weapon.Build(P->Eye,K.Gun,K.Blade,K.Power,K.Coat,Op);
            TickPose(.016f);
            const FVector Eye=P->Origin();
            // Put the farther target first. A wall between the targets must
            // prevent splash from reaching it, even within the blast radius.
            S->Foes.Reset();
            for(double Distance:{640.,320.})
            {
                auto& F=S->Foes.AddDefaulted_GetRef();
                F.Pos=Eye+FVector(Distance,0,-47);
                F.HP=F.MaxHP=1000;
                F.Shield=F.MaxShield=5000;
            }
            if(Op==6)
            {
                FVMFoe Link=S->Foes[1];
                Link.Pos=Eye+FVector(200,128,-47);
                S->Foes.Add(Link);
            }
            if(Op==2 || Op==4) P->Grenade=9;
            if(Power==11 && Shake>0)
            {
                S->Foes[1].Burn=2;
                S->Foes[1].ElementMarks=1;
            }
            S->Level.Solids.Reset();
            S->Level.Solids.Add(FBox(Eye+FVector(420,-200,-240),Eye+FVector(425,200,240)));
            const int32 Before=S->AbilityEvents;
            P->Act(1,0,Axis);
            const bool Reloading=P->Reload>0;
            P->Act(Action,0,Axis);
            Check(Reloading && P->Reload==0 &&
                (Tactical?P->TacticalTime>0 && P->ThrowTime==0:P->ThrowTime>0 && P->TacticalTime==0),
                TEXT("cast interrupts reload"));
            Check(Tactical?P->Skill>18 && P->Skill<=19:
                FMath::IsNearlyEqual(P->Grenade,Power==7?(Shake>0?14.4f:18.f):Power==10?8.1f:9.f,.001f),
                TEXT("ability cooldown"));
            if(Spell)
            {
                // 320 cm to the core, less the 91 cm aim sphere and 9 cm inset.
                Check(P->PendingSpell==Power && P->SpellPoint.Equals(Eye+Axis*220,.15)
                    && P->SpellFactor==1 && P->SpellRoll==K.PowerRoll,TEXT("nearest aimed target and power snapshot"));
                K.Payload=2;
                K.PowerRoll=FVMRoll();
                if(Id==2)
                {
                    S->Drops.Reset();
                    FVMDrop Swap; Swap.Power=0;
                    S->AddDrop(Swap,P->GetActorLocation());
                    if(S->Drops.Num()) P->Act(9,S->Drops.Last().ID,Axis);
                    Check(K.Power==0 && P->ActivePower()==Id,TEXT("power pickup keeps active spell"));
                }
            }
            else
            {
                Check(S->AbilityEvents==Before+1,TEXT("immediate support or tactical impact"));
                const auto& Target=S->Foes[1];
                const bool Hit=Target.Shield<5000;
                if(Id==7) Check(K.HP==20 && FMath::IsNearlyEqual(K.Barrier,Shake>0?36.f*1.27f*1.1f:36.f,.001f),
                    TEXT("shield uses level and power bonus"));
                else switch(Op)
                {
                case 0: Check(Hit && Target.RecoilTravel.X>0 && Target.Freeze>0,TEXT("breach stagger")); break;
                case 1: Check(K.HP==20 && K.Barrier==50 && !Hit,TEXT("barrier pulse")); break;
                case 2: Check(K.Ammo==K.MaxAmmo() && P->Energy==1 && !P->Grenade && P->Buff==7,TEXT("quick cycle")); break;
                case 3: Check(Hit && Target.Burn>0 && P->Buff==5,TEXT("ignition rush")); break;
                case 4: Check(Hit && P->Grenade==7.5f && P->CuePoint.Equals(Eye+Axis*311,1.),TEXT("aimed rift and refund")); break;
                case 5: Check(!Hit && P->Guard==6,TEXT("shield field")); break;
                case 6: Check(Hit && S->Foes[2].Shield<Target.Shield,TEXT("chain damage decays with each hop")); break;
                case 7: Check(Hit && Target.Slow==2.8f && P->CuePoint.Equals(Eye+Axis*311,1.),TEXT("aimed ice storm")); break;
                case 8: Check(Hit && P->Guard==1.8f && Target.Pos.X<Eye.X+320,TEXT("pull and guard")); break;
                case 9: Check(Hit && P->Buff==4 && P->CuePoint.Equals(Eye+Axis*311,1.),TEXT("surge strike")); break;
                case 10: Check(Hit && Target.Burn>0 && K.HP==20 && K.Barrier==44,TEXT("toxic shield field")); break;
                case 11:
                    Check(!P->FocusedShot() && P->Buff==8 && K.Ammo==K.MaxAmmo(),TEXT("focus refill"));
                    P->Scoped=true;
                    Check(P->FocusedShot(),TEXT("scoped focus"));
                    P->Scoped=false;
                    break;
                case 12: Check(Hit && Target.Freeze==2.25f,TEXT("freeze pulse")); break;
                case 13: Check(Hit && P->Guard==3,TEXT("iron tide")); break;
                default: Check(false,TEXT("unexpected tactical")); break;
                }
                if(Tactical) P->Grenade=0;
            }

            // Try the other action while its own cooldown is clear.
            P->Act(Tactical?3:4,0,Axis);
            P->Act(2,0,Axis);
            P->Act(1,0,Axis);
            Check(P->Swing==0 && P->Reload==0 && (Tactical?P->ThrowTime==0:P->TacticalTime==0),
                TEXT("exclusive support hand"));
            for(int I=0;I<14;++I) TickPose(.016f);
            TickPose(.010f); // 234 ms
            if(Spell)
                Check(P->PendingSpell==Power && P->ActivePower()==Power && S->AbilityEvents==Before &&
                    K.DamageDone==0 && P->SpellFactor==1,TEXT("no early spell hit"));
            TickPose(.002f); // 236 ms
            if(Spell)
            {
                Check(P->PendingSpell==INDEX_NONE && S->AbilityEvents==Before+1 &&
                    K.DamageDone>0 && S->Foes[1].Shield<5000,TEXT("single delayed spell hit"));
                // The shield must take the original payload, despite the
                // changed kit. The target's damage point is 5 cm below aim.
                constexpr float DamageAtCenter[]={0,0,172,136,144,104,85,0,0,0,292,124};
                constexpr float Area[]={0,0,531,520,572,645,736,0,0,0,260*1.2f,630};
                const float Factor=Power==10?2.1f*1.18f:Power==5 || Power==6?1.4f:
                    Power==11 && Shake>0?.83f*1.65f:.83f;
                const float Expected=DamageAtCenter[Power]*(1-.35f*FMath::Sqrt(10025.f)/Area[Power])*Factor;
                Check(FMath::Abs(K.DamageDone-Expected)<1.f,TEXT("locked payload damage at aimed point"));
                if(Power==2 || Power==4 || Power==11) Check(S->Foes[1].Burn>0,TEXT("heat or venom status"));
                else if(Power==10) Check(K.DamageDone>550,TEXT("lance breaks shields"));
                else Check(S->Foes[1].Slow>0,TEXT("cold or void status"));
            }
            Check(S->Foes[0].Shield==5000,TEXT("cover blocks splash"));
            const int32 Damage=K.DamageDone;
            for(int I=0;I<27;++I) TickPose(.016f);
            Check(!P->Casting() && P->ActivePower()==K.Power,TEXT("release support hand and pickup"));
            P->Act(Action,0,Axis);
            P->ReleaseSpell();
            Check(!P->Casting() && K.DamageDone==Damage && S->AbilityEvents==Before+1 &&
                (S->AbilityMask & (1<<Id))!=0,TEXT("cooldown and duplicate impact lock"));
            Check(S->Markers.Num()>0 && S->Markers.Num()<=12 && S->Markers.Last().Id==Id &&
                S->Markers.Last().Actor.IsValid() && P->CueId==Id,TEXT("correct marker and cue within budget"));
        }
    }
    const int32 Expected=2*(VMAbility::Count-4);
    const int32 Hits=S->AbilityEvents-Begin;
    Check(Hits==Expected && Peak>0 && Peak<=12,TEXT("full impact coverage and bounded markers"));

    // A delayed action cannot cross into another room or survive the caster.
    Id=2;
    for(int32 Scenario=0;Scenario<2;++Scenario)
    {
        K.Power=Id; K.HP=55;
        P->Grenade=0;
        P->Act(3,0,Axis);
        const bool Pending=P->PendingSpell==Id;
        if(Scenario==0) P->PendingRoom=S->Run.Serial-1;
        else K.HP=0;
        P->Drive(.6f);
        Check(Pending && P->PendingSpell==INDEX_NONE && S->AbilityEvents==Begin+Expected,
            Scenario?TEXT("downed caster cancels spell"):TEXT("stale room cancels spell"));
    }
    for(int I=0;I<120;++I) VMAbility::Advance(S,1.f/60.f);
    Check(S->Markers.IsEmpty(),TEXT("expired markers reclaimed"));
    UE_LOG(LogTemp,Display,TEXT("VM ABILITY checks=%d errors=%d impacts=%d samples=%d first_cm=%.6f observer_cm=%.6f peak_markers=%d"),
        Checks,Errors,Hits,Samples,FirstMax,ObserverMax,Peak);
    return Errors==0;
}
#endif // !UE_BUILD_SHIPPING
