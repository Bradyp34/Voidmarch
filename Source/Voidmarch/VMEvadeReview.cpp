#include "VMEvadeReview.h"
#if !UE_BUILD_SHIPPING
#include "VMGame.h"
#include "VMEvade.h"
#include "VMMove.h"
#include "VMNav.h"
#include "GameFramework/PlayerController.h"
#include "UnrealClient.h"

void VMEvade::Review(AVMState& S,AVMPilot& P,APlayerController& PC,int Step,bool Snaps)
{
    static int Errors=0,Seen=0,Impact=0;
    static FVector Takeoff;
    constexpr int Count=UE_ARRAY_COUNT(VM::Ops),Period=73,Dash=39;
    const int Trial=(Step-1)/Period,Beat=(Step-1)%Period;
    const bool Stationary=Trial==Count,InLane=Trial==Count+1,Early=Trial==Count+2,Cover=Trial==Count+3;
    const int Op=Trial<Count?Trial:0;
    const bool Ads=(Op%2)!=0;
    auto Check=[&](bool Pass,const TCHAR* Name)
    {
        if(Pass) return;
        ++Errors;
        UE_LOG(LogTemp,Error,TEXT("VM FAIL evade trial=%d beat=%d %s"),Trial,Beat,Name);
    };
    if(Trial>=Count+4)
    {
        Check(Seen==((1<<Count)-1),TEXT("each operator earned a counter"));
        UE_LOG(LogTemp,Display,TEXT("VM EVADE REVIEW operators=%d controls=4 errors=%d"),Count,Errors);
        S.Test=false;
        FPlatformMisc::RequestExitWithStatus(false,Errors?3:0);
        return;
    }
    auto& R=S.Run;
    auto& K=P.Kit;
    const float Side=Op%4<2?1.f:-1.f;
    if(Beat==0)
    {
        Impact=INDEX_NONE;
        P.Menu(VM::None);
        K=FVMKit();
        K.Op=Op;
        K.Gun=VM::Ops[Op].Gun;
        K.Blade=VM::Ops[Op].Blade;
        K.Power=VM::Ops[Op].Power;
        R.World=0; R.Seed=483404; R.VisitVersion=FVMRun::CurrentVisit;
        R.Itinerary=VMTravel::Roll(R.Seed);
        R.Junction=0; R.ChoiceBits=(2<<2)|(2<<8);
        S.SetRoom(5,1,false);
        S.Pending=S.OpeningBudget=0;
        R.WaveBand=3; R.Remaining=2;
        P.Skill=P.Grenade=P.Buff=P.Guard=0;
        P.MessageTime=P.Harm=0;
        K.HP=K.MaxHP()-26;
        // Use the same caster and a second, closer target in every room.
        // Keep the caster within reach of effects centered on takeoff.
        S.Foes.SetNum(2);
        for(int I=0;I<2;++I)
        {
            auto& F=S.Foes[I];
            F.Type=I?0:2;
            F.Pos=S.Level.Start+(I?FVector(240,Side*125,0):FVector(456,0,0));
            F.Pos.Z=S.Level.Floor(F.Pos);
            F.HP=F.MaxHP=3200;
            F.Wait=F.Freeze=9;
            F.Arrival=1;
            F.Yaw=180;
        }
        if(Op==13) S.Foes[0].Shield=S.Foes[0].MaxShield=425;
    }
    if(S.Foes.Num()!=2)
    {
        if(Beat==Dash) Check(false,TEXT("staging lost targets"));
        return;
    }
    auto& Caster=S.Foes[0];
    const FVector Aim=FVector(Caster.Pos)+FVector(0,0,106)-P.Origin();
    PC.SetControlRotation(Aim.Rotation());
    P.WantsScope=Ads;
    P.Stance(false,Ads);
    if(Beat==Dash-18)
    {
        // Start the real telegraph partway through its windup. From here
        // on only Simulate advances it, including all four control cases.
        Caster.Freeze=0;
        Caster.Source=Caster.Pos;
        Caster.Target=P.GetActorLocation();
        Caster.Target.Z=S.Level.Floor(Caster.Target);
        Caster.Pattern=VMNav::Rail;
        Caster.Duration=1.34f;
        Caster.Spent=0;
        const float Lead=Caster.Strikes()[0].At;
        Caster.Attack=Lead*(1.f-26.5f/(60.f*1.1f));
    }
    if(Beat==Dash-16 && Early)
    {
        Takeoff=P.GetActorLocation();
        Check(P.TryDash(0,Side),TEXT("early escape"));
    }
    if(Snaps && Trial==0 && Beat==Dash-3)
    {
        const FString Dir=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Review"));
        IFileManager::Get().MakeDirectory(*Dir,true);
        FScreenshotRequest::RequestScreenshot(Dir/TEXT("83-Cue.png"),false,false);
    }
    if(Beat==Dash && !Early)
    {
        P.Energy=.3f;
        K.Ammo=K.MaxAmmo()/2;
        P.Grenade=P.Skill=10;
        Takeoff=P.GetActorLocation();
        const FVMStrike Zone=Caster.Strikes(&S.Level)[0];
        Check(!Caster.Spent && Caster.Attack>0 && Caster.Attack<Zone.At &&
            VMNav::Threatens(S,Caster,Zone,Takeoff),TEXT("takeoff is in a live rail strike"));
        float Until=FLT_MAX;
        Check(VMNav::Threatens(S,Caster,Zone,Takeoff,&Until) && Until>.1f && Until<.19f,TEXT("time to impact"));
        if(Cover) S.Level.Solids.Add(FBox(Takeoff+FVector(170,-700,-300),Takeoff+FVector(190,700,300)));
        if(!Stationary)
        {
            Check(P.TryDash(InLane?1.f:0.f,InLane?0.f:Side),TEXT("grounded dash accepted"));
            Check(P.Evade.Room==R.Serial && !P.EvadeFlash,TEXT("no counter before impact"));
        }
    }
    if(Beat>=Dash && Impact==INDEX_NONE && (Caster.Spent&1)) Impact=Beat-Dash;
    if(Beat!=Dash+19) return;

    const double Distance=FVector::Dist2D(Takeoff,P.GetActorLocation());
    Check(Impact>=7 && Impact<=10,TEXT("rail resolved 7 to 10 ticks after the dash input"));
    if(Early || Cover)
    {
        Check(Distance>120. && K.DamageTaken==0 && P.EvadeId==INDEX_NONE &&
            !P.EvadeFlash,TEXT("outside window or protected at takeoff"));
        UE_LOG(LogTemp,Display,TEXT("VM EVADE CONTROL mode=%s travel=%.1f damage=%d"),
            Early?TEXT("early"):TEXT("cover"),Distance,K.DamageTaken);
        return;
    }
    if(Stationary || InLane)
    {
        Check((Stationary?Distance<5.:Distance>120.) && K.DamageTaken>0 &&
            P.EvadeId==INDEX_NONE && !P.EvadeFlash,TEXT("failed dodge takes damage with no reward"));
        UE_LOG(LogTemp,Display,TEXT("VM EVADE CONTROL mode=%s travel=%.1f damage=%d"),
            Stationary?TEXT("wait"):TEXT("along"),Distance,K.DamageTaken);
        return;
    }
    const bool Counter=P.EvadeId==Op && P.EvadeFlash>0;
    Check(Counter && Distance>120. && !K.DamageTaken,TEXT("clean escape and personal counter"));
    Check(P.Scoped==Ads && (Ads?P.Aim==1:P.Aim==0),TEXT("sight matches sample"));
    if(Counter) Seen|=1<<Op;
    UE_LOG(LogTemp,Display,TEXT("VM EVADE SAMPLE op=%d ads=%d impact=%d travel=%.1f gift=%s"),
        Op,int(Ads),Impact,Distance,Info(Op).Name);
    if(Snaps)
    {
        const FString Dir=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Review"));
        IFileManager::Get().MakeDirectory(*Dir,true);
        FScreenshotRequest::RequestScreenshot(Dir/FString::Printf(TEXT("83-Counter-%02d.png"),Op),false,false);
    }
}
#endif
