#include "VMReaction.h"
#if !UE_BUILD_SHIPPING
#include "VMGame.h"
#include "VMReactionPanel.h"

bool VMReaction::TestChain(AVMPilot& P)
{
    if(!P.State || !P.State->Test || P.GetNetMode()!=NM_Standalone) return false;
    auto& S=*P.State;
    TGuardValue<FVMKit> Kit(P.Kit,FVMKit());
    TGuardValue<FVMRun> Run(S.Run,FVMRun());
    TGuardValue<TSharedPtr<VMImpact::FPool>> Original(S.ImpactPool,{});
    TGuardValue<TArray<FVMFoe>> Targets(S.Foes,{});
    TGuardValue<float> Clock(S.RunClock,24.f),Volume(P.Volume,0),Mark(P.HitMark,0),Shown(P.ShownDamage,0),Buff(P.Buff,0);
    TGuardValue<bool> Critical(P.Crit,false),Secondary(P.Proc,false),Coop(P.SharedReaction,false);
    TGuardValue<int32> Last(P.LastReaction,INDEX_NONE),Room(P.ReactionRoom,INDEX_NONE),Bursts(P.ReactionBursts,0);
    TGuardValue<float> Wait(P.NextReaction,0),Notice(P.ReactionNoticeUntil,0);
    S.Run.Stage=VM::Fight;
    S.Run.WaveBand=3;
    S.Run.Countdown=0;
    S.Foes.SetNum(2);
    int Checks=0,Errors=0;
    auto Check=[&](bool Ok,const TCHAR* Why)
    {
        ++Checks;
        if(!Ok){++Errors;UE_LOG(LogTemp,Error,TEXT("VM REACTION WINDOW FAIL %s"),Why);}
    };
    auto Reset=[&]()
    {
        for(int I=0;I<2;++I)
        {
            auto& F=S.Foes[I];
            F=FVMFoe();
            F.HP=F.MaxHP=5000;
            F.Pos=P.Origin()+FVector(600,I*200,0);
        }
        P.NextReaction=0;
        P.LastReaction=INDEX_NONE;
        P.ReactionBursts=0;
    };
    auto& F=S.Foes[0];
    Reset();
    S.Run.WaveBand=0;
    S.DamageFoe(0,1,VM::Heat,&P);
    S.Run.WaveBand=3;
    S.DamageFoe(0,1,VM::Toxic,&P,false,true);
    S.DamageFoe(0,1,VM::Cold,nullptr);
    S.DamageFoe(0,1,VM::Kinetic,&P);
    {TGuardValue<bool> Guard(P.Proc,true); S.DamageFoe(0,1,VM::Heat,&P);}
    Check(F.Primer==INDEX_NONE && !P.ReactionBursts,TEXT("precombat, periodic, world, kinetic and secondary hits"));
    S.DamageFoe(0,1,VM::Heat,&P);
    S.RunClock+=2;
    S.DamageFoe(0,1,VM::Heat,&P);
    S.RunClock+=2;
    S.DamageFoe(0,1,VM::Kinetic,&P);
    Check(F.PrimedBy.Get()==&P && F.Primer==VM::Heat && Remaining(S,F)==1 && !P.ReactionBursts,TEXT("refresh and preserve"));
    S.RunClock+=1;
    S.DamageFoe(0,1,VM::Cold,&P);
    Check(!P.ReactionBursts && F.Primer==VM::Cold,TEXT("expired at boundary"));
    S.DamageFoe(1,1,VM::Heat,&P);
    S.DamageFoe(0,1,VM::Kinetic,&P);
    S.DamageFoe(1,1,VM::Toxic,&P);
    Check(P.LastReaction==Shatter && P.ReactionBursts==1 && F.Primer==INDEX_NONE &&
        S.Foes[1].Primer==VM::Heat,TEXT("one reaction per volley"));
    S.RunClock+=.4f;
    S.DamageFoe(0,1,VM::Cold,&P);
    S.DamageFoe(1,1,VM::Toxic,&P);
    Check(P.LastReaction==Wildfire && P.ReactionBursts==2 && F.Primer==INDEX_NONE,TEXT("per-target cooldown"));
    S.RunClock+=Rest;
    S.DamageFoe(0,1,VM::Void,&P);
    Check(F.Primer==VM::Void && Remaining(S,F)==Window,TEXT("fresh window after lockout"));
    for(int Id=0;Id<Count;++Id)
    {
        Reset();
        Equip(P.Kit,Id);
        const int First=Id==Shatter?1:0;
        const int A=Element(P.Kit,First),B=Element(P.Kit,1-First);
        Check(Match(A,B)==Id && Follow(P.Kit,A)==1-First,TEXT("practice recipe and prompt"));
        S.DamageFoe(0,1,A,&P);
        S.RunClock+=Window-.01f;
        const int Before=P.Kit.DamageDone;
        S.DamageFoe(0,1,B,&P);
        Check(P.Kit.DamageDone>Before+30 && P.LastReaction==Id && P.ReactionBursts==1 &&
            !Remaining(S,F) && !P.SharedReaction && S.Foes[1].Primer==INDEX_NONE,TEXT("last-tick payoff, no chain"));
    }
    S.ReactionFX(&P,&P,Collapse,F.Pos,S.Run.Serial-1);
    Check(P.ReactionBursts==1,TEXT("stale room feedback"));
    for(int I=0;I<int(UE_ARRAY_COUNT(VM::Ops));++I)
        for(int Alt=0;Alt<2;++Alt)
        {
            auto& K=P.Kit;
            K.Op=I;
            K.Alt=Alt;
            K.Gun=VM::Ops[I].Gun;
            K.Blade=VM::Ops[I].Blade;
            K.Power=VM::Ops[I].Power;
            const int Mask=VMReactionPanel::ReadyMask(K);
            for(int Id=0;Id<Count;++Id)
            {
                const VMReactionPanel::FPlan Plan(K,Id);
                bool Ok=Plan.Ready()==bool(Mask&(1<<Id)) && Match(Plan.Types[0],Plan.Types[1])==Id;
                for(int J=0;J<2;++J)
                    if(Plan.Slots[J]>=0)
                        Ok&=Element(K,Plan.Slots[J])==Plan.Types[J] && !VMReactionPanel::Move(P,K,Plan.Slots[J]).IsEmpty();
                Check(Ok,TEXT("starter gear and alternate operator guide"));
            }
        }
    UE_LOG(LogTemp,Display,TEXT("VM REACTION windows=%d errors=%d"),Checks,Errors);
    return Errors==0;
}
#endif
