#include "VMFollow.h"
#if !UE_BUILD_SHIPPING
#include "VMGame.h"
#include "VMCrown.h"
#include "VMTalents.h"

bool VMFollow::Test(AVMPilot& P)
{
    if(!P.State || !P.State->Test || P.GetNetMode()!=NM_Standalone) return false;
    AVMState& S=*P.State;
    TGuardValue<FVMKit> Kit(P.Kit,FVMKit());
    TGuardValue<FVMFollow> Pending(P.Follow,FVMFollow());
    TGuardValue<FVMRun> Run(S.Run,FVMRun());
    TGuardValue<TArray<FVMFoe>> Foes(S.Foes,{});
    TGuardValue<TSharedPtr<VMImpact::FPool>> Pool(S.ImpactPool,{});
    TGuardValue<TArray<FVMEffect>> Effects(S.Effects,{});
    TGuardValue<float> Clock(S.RunClock,22),Gain(P.Volume,0),Flash(P.FollowFlash,0),Guard(P.Guard,0),Buff(P.Buff,0);
    TGuardValue<float> AmmoTimer(P.Grenade,0),Active(P.Skill,0),Energy(P.Energy,1),DashTime(P.DashCooldown,0),Speed(P.Rush,0);
    TGuardValue<float> Hit(P.HitMark,0),Damage(P.ShownDamage,0);
    TGuardValue<int32> CountFX(P.FollowBursts,0),Last(P.FollowReceipt,INDEX_NONE),LastRoom(P.FollowRoom,INDEX_NONE);
    TGuardValue<int32> ReceiptChoice(P.FollowChoice,0),ReceiptRank(P.FollowRank,0);
    TGuardValue<bool> Proc(P.Proc,false),Crit(P.Crit,false);
    S.Run.Stage=VM::Fight;
    S.Run.World=0;
    S.Run.Leg=5;
    S.Run.Countdown=0;
    S.Run.WaveBand=3;
    S.Foes.SetNum(1);
    auto& F=S.Foes[0];
    F.HP=F.MaxHP=100000;
    F.Pos=P.Origin()+FVector(220,0,-42);
    auto& K=P.Kit;
    int Checks=0,Errors=0;
    auto Check=[&](bool Ok,const TCHAR* Label)
    {
        ++Checks;
        if(!Ok){++Errors; UE_LOG(LogTemp,Error,TEXT("VM FOLLOW WINDOW FAIL %s op=%d path=%d"),Label,K.Op,K.Path);}
    };
    Arm(P);
    Check(!Remaining(P) && P.Follow.Id==INDEX_NONE,TEXT("no path"));
    K.Path=0;K.Rank=1;
    S.Run.WaveBand=0;
    Arm(P);
    S.Run.WaveBand=3;
    Check(!Remaining(P),TEXT("no precombat cast"));
    for(int Id=0;Id<Count;++Id)
        for(int Alt=0;Alt<2;++Alt)
        {
            K.Op=Id/2;K.Path=Id%2;K.Rank=Alt?3:1;K.Alt=Alt;
            K.Power=VM::Ops[K.Op].Power;
            K.Gun=VM::Ops[K.Op].Gun;
            K.HP=K.MaxHP();
            P.Grenade=18;
            const auto Need=Info(Id).Action;
            const bool Contact=Need==Shot || Need==Eye || Need==Melee;
            const int Before=P.FollowBursts;
            Arm(P);
            Check(Remaining(P)==Window && P.Follow.Id==Id && IdFor(K)==Id &&
                !Start(P).IsEmpty() && !Step(P,Id).IsEmpty() && (Need!=Ordnance || P.Grenade<=2.f),TEXT("path, prompt and cooldown"));
            S.RunClock+=1.f;
            Try(P,Need==Dash?Reload:Dash);
            if(Contact) Try(P,Need,INDEX_NONE);
            if(Need==Eye) Try(P,Shot,0);
            {TGuardValue<bool> Chain(P.Proc,true);Try(P,Need,0);}
            Check(Remaining(P)==Window-1 && P.FollowBursts==Before,TEXT("wrong move, miss and secondary hit"));
            S.RunClock=P.Follow.Until;
            Try(P,Need,0);
            Check(!Remaining(P) && P.FollowBursts==Before,TEXT("expire exactly at deadline"));
            Arm(P);
            ++S.Run.Serial;
            Try(P,Need,0);
            S.FollowFX(&P,Id,P.Origin(),S.Run.Serial-1,K.Evolution,K.Rank);
            Check(!Remaining(P) && P.FollowBursts==Before,TEXT("old room and stale receipt"));
            Arm(P);
            K.HP=0;
            Try(P,Need,0);
            Check(!Remaining(P) && P.FollowBursts==Before,TEXT("downed"));
            K.HP=K.MaxHP();
            Arm(P);
            S.RunClock=P.Follow.Until-.01f;
            Try(P,Alt && Need==Shot?Eye:Need,Contact?0:INDEX_NONE);
            Try(P,Need,Contact?0:INDEX_NONE);
            Check(!Remaining(P) && P.FollowBursts==Before+1 && P.FollowReceipt==Id && P.FollowRoom==S.Run.Serial,TEXT("once before deadline"));
        }
    for(int Move:{10,24})
    {
        P.DashCooldown=2;
        S.FollowFX(&P,Move,P.Origin(),S.Run.Serial,1,3);
        Check(P.DashCooldown==2,TEXT("attack branch preserves spent dash"));
        S.FollowFX(&P,Move,P.Origin(),S.Run.Serial,2,3);
        Check(!P.DashCooldown && P.FollowChoice==2 && P.FollowRank==3,TEXT("evolved dash refunds prediction"));
    }
    for(auto& FX:S.Effects) if(auto* Actor=FX.Actor.Get()) Actor->Destroy();
    UE_LOG(LogTemp,Display,TEXT("VM FOLLOW windows=%d paths=%d errors=%d"),Checks,Count,Errors);
    return !Errors;
}
void VMFollow::NetCheck(AVMState& S,AVMPilot& Captain,AVMPilot& Guest)
{
    enum EStage { Setup,Cast,AwaitPrompt,AwaitFinish,Done };
    struct FCheck {TWeakObjectPtr<AVMState> World; EStage Stage=Setup;};
    static FCheck T;
    if(T.World.Get()!=&S){T=FCheck();T.World=&S;}
    if(T.Stage==Done){VMCrown::NetCheck(S,Captain,Guest);return;}
    const bool Host=S.HasAuthority();
    const auto* Peer=Host?TEXT("host"):TEXT("guest");
    auto Fail=[&](const TCHAR* Why)
    {
        UE_LOG(LogTemp,Error,TEXT("VM FOLLOW FAIL %s %s stage=%d"),Peer,Why,int(T.Stage));
        T.Stage=Done;
    };
    if(T.Stage==Setup)
    {
        if(Host)
        {
            Captain.Kit.Op=Captain.Kit.Path=0;
            Captain.Kit.Rank=1;
            Captain.Kit.Evolution=0;
            Guest.Kit.Op=2;
            Guest.Kit.Path=1;
            Guest.Kit.Rank=3;
            Guest.Kit.Evolution=2;
            Guest.Kit.Power=7;
            Guest.Kit.PowerRoll=FVMRoll();
            Guest.Kit.Alt=Guest.Kit.OrdnanceRate=0;
            Guest.Kit.Surges=Guest.Kit.Echoes=0;
            Guest.Skill=Guest.Swing=Guest.Reload=Guest.Grenade=0;
            Arm(Captain);
            Guest.ForceNetUpdate();
            S.FollowFX(&Guest,5,Guest.Origin(),S.Run.Serial-1,2,3);
        }
        T.Stage=Cast;
    }
    if(!Host && (Captain.Follow.Id!=INDEX_NONE || Captain.Follow.Until!=0)) return Fail(TEXT("captain timer leaked"));
    if(T.Stage==Cast)
    {
        if(IdFor(Captain.Kit)!=0 || IdFor(Guest.Kit)!=5 || Guest.Kit.Power!=7 || Guest.Kit.Evolution!=2 || Guest.Kit.Rank!=3) return;
        if(!Host) Guest.Act(4,0,Guest.GetControlRotation().Vector());
        T.Stage=AwaitPrompt;
        return;
    }
    if(T.Stage==AwaitPrompt)
    {
        if(Guest.FollowBursts) return Fail(TEXT("burst before follow-up"));
        // The server can verify the window as soon as the cast arms it.
        // Only the guest needs to wait for free hands. Its input can arrive
        // before the server's next test tick after the cast animation ends.
        if(Guest.Follow.Id!=5 || Remaining(Guest)<=0 || (!Host && Guest.Casting())) return;
        if(Host && Remaining(Captain)<=0) return Fail(TEXT("captain lost melee prompt"));
        UE_LOG(LogTemp,Display,TEXT("VM FOLLOW ARM %s guest=Crosswind ownerOnly=1"),Peer);
        if(!Host) Guest.Act(3,0,Guest.GetControlRotation().Vector());
        T.Stage=AwaitFinish;
        return;
    }
    if(Guest.FollowBursts<1 || Guest.Follow.Id>=0 || Guest.Grenade<=0) return;
    if(Guest.FollowBursts!=1 || Captain.FollowBursts || Guest.FollowReceipt!=5 ||
        Guest.FollowRoom!=S.Run.Serial || Guest.FollowChoice!=2 || Guest.FollowRank!=3 ||
        Guest.Kit.Evolution!=2 || Captain.Kit.Evolution || Guest.Grenade>12.1f || (Host && Remaining(Captain)<=0))
        return Fail(TEXT("wrong payoff or owner"));
    UE_LOG(LogTemp,Display,TEXT("VM FOLLOW PASS %s room=%d guest=Crosswind bursts=0/1 private=1 evolution=2 rank=3"),Peer,S.Run.Serial);
    T.Stage=Done;
}
#endif
