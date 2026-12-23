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
        for(Id=2;Id<VMAbility::Count;++Id)
        {
            const bool Tactical=Id>=VMAbility::TacticalBase;
            const bool Spell=!Tactical && Id!=7;
            const int32 Op=Tactical?Id-VMAbility::TacticalBase:0;
            const int32 Action=Tactical?4:3;
            const auto Early=VMArmory::SampleAbility(Tactical?Op:Id,Tactical,.31f,Shake);
            const auto Late=VMArmory::SampleAbility(Tactical?Op:Id,Tactical,.52f,Shake);
            const bool Still=Early.Palm.Equals(Late.Palm) && Early.Wrist.Equals(Late.Wrist)
                && Early.Face.Equals(Late.Face) && FMath::IsNearlyEqual(Early.Scale,Late.Scale);
            Check(Early.Scale>0 && Late.Scale>0 && Still==(Shake==0),TEXT("motion setting and readable gesture"));
            K=FVMKit(); K.Op=Op; K.Gun=VM::Ops[Op].Gun; K.Blade=VM::Ops[Op].Blade;
            K.Power=Tactical?7:Id; K.HP=20; K.Ammo=1;
            P->Energy=.25f;
            P->Skill=P->Grenade=P->Buff=P->Guard=P->Reload=0;
            P->WantsScope=P->WantsSprint=false;
            P->Weapon.Build(P->Eye,K.Gun,K.Blade,K.Power,K.Coat);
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
            S->Level.Solids.Reset();
            S->Level.Solids.Add(FBox(Eye+FVector(420,-200,-240),Eye+FVector(425,200,240)));
            const int32 Before=S->AbilityEvents;
            P->Act(1,0,Axis);
            const bool Reloading=P->Reload>0;
            P->Act(Action,0,Axis);
            Check(Reloading && P->Reload==0 &&
                (Tactical?P->TacticalTime>0 && P->ThrowTime==0:P->ThrowTime>0 && P->TacticalTime==0),
                TEXT("cast interrupts reload"));
            Check(Tactical?P->Skill>18 && P->Skill<=19:P->Grenade==(Id==7?18.f:9.f),
                TEXT("ability cooldown"));
            if(Spell)
            {
                // 320 cm to the core, less the 91 cm aim sphere and 9 cm inset.
                Check(P->PendingSpell==Id && P->SpellPoint.Equals(Eye+Axis*220,.15)
                    && P->SpellFactor==1,TEXT("nearest aimed target and power snapshot"));
                K.Payload=2;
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
                if(Id==7 || Op==1 || Op==10)
                    Check(K.HP==(Id==7?76.f:96.f),TEXT("restoration"));
                else if(Op==5 || Op==13) Check(P->Guard==6,TEXT("team guard"));
                else if(Op==2 || Op==9 || Op==11)
                    Check(K.Ammo==K.MaxAmmo() && P->Energy==1 && P->Buff==7,TEXT("boost and refill"));
                else Check(P->Buff==4 && K.DamageDone>0,TEXT("elemental pulse"));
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
                Check(P->PendingSpell==Id && P->ActivePower()==Id && S->AbilityEvents==Before &&
                    K.DamageDone==0 && P->SpellFactor==1,TEXT("no early spell hit"));
            TickPose(.002f); // 236 ms
            if(Spell)
            {
                Check(P->PendingSpell==INDEX_NONE && S->AbilityEvents==Before+1 &&
                    K.DamageDone>0 && S->Foes[1].Shield<5000,TEXT("single delayed spell hit"));
                // The shield must take the original payload, despite the
                // changed kit. The target's damage point is 5 cm below aim.
                constexpr float DamageAtCenter[]={172,136,144,104,85};
                constexpr float Area[]={531,520,572,645,736};
                const float Expected=DamageAtCenter[Id-2]*(1-.35f*FMath::Sqrt(10025.f)/Area[Id-2])*(Id>=5?1.4f:.83f);
                Check(FMath::Abs(K.DamageDone-Expected)<1.f,TEXT("locked payload damage at aimed point"));
                if(Id==2 || Id==4) Check(S->Foes[1].Burn>0,TEXT("heat or venom status"));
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
    const int32 Expected=2*(VMAbility::Count-2);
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
