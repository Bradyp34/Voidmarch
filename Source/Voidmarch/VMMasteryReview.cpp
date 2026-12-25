#include "VMMasteryReview.h"
#if !UE_BUILD_SHIPPING
#include "VMGame.h"
#include "VMBuild.h"
#include "GameFramework/PlayerController.h"
#include "UnrealClient.h"

void VMMastery::Review(AVMState& S,AVMPilot& P,APlayerController& PC,int Step,bool Snaps)
{
    // Recreate the same Vanguard before each purchase. The second rank
    // starts by buying the first through the bag, just like a live run.
    static int Errors=0,Seen=0;
    constexpr int Period=90;
    const int Id=(Step-1)/Period,Beat=(Step-1)%Period;
    const int Path=1+Id/2,Rank=1+Id%2;
    auto Check=[&](bool Ok,const TCHAR* Label)
    {
        if(Ok) return;
        ++Errors;
        UE_LOG(LogTemp,Error,TEXT("VM FAIL mastery path=%d rank=%d %s"),Path,Rank,Label);
    };
    if(Id>=6)
    {
        Check(Seen==63,TEXT("all three lanes at both ranks"));
        UE_LOG(LogTemp,Display,TEXT("VM MASTERY REVIEW paths=3 ranks=2 errors=%d"),Errors);
        S.Test=false;
        FPlatformMisc::RequestExitWithStatus(false,Errors?3:0);
        return;
    }
    auto Photo=[&](const TCHAR* Name)
    {
        if(!Snaps) return;
        const FString Dir=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Review"));
        IFileManager::Get().MakeDirectory(*Dir,true);
        FScreenshotRequest::RequestScreenshot(Dir/FString::Printf(TEXT("82-%d-%d-%s.png"),Path,Rank,Name),false,false);
    };
    constexpr int Leaves[]={3,11,18};
    constexpr int Tree=VMBuild::Class;
    const int Row=Leaves[Path-1];
    auto& R=S.Run;
    auto& K=P.Kit;
    if(Beat==0)
    {
        P.Menu(VM::None);
        K=FVMKit();
        R.World=0; R.Seed=483404; R.VisitVersion=FVMRun::CurrentVisit;
        R.Itinerary=VMTravel::Roll(R.Seed);
        R.ChoiceBits=(2<<2)|(2<<8);
        R.Junction=0;
        S.SetRoom(5,1,false);
        R.Stage=VM::Gate;
        S.Pending=S.OpeningBudget=R.Remaining=0;
        K.Claimed=true;
        K.Path=0; K.Rank=3; K.Evolution=1;
        K.Growth.Init(0,Tree+1);
        K.Growth[Tree]=(1<<0)|(1<<1)|(1<<3)|(1<<7)|(1<<8)|(1<<11)|(1<<14)|(1<<15)|(1<<18);
        K.Insights=17;
        K.Money=185;
        P.Skill=P.Grenade=P.Guard=P.Buff=0;
    }
    if(Beat==4)
    {
        P.Menu(VM::Backpack);
        P.Panel=1;
        P.Selected=Row;
        P.First=FMath::Clamp(Row-4,0,FMath::Max(0,P.Count()-9));
        Check(VMBuild::Tree(K,P.Panel)==Tree && VMBuild::Valid(K),TEXT("class tree"));
        if(Rank==2) P.Choose(Row);
    }
    if(Beat==10)
    {
        Check(P.Screen==VM::Backpack && VMBuild::Option(R,K,1,Row).Ready &&
            K.Insights==(Rank==1?17:10),TEXT("available in the bag"));
        Photo(TEXT("Preview"));
    }
    if(Beat==13)
    {
        P.Choose(Row);
        Check(VMBuild::Mastery(K,Tree)==Path && VMBuild::Rank(K,Tree)==Rank &&
            K.Insights==(Rank==1?10:0) && K.Money==185 && VMBuild::Valid(K),TEXT("paid purchase"));
    }
    if(Beat==20) Photo(TEXT("Bound"));
    if(Beat==24)
    {
        P.Menu(VM::None);
        R.Stage=VM::Fight;
        R.WaveBand=3;
        R.Remaining=3;
        Check(!VMBuild::Option(R,K,1,Row).Ready,TEXT("locked in combat"));
        // Outside the Vanguard pulse, inside mastery range. Only a bolt
        // or the Lifeline drain can hit these three unarmored targets.
        S.Foes.SetNum(3);
        for(int I=0;I<3;++I)
        {
            auto& F=S.Foes[I];
            F.Pos=S.Level.Start+FVector(I?860:755,(I==0?0:I==1?265:-265),0);
            F.Pos.Z=S.Level.Floor(F.Pos);
            F.HP=F.MaxHP=I?3200:5000;
            F.Yaw=180; F.Wait=9; F.Arrival=1; F.Freeze=5;
        }
    }
    if(Beat<24) return;
    const FVector Aim=(S.Level.Start+FVector(755,0,65)-P.Origin()).GetSafeNormal();
    PC.SetControlRotation(Aim.Rotation());
    if(Beat==42)
    {
        P.Skill=0;
        P.DashCooldown=1.5f;
        K.Ammo=10; K.HP=50; K.ClearBarrier();
        P.Act(4,0,Aim);
        Check(P.Skill>0 && P.LastMastery.IsValidIndex(Tree) && P.LastMastery[Tree]==S.FightAge,
            TEXT("active triggers class mastery"));
        if(Path==1)
        {
            const int Damage=Rank==1?240:420;
            Check(K.Output.Effects==Damage && S.Foes.Num()==3 && S.Foes[0].HP==5000-Damage,
                TEXT("Sundering bolt hits the strongest target"));
        }
        if(Path==2)
            Check(!P.DashCooldown && K.Ammo==10+FMath::CeilToInt(K.MaxAmmo()*(Rank==1?.25f:.5f)),
                TEXT("Flash step refreshes dash and refills rounds"));
        if(Path==3)
            Check(K.Output.Effects==(Rank==1?180:300) && K.HP==50 && K.Barrier>=(Rank==1?15:27),
                TEXT("Soul tether drains three foes and shields the caster"));
        UE_LOG(LogTemp,Display,TEXT("VM MASTERY CAST path=%d rank=%d effects=%d ammo=%d hp=%.0f"),
            Path,Rank,K.Output.Effects,K.Ammo,K.HP);
    }
    if(Beat==53)
    {
        const bool Visible=P.MasteryLast==Path && P.MasteryFlash>0;
        Check(Visible,TEXT("activation feedback"));
        if(Visible) Seen|=1<<Id;
        Photo(TEXT("Combat"));
    }
}
#endif
