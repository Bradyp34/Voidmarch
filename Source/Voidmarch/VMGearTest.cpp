#include "VMGame.h"
#include "VMArchive.h"
#include "VMFinds.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "VMReward.h"

#if !UE_BUILD_SHIPPING
bool VMGear::Test(AVMState* S,AVMPilot* P)
{
    if(!S->Test || !S->HasAuthority() || S->GetNetMode()!=NM_Standalone) return false;
    TGuardValue<FVMKit> Original(P->Kit,FVMKit());
    TGuardValue<FVMRun> Run(S->Run,FVMRun());
    TGuardValue<TObjectPtr<UVMProfile>> Save(S->Profile,NewObject<UVMProfile>());
    TGuardValue<TArray<FVMDrop>> Field(S->Drops,{});
    TGuardValue<int32> Serial(S->DropId,0);
    TGuardValue<float> Volume(P->Volume,0),Time(P->MessageTime,0);
    TGuardValue<FString> Notice(P->Notice,{});
    TGuardValue<TArray<FBox>> Solids(S->Level.Solids,{});
    TGuardValue<float> Delay(P->Grenade,5);
    TGuardValue<float> CastWindow(P->FeatTime,0.f);
    auto& R=S->Run;
    int Checks=0,Errors=0;
    auto Check=[&](bool Pass,const TCHAR* What){
        ++Checks;
        if(!Pass){++Errors;UE_LOG(LogTemp,Error,TEXT("VM GEAR FAIL %s"),What);}
    };
    R.Points=7;
    P->Buy(0,2);
    Check(R.Points==7 && !R.HasUnlock(0,2),TEXT("level lock"));
    P->Buy(0,0); P->Buy(0,0); P->Buy(0,1);
    Check(R.Unlocked==15 && R.Points==0 && !R.ClearMask,TEXT("first two purchases and duplicate denial"));
    R.XP=12000; R.ClearMask=63; R.Points=100;
    P->Buy(0,6);
    Check(!R.HasUnlock(0,6) && R.Points==100,TEXT("hidden feat"));
    R.ClearMask=R.Points=R.XP=0;
    R.Stage=VM::Fight; R.Leg=1; R.World=0;
    VMArchive::Restore(R);
    Check(VMArchive::Hidden(R,0,4) && VMArchive::Hidden(R,0,10) &&
        VMArchive::Hidden(R,0,11),TEXT("anonymous roster before challenges"));
    {
        TGuardValue<TArray<FVMFoe>> Enemies(S->Foes,{});
        TGuardValue<int32> Pending(S->Pending,0);
        TGuardValue<FVMRun> TickRun(S->Run,R);
        TGuardValue<FVMKit> TickKit(P->Kit,FVMKit());
        TGuardValue<float> Window(P->FeatTime,6.f);
        R.Remaining=2;
        auto Finish=[&](int32 Mark,bool Boss){
            auto& F=S->Foes.AddDefaulted_GetRef();
            F.HP=F.MaxHP=1;
            F.Shield=0;
            F.Reinforcement=true;
            F.Boss=Boss;
            F.Instigator=P;
            F.ElementMarks=Mark;
            F.Burn=.02f;
            S->Simulate(.03f);
            return F.HP<=0 && F.Burn<=0;
        };
        Check(Finish(1,true) && P->Kit.HeatKills==1 && P->Kit.SkillFeats==1 && P->Kit.Frags==1,
            TEXT("burning boss gives exactly one kill and one active credit"));
        P->Kit.Op=1;
        Check(Finish(2,false) && P->Kit.TraitFeats==1 && P->Kit.HeatKills==1 && P->Kit.Frags==2,
            TEXT("poison death counts toward Mender without renewing the effect"));
    }
    {
        TGuardValue<bool> IsBlade(P->IsMelee,true);
        VMArchive::OnKill(*P,false,VM::Kinetic,false);
        Check(!R.HasUnlock(0,4),TEXT("single melee kill is insufficient"));
        for(int I=1;I<9;++I) VMArchive::OnKill(*P,false,VM::Kinetic,false);
        Check(R.HasUnlock(0,4) && !R.HasUnlock(0,6) && !VMArchive::Proof(R,0,4).IsEmpty(),TEXT("blade challenge with receipt"));
        VMArchive::OnKill(*P,true,VM::Kinetic,false);
    }
    {
        auto& Mode=P->GetCharacterMovement()->MovementMode;
        TGuardValue<TEnumAsByte<EMovementMode>> Falling(Mode,MOVE_Falling);
        for(int I=0;I<4;++I) VMArchive::OnKill(*P,false,VM::Kinetic,true);
        Check(R.HasUnlock(0,10) && !R.HasUnlock(0,9),TEXT("midair kill and missing boss weak spot"));
    }
    R.Route=2;
    for(int I=4;I<11;++I) VMArchive::OnKill(*P,false,VM::Kinetic,true);
    VMArchive::OnKill(*P,true,VM::Kinetic,true);
    P->Buy(0,6);
    Check(R.HasUnlock(0,6) && R.HasUnlock(0,9) && !R.Points && R.Level()==1 && !R.ClearMask,
        TEXT("automatic challenge grants without purchases, levels or planet gates"));
    P->Kit.Frags=40;
    R.Leg=11; R.World=2; R.Route=3; R.VisitVersion=1;
    R.ChoiceBits=1<<18;
    VMArchive::OnClear(*S);
    Check(!R.HasUnlock(0,11),TEXT("final recruit requires Hard"));
    R.ChoiceBits=3<<18;
    P->Kit.Downs=1;
    VMArchive::OnClear(*S);
    Check(!R.HasUnlock(0,11),TEXT("final recruit requires no downs"));
    P->Kit.Downs=0;
    VMArchive::OnClear(*S);
    Check(R.HasUnlock(0,11) && !R.Points && R.Level()==1,TEXT("final challenge unlocks at level one"));
    {
        FVMRun Archive;
        FVMKit Found;
        bool Concealed=true;
        for(int I=0;I<VMArchive::FindCount();++I)
        {
            const auto Entry=VMFinds::Read(Archive,Found,I);
            Concealed&=!Entry.Known && Entry.Name==TEXT("???") && !Entry.Linked;
        }
        Found.SurgeBank=3;
        Check(Concealed && !VMArchive::Observe(Archive,Found) && VMArchive::Hidden(Archive,2,3) &&
            VMArchive::Hidden(Archive,3,1),TEXT("unseen entries and base kit disclose nothing"));
        Check(VMArchive::MayDrop(Archive,1,6) && !VMArchive::MayDrop(Archive,1,23) &&
            VMArchive::MayDrop(Archive,2,3) && !VMArchive::MayDrop(Archive,2,11) &&
            VMArchive::MayDrop(Archive,3,3) && !VMArchive::MayDrop(Archive,3,4),TEXT("field loans respect secret gear"));
        auto Preview=Found;
        VMReward::Apply({VMReward::EKind::Upgrade,4,0,1},Preview);
        Check(VMArchive::Hidden(Archive,5,VMFinds::FirstUpgrade+4),TEXT("preview does not count as a pickup"));
        Found=Preview;
        Found.Power=1; Found.PowerRoll.Level=1; Found.Surges=1; Found.Relics=1;
        Check(VMArchive::Observe(Archive,Found) && !VMArchive::Observe(Archive,Found) &&
            !VMArchive::Hidden(Archive,2,3) && !VMArchive::Hidden(Archive,3,1) &&
            VMFinds::Read(Archive,Found,VMFinds::FirstRelic).Known &&
            VMFinds::Read(Archive,Found,VMFinds::FirstUpgrade+4).Known,TEXT("only acquired finds recorded"));
        const auto Solo=VMFinds::Read(Archive,Found,0);
        Check(Solo.Known && !Solo.Linked && !Solo.Second.Contains(VMSurge::Info(1).Name) &&
            Solo.Third.IsEmpty(),TEXT("undiscovered surge partner and evolution stay anonymous"));
        Found.Surges=2;
        VMArchive::Observe(Archive,Found);
        Check(VMFinds::Read(Archive,Found,0).Linked && VMFinds::Read(Archive,Found,1).Linked &&
            VMArchive::Hidden(Archive,5,2),TEXT("previous finds survive swaps and reveal the matched pair"));
        FVMRun Old;
        Old.Secrets=7; // Original melee, weak spot and final no-downs proofs.
        VMArchive::Restore(Old);
        Check(Old.HasUnlock(0,6) && Old.HasUnlock(0,9) && Old.HasUnlock(0,11) &&
            !Old.HasUnlock(0,4) && !Old.HasUnlock(0,10),TEXT("honor completed legacy operator challenges"));
    }
    R.World=0; R.Mastery=R.TraitMastery=0; R.XP=12000; R.ClearMask=63; R.Points=100;
    P->Kit.SkillFeats=P->Kit.TraitFeats=0;
    R.Stage=VM::Fight; R.Leg=3; R.Route=3; R.VisitVersion=1;
    R.ChoiceBits=3<<2;
    VMArchive::OnClear(*S);
    Check(!R.Mastery && !R.TraitMastery,TEXT("boss survival alone grants neither slot"));
    VMArchive::OnCast(*P);
    for(int I=0;I<10;++I) VMArchive::OnKill(*P,false,VM::Kinetic,false);
    P->FeatTime=0;
    R.ChoiceBits=1<<2;
    VMArchive::OnClear(*S);
    Check(!R.Mastery,TEXT("easy boss cannot earn mastery"));
    R.ChoiceBits=3<<2;
    VMArchive::OnClear(*S);
    Check(S->Profile->Account.Mastery==1 && !S->Profile->Account.TraitMastery &&
        !S->Profile->Account.CanResume,TEXT("active proof saved before claiming a cache without taking a checkpoint"));
    R.Stage=VM::Base;
    int Balance=R.Points;
    VMArchive::Equip(*P,1);
    VMArchive::Equip(*P,0);
    VMArchive::Equip(*P,1);
    Check(P->Kit.Alt==1 && R.Tactics==1 && R.Points==Balance-VMArchive::TacticalCost,TEXT("purchase once and switch freely"));
    Balance=R.Points;
    R.XP=12000;
    VMArchive::Equip(*P,3);
    Check(!P->Kit.Trait && R.Points==Balance,TEXT("level and funds cannot bypass passive challenge"));
    R.Leg=11; R.Stage=VM::Fight;
    {
        TGuardValue<bool> IsBlade(P->IsMelee,true);
        for(int I=0;I<12;++I) VMArchive::OnKill(*P,false,VM::Kinetic,false);
    }
    P->Kit.Downs=1;
    VMArchive::OnClear(*S);
    Check(!R.TraitMastery,TEXT("downed pilot must retry passive"));
    P->Kit.Downs=0;
    VMArchive::OnClear(*S);
    Check(S->Profile->Account.TraitMastery==1 && !S->Profile->Account.Passives &&
        !S->Profile->Account.CanResume,TEXT("passive proof saved before claiming a cache without purchasing"));
    R.Stage=VM::Base;
    Check(R.TraitMastery==1 && R.Mastery==1,TEXT("Vanguard proof belongs to Vanguard alone"));
    VMArchive::Equip(*P,3); VMArchive::Equip(*P,2); VMArchive::Equip(*P,3);
    Check(P->Kit.Alt && P->Kit.Trait && R.Passives==1 && R.Points==Balance-VMArchive::PassiveCost,TEXT("independent slots"));
    R.Stage=VM::Fight;
    FVMRoll Control;
    Control.Level=2; Control.First=418; Control.Second=211;
    Check(!Control.Valid(Ordnance,0),TEXT("reject stats outside the drop tables"));
    Control.First=408; Control.Second=225;
    Check(Control.Valid(Ordnance,0) && !Control.Valid(Ordnance,8) && !Control.Valid(Ordnance,7) &&
        FMath::IsNearlyEqual(Control.Radius(),1.25f),TEXT("radius plus stun only for useful models"));
    FVMFoe TestFoe;
    TestFoe.HP=200; TestFoe.Boss=true;
    Control.Affect(TestFoe);
    Check(FMath::IsNearlyEqual(TestFoe.Freeze,.2f) && TestFoe.ControlLock>6,TEXT("boss stun reduction"));
    Control.First=312;
    Control.Affect(TestFoe);
    Check(!TestFoe.RootTime,TEXT("shared control immunity"));
    TestFoe.ControlLock=0; TestFoe.Freeze=0; TestFoe.Boss=false;
    Control.Affect(TestFoe);
    Check(FMath::IsNearlyEqual(TestFoe.RootTime,1.2f) && !TestFoe.Freeze,TEXT("root without stun"));
    FRandomStream Random(6741),Replay(6741),DropsRng(6811);
    for(auto Slot:{Firearm,Melee,Ordnance})
    {
        const int Count=Slot==Firearm?UE_ARRAY_COUNT(VM::Guns):Slot==Melee?UE_ARRAY_COUNT(VM::Blades):UE_ARRAY_COUNT(VM::Powers);
        for(int Id=0;Id<Count;++Id)
        {
            TSet<int> Pairs;
            for(int Sample=0;Sample<32;++Sample)
            {
                auto Roll=FVMRoll::Make(Random,Slot,Id,1+Sample%8);
                const auto Copy=FVMRoll::Make(Replay,Slot,Id,1+Sample%8);
                Check(Roll==Copy && Roll.Valid(Slot,Id) && Roll.Strength()>1 && !Roll.Stats().IsEmpty(),TEXT("seeded roll"));
                Pairs.Add(Roll.First*1000+Roll.Second);
                Roll.Second=Roll.First;
                Check(!Roll.Valid(Slot,Id),TEXT("invalid pair"));
            }
            Check(Pairs.Num()>8,TEXT("variation on one model"));
        }
        S->Drops.Reset();
        P->Kit=FVMKit();
        FVMDrop Drop;
        if(Slot==Firearm){Drop.Gun=0; Drop.Tier=2;Drop.Ammo=5;}
        else if(Slot==Melee) Drop.Blade=0;
        else Drop.Power=0;
        Drop.Roll=FVMRoll::Make(DropsRng,Slot,0,2);
        Drop.Pos=P->Origin()-FVector(0,0,52);
        Drop.ID=++S->DropId;
        S->Drops.Add(Drop);
        for(int Step=0;Step<3;++Step)
        {
            S->Drops[0].Pos=Drop.Pos;
            S->TryDrop(P,S->Drops[0].ID);
            const FVMRoll& Worn=Slot==Firearm?P->Kit.GunRoll:Slot==Melee?P->Kit.BladeRoll:P->Kit.PowerRoll;
            Check(S->Drops.Num()==1 && Worn==(Step==1?FVMRoll():Drop.Roll) &&
                S->Drops[0].Roll==(Step==1?Drop.Roll:FVMRoll()) && P->Grenade==5,TEXT("same model swap retains rolled stats and cooldown"));
        }
    }
    UE_LOG(LogTemp,Display,TEXT("VM GEAR checks=%d errors=%d"),Checks,Errors);
    return Errors==0;
}
#endif
