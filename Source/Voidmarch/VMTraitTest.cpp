#include "VMTraits.h"
#if !UE_BUILD_SHIPPING
#include "VMGame.h"

namespace VMTraits
{
bool Test(AVMState* S,AVMPilot* P)
{
    if(!S || !P || !S->Test || S->GetNetMode()!=NM_Standalone || P->State!=S || S->Team().Num()!=1) return false;
    TGuardValue<FVMKit> Original(P->Kit,FVMKit());
    TGuardValue<FVMRun> Run(S->Run,S->Run);
    TGuardValue<FVMLevel> Level(S->Level,FVMLevel());
    TGuardValue<TArray<FVMFoe>> Foes(S->Foes,{});
    TGuardValue<float> Volume(P->Volume,0),Mark(P->HitMark,0),Shown(P->ShownDamage,0);
    TGuardValue<float> Reload(P->Reload,0),Energy(P->Energy,1),Buff(P->Buff,0),Guard(P->Guard,0);
    TGuardValue<float> Rush(P->Rush,0),Grenade(P->Grenade,0),Skill(P->Skill,0);
    TGuardValue<bool> Crit(P->Crit,false),Melee(P->IsMelee,false),Proc(P->Proc,false),Shot(P->FirstShot,false);
    S->Run.Stage=VM::Fight;
    S->Level.Solids.Add(FBox(FVector(125,-50,0),FVector(135,50,500)));
    constexpr int32 Count=UE_ARRAY_COUNT(VM::Ops);
    int32 Checks=0,Errors=0;
    TSet<FString> Labels;
    auto& K=P->Kit;
    for(int32 Op=0;Op<Count;++Op)
    {
        auto Check=[&](bool Good,const TCHAR* Label)
        {
            ++Checks;
            if(Good) return;
            ++Errors;
            UE_LOG(LogTemp,Error,TEXT("VM TRAIT FAIL op=%d %s"),Op,Label);
        };
        const FString Label=Description(Op);
        Check(!Labels.Contains(Label) && Label.Contains(TEXT("   /   ")),TEXT("trait label"));
        Labels.Add(Label);
        K=FVMKit();
        K.Op=Op;
        K.HP=20;
        K.Frags=4;
        K.Ammo=1;
        P->Reload=P->Guard=P->Rush=P->Buff=0;
        P->Grenade=P->Skill=5;
        P->Energy=.3f;
        P->FirstShot=P->IsMelee=true;
        S->Foes.Reset();
        S->Foes.SetNum(5);
        auto& F=S->Foes[0];
        F.HP=200;
        F.MaxHP=1000;
        F.Burn=1;
        F.ElementMarks=1;
        auto Strike=[&](){return Hit(*P,F,100,VM::Void,true);};
        Check(Strike()==100,TEXT("default damage"));
        Check(FMath::IsNearlyEqual(Incoming(*P,100),(Op==0 || Op==5 || Op==13)?84.f:100.f,.01f),TEXT("base armor"));
        K.Trait=1;
        Check(Incoming(*P,100)==100,TEXT("no retained armor"));
        // A secondary kill cannot trigger a refund or recovery.
        P->Proc=true;
        Check(Strike()==100,TEXT("secondary damage"));
        F.HP=0;
        Resolve(*P,F,VM::Heat,true,true);
        Check(K.HP==20 && P->Grenade==5 && P->Skill==5 && P->Rush==0,TEXT("secondary trigger"));
        P->Proc=false;
        // Do not simulate actual kills here. They would award campaign progress.
        // Feed lethal outcomes to Resolve and real nonlethal hits to DamageFoe.
        F.HP=200;
        switch(Op)
        {
        case 0:
            Injured(*P);
            Check(P->Buff==1.4f,TEXT("counterfire"));
            P->Buff=4;
            Injured(*P);
            Check(P->Buff==4,TEXT("longer buff"));
            break;
        case 1:
            F.HP=0;
            Resolve(*P,F,VM::Heat,false,false);
            Check(K.HP==20,TEXT("body kill"));
            Resolve(*P,F,VM::Heat,true,false);
            Check(K.HP==20 && K.Barrier==4,TEXT("weak kill"));
            K.HP=0;
            Resolve(*P,F,VM::Heat,true,false);
            Check(!K.HP,TEXT("no self revive"));
            break;
        case 2:
            Check(FMath::IsNearlyEqual(Strike(),116.f,.01f),TEXT("low stamina"));
            P->Energy=.4f;
            Check(Strike()==100,TEXT("stamina threshold"));
            break;
        case 3:
            S->DamageFoe(0,100,VM::Heat,P);
            Check(FMath::IsNearlyEqual(F.HP,59.f,.01f) && P->Grenade==5,TEXT("no heat multiplier"));
            F.HP=0;
            Resolve(*P,F,VM::Heat,false,false);
            Check(P->Grenade==3.75f,TEXT("fire kill"));
            break;
        case 4:
            S->DamageFoe(0,100,VM::Void,P);
            Check(FMath::IsNearlyEqual(F.HP,70.f,.01f) && P->Skill==5,TEXT("void after heat"));
            F.Burn=0;
            Check(Strike()==100,TEXT("no self combo"));
            break;
        case 5:
            Injured(*P);
            Check(P->Guard==.8f,TEXT("guard"));
            K.HP=0;
            P->Guard=0;
            Injured(*P);
            Check(!P->Guard,TEXT("downed"));
            break;
        case 6:
            F.Shield=300;
            S->DamageFoe(0,100,VM::Shock,P);
            Check(FMath::IsNearlyEqual(F.Shield,90.f,.01f) && P->Skill==5,TEXT("standard shock"));
            S->DamageFoe(0,100,VM::Shock,P);
            Check(!F.Shield && P->Skill==3 && P->Grenade==3,TEXT("shield break"));
            break;
        case 7:
            S->DamageFoe(0,20,VM::Cold,P);
            Check(F.Slow==1.45f && !F.RootTime,TEXT("base chill"));
            Resolve(*P,F,VM::Cold,true,false);
            Check(F.RootTime==1 && F.ControlLock==3.5f,TEXT("root"));
            F.RootTime=0;
            Resolve(*P,F,VM::Cold,true,false);
            Check(!F.RootTime,TEXT("root lockout"));
            F.ControlLock=0;
            F.Boss=true;
            Resolve(*P,F,VM::Cold,true,false);
            Check(!F.RootTime,TEXT("boss immunity"));
            break;
        case 8:
            Check(FMath::IsNearlyEqual(Strike(),128.f,.01f),TEXT("exposed"));
            F.Shield=1;
            Check(Strike()==100,TEXT("shield"));
            F.Shield=0;
            F.HP=300;
            Check(Strike()==100,TEXT("execution threshold"));
            break;
        case 9:
            Resolve(*P,F,VM::Heat,false,false);
            Check(P->Rush==1.5f && K.Ammo==1,TEXT("melee"));
            P->IsMelee=false;
            P->Rush=0;
            Resolve(*P,F,VM::Heat,false,false);
            Check(!P->Rush,TEXT("ranged"));
            break;
        case 10:
            F.HP=0;
            for(int32 J=1;J<5;++J)
            {
                auto& Other=S->Foes[J];
                Other.HP=1000;
                Other.Boss=J==2;
                Other.Pos=J==3?FVector(200,0,0):FVector(0,145.*J,0);
            }
            Resolve(*P,F,VM::Toxic,false,false);
            Check(S->Foes[1].Slow==2 && S->Foes[2].Slow==.4f,TEXT("pollen and boss cap"));
            Check(!S->Foes[3].Slow && !S->Foes[4].Slow,TEXT("wall and range"));
            break;
        case 11:
            Check(FMath::IsNearlyEqual(Strike(),128.f,.01f),TEXT("opening weak hit"));
            P->FirstShot=false;
            Check(Strike()==100,TEXT("later rounds"));
            break;
        case 12:
            F.HP=0;
            K.Frags=3;
            Resolve(*P,F,VM::Heat,false,false);
            Check(P->Skill==5,TEXT("third kill"));
            K.Frags=4;
            Resolve(*P,F,VM::Heat,false,false);
            Check(P->Skill==3,TEXT("fourth kill"));
            break;
        case 13:
            P->Reload=1;
            Check(FMath::IsNearlyEqual(Incoming(*P,100),66.f,.01f),TEXT("reload"));
            P->Reload=0;
            Check(Incoming(*P,100)==100,TEXT("ready"));
            break;
        default: Check(false,TEXT("missing passive")); break;
        }
    }
    UE_LOG(LogTemp,Display,TEXT("VM TRAITS operators=%d checks=%d errors=%d"),Count,Checks,Errors);
    return Errors==0;
}
}
#endif
