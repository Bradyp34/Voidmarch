#include "VMGame.h"
#include "VMArchive.h"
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
    {
        TGuardValue<bool> IsBlade(P->IsMelee,true);
        VMArchive::OnKill(*P,true,VM::Kinetic,false);
    }
    P->Buy(0,6);
    Check(R.HasUnlock(0,6) && R.Points==100-VM::Price(0,6),TEXT("secret purchase"));
    R.Stage=VM::Fight; R.Leg=3; R.Route=3; R.VisitVersion=1;
    R.ChoiceBits=1<<2;
    VMArchive::OnClear(*S);
    Check(!R.Mastery,TEXT("easy boss cannot earn mastery"));
    R.ChoiceBits=3<<2;
    VMArchive::OnClear(*S);
    R.Stage=VM::Base;
    int Balance=R.Points;
    VMArchive::Equip(*P,1);
    VMArchive::Equip(*P,0);
    VMArchive::Equip(*P,1);
    Check(P->Kit.Alt==1 && R.Tactics==1 && R.Points==Balance-VMArchive::TacticalCost,TEXT("purchase once and switch freely"));
    Balance=R.Points;
    R.XP=449;
    VMArchive::Equip(*P,3);
    Check(!P->Kit.Trait && R.Points==Balance,TEXT("passive level lock"));
    R.XP=450;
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
