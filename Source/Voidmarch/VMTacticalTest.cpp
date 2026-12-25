#include "VMTactics.h"
#if !UE_BUILD_SHIPPING
#include "VMGame.h"

namespace VMTactics
{
// Drive the real authority, with the same models and cue path as the
// selected loadout. The encounter resumes with its previous state.
bool Test(AVMState* S,AVMPilot* P)
{
    if(!S || !P || !S->Test || !S->HasAuthority() || S->GetNetMode()!=NM_Standalone ||
        P->State!=S || !P->IsLocallyControlled() || S->Team().Num()!=1) return false;
    TGuardValue<FVMKit> Original(P->Kit,FVMKit());
    TGuardValue<FVMRun> Run(S->Run,S->Run);
    TGuardValue<FVMLevel> Level(S->Level,FVMLevel());
    TGuardValue<TArray<FVMFoe>> Enemies(S->Foes,{});
    TGuardValue<TArray<FVMEffect>> Effects(S->Effects,{});
    TGuardValue<TArray<VMAbility::FMarker>> Markers(S->Markers,{});
    TGuardValue<int32> Events(S->AbilityEvents,0),Mask(S->AbilityMask,0),Cue(P->CueId,INDEX_NONE);
    TGuardValue<FVector> Point(P->CuePoint,FVector::ZeroVector);
    TGuardValue<float> CueTime(P->CueTime,0),Volume(P->Volume,0),Mark(P->HitMark,0),Shown(P->ShownDamage,0);
    TGuardValue<float> Reload(P->Reload,0),Cast(P->TacticalTime,0),Throw(P->ThrowTime,0),Swing(P->Swing,0);
    TGuardValue<float> Energy(P->Energy,1),Buff(P->Buff,0),Guard(P->Guard,0),Rush(P->Rush,0),Grenade(P->Grenade,0),Skill(P->Skill,0);
    TGuardValue<bool> Crit(P->Crit,false),Scope(P->Scoped,false),Sprint(P->Sprinting,false);
    TGuardValue<bool> Melee(P->IsMelee,false),Proc(P->Proc,false),Shot(P->FirstShot,false);
    S->Run.Stage=VM::Fight;
    S->Run.Leg=4;
    S->Run.Countdown=0;
    const FVector Eye=P->Origin(),Axis=FVector::ForwardVector;
    S->Level.Solids.Add(FBox(Eye+FVector(470,-480,-380),Eye+FVector(475,480,380)));
    int32 Checks=0,Errors=0;
    constexpr int32 Count=UE_ARRAY_COUNT(VM::Ops);
    TSet<FString> Names;
    int32 Used=0;
    for(int32 Op=0;Op<Count;++Op)
    {
        auto Check=[&](bool Good,const TCHAR* Label)
        {
            ++Checks;
            if(Good) return;
            UE_LOG(LogTemp,Error,TEXT("VM ALTERNATE FAIL op=%d %s"),Op,Label);
            ++Errors;
        };
        const int32 Style=Visual(Op);
        Check(Style>=0 && Style<Count && Style!=Op && !(Used&(1<<Style)),TEXT("gesture selection"));
        if(Style>=0 && Style<Count) Used|=1<<Style;
        const FString Title=Name(Op);
        Check(!Names.Contains(Title) && !Title.IsEmpty() && Title!=VM::Ops[Op].Skill &&
            FCString::Strlen(Description(Op))>20,TEXT("slot text"));
        Names.Add(Title);
        auto& K=P->Kit;
        K=FVMKit();
        K.Op=Op;
        K.Alt=1;
        K.Gun=VM::Ops[Op].Gun;
        K.Ammo=1;
        K.HP=20;
        P->TacticalTime=P->Skill=P->Buff=P->Guard=P->Rush=0;
        P->Grenade=9;
        P->Reload=.9f;
        P->Energy=.1f;
        P->Scoped=true;
        S->Foes.Reset();
        // The first two are lined up. A third is behind the slab.
        // A fourth is behind the pilot to distinguish cones from novas.
        for(double Distance:{320.,420.,545.,-260.})
        {
            auto& F=S->Foes.AddDefaulted_GetRef();
            F.Pos=Eye+Axis*Distance-FVector(0,0,42);
            F.HP=F.MaxHP=5000;
        }
        auto& A=S->Foes[0];
        auto& B=S->Foes[1];
        auto& Hidden=S->Foes[2];
        auto& Rear=S->Foes[3];
        if(Op==3){B.Burn=1; B.ElementMarks=1;}
        if(Op==5){B.Boss=true; A.Attack=B.Attack=.4f;}
        if(Op==6) B.Shield=B.MaxShield=5000;
        if(Op==7){B.Boss=true; B.Slow=1; Rear.Slow=1;}
        if(Op==9){K.Path=0; K.Rank=2; Rear.Pos.X=Eye.X-555;}
        if(Op==11) A.HP=1500;
        if(Op==12){K.Path=1; K.Rank=2; Rear.Pos.X=Eye.X-855;}
        const int32 Before=S->AbilityEvents;
        P->Act(4,0,Axis);
        Check(P->Reload==0 && !P->Scoped && P->TacticalTime>0 && P->Skill>0 &&
            S->AbilityEvents==Before+1 && P->CueId==VMAbility::TacticalBase+Style,TEXT("cast and cue"));
        Check(Hidden.HP==5000 && !Hidden.Burn && !Hidden.Slow && !Hidden.Freeze,TEXT("cover"));
        switch(Op)
        {
        case 0: Check(P->Guard==2 && K.Ammo==1+(K.MaxAmmo()+1)/2 && A.HP==5000,TEXT("squad resupply")); break;
        case 1: Check(K.HP==20 && K.Barrier==32 && A.Burn>0 && B.Burn>0 && Rear.HP==5000,TEXT("harvest two hits")); break;
        case 2: Check(P->Rush==6 && P->Energy==1 && A.Slow>0 && K.Ammo==1 && P->Grenade==9,TEXT("escape")); break;
        case 3: Check(FMath::IsNearlyEqual(A.HP-B.HP,185.f,.01f) && A.Burn>0,TEXT("burning target only")); break;
        case 4: Check(A.Slow>=1.6f && B.Slow>=1.6f && Rear.HP==5000 && K.Ammo>1,TEXT("void cone")); break;
        case 5: Check(A.RecoilTravel.X>0 && A.Attack==0 && B.RecoilTravel.IsZero() && B.Attack==.4f &&
            P->Guard==2 && Rear.HP==5000,TEXT("shield bash spares boss tells")); break;
        case 6: Check(A.HP==4742 && B.Shield==3194 && Rear.HP==5000,TEXT("piercing and shield multiplier")); break;
        case 7: Check(A.Freeze==0 && B.Freeze==.25f && Rear.Freeze==1.6f &&
            A.HP==4830 && B.HP==4660,TEXT("chill prerequisite and boss cap")); break;
        case 8: Check(K.HP==20 && K.Barrier==24 && A.HP<5000 && Rear.HP==5000,TEXT("void drain")); break;
        case 9: Check(A.Burn>0 && Rear.Burn>0 && !P->IsMelee,TEXT("wide melee sweep")); break;
        case 10: Check(K.HP==20 && K.Barrier==58 && P->Guard==2 && A.HP==5000,TEXT("wounded protection")); break;
        case 11: Check(A.HP==704 && B.HP==5000 && Rear.HP==5000,TEXT("execute first target only")); break;
        case 12: Check(P->Grenade==6 && Rear.HP<5000 && A.Freeze==0,TEXT("whiteout radius and recharge")); break;
        case 13: Check(P->Guard==4 && P->Buff==6 && K.Ammo==1,TEXT("low magazine")); break;
        default: Check(false,TEXT("missing alternate")); break;
        }

        const int32 Damage=K.DamageDone;
        P->TacticalTime=0;
        K.Alt=0;
        P->Act(4,0,Axis);
        K.Alt=1;
        P->Act(4,0,Axis);
        Check(S->AbilityEvents==Before+1 && K.DamageDone==Damage,TEXT("shared cooldown"));
        P->Skill=0;
        K.HP=0;
        P->Act(4,0,Axis);
        Check(S->AbilityEvents==Before+1 && !P->TacticalTime && !K.HP,TEXT("downed casters"));
        for(auto& FX:S->Effects) if(auto* Actor=FX.Actor.Get()) Actor->Destroy();
        for(auto& M:S->Markers) if(auto* Actor=M.Actor.Get()) Actor->Destroy();
        S->Effects.Reset();
        S->Markers.Reset();
    }
    UE_LOG(LogTemp,Display,TEXT("VM ALTERNATES operators=%d checks=%d errors=%d"),Count,Checks,Errors);
    return Errors==0;
}
}
#endif
