#include "VMAwaken.h"
#if !UE_BUILD_SHIPPING
#include "VMGame.h"
#include "GameFramework/PlayerController.h"
#include "UnrealClient.h"

void VMAwaken::Review(AVMState& S,AVMPilot& P,APlayerController& PC,int Step,bool Snaps)
{
    // Select each power through the Bag before triggering its real combat hook.
    static int Errors=0,Mask=0;
    constexpr int Period=76;
    const int Id=(Step-1)/Period, Beat=(Step-1)%Period;
    auto Check=[&](bool Pass,const TCHAR* Name){
        if(!Pass){++Errors; UE_LOG(LogTemp,Error,TEXT("VM FAIL awakening %d %s"),Id,Name);}
    };
    if(Id==12)
    {
        Check(Mask==0xfff,TEXT("all powers triggered"));
        UE_LOG(LogTemp,Display,TEXT("VM AWAKE REVIEW powers=12 errors=%d"),Errors);
        S.Test=false;
        FPlatformMisc::RequestExitWithStatus(false,Errors?3:0);
        return;
    }
    auto Photo=[&](const TCHAR* Name){
        if(!Snaps) return;
        const FString Dir=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Review"));
        IFileManager::Get().MakeDirectory(*Dir,true);
        FScreenshotRequest::RequestScreenshot(Dir/FString::Printf(TEXT("81-%02d-%s.png"),Id,Name),false,false);
    };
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
        K.Relics=(1<<Id)|(1<<7)|(1<<3)|(1<<8);
        K.Money=185;
        K.HP=K.MaxHP()-25;
        P.Skill=P.Grenade=P.Guard=P.Buff=0;
    }
    // The pilot dismisses old menus when it observes a new room serial.
    // Open the bag after that transition, as a player would.
    if(Beat==4)
    {
        P.Menu(VM::Backpack);
        P.Selected=Id;
        P.First=FMath::Clamp(Id-4,0,3);
    }
    if(Beat==7) Photo(TEXT("Preview"));
    if(Beat==9)
    {
        P.Choose(Id);
        Check(Active(K)==Id && K.Money==185,TEXT("free choice from Bag"));
    }
    if(Beat==15) Photo(TEXT("Bound"));
    if(Beat==18)
    {
        P.Menu(VM::None);
        R.Stage=VM::Fight;
        P.Act(96,Id==7?3:7,FVector::ForwardVector);
        Check(Active(K)==Id,TEXT("cannot switch during combat"));
        R.WaveBand=3;
        R.Remaining=5;
        S.Foes.SetNum(5);
        for(int I=0;I<5;I++)
        {
            auto& F=S.Foes[I];
            F.Pos=S.Level.Start+FVector(I?540+I*60:(Id==10?205:415),I?(I%2?1:-1)*(100+I*40):0,0);
            F.Pos.Z=S.Level.Floor(F.Pos);
            F.HP=F.MaxHP=5000;
            F.Yaw=180; F.Wait=9; F.Arrival=1; F.Freeze=5;
        }
    }
    if(Beat<18) return;
    const FVector Point=S.Level.Start+FVector(Id==10?205:450,0,55);
    const FVector Aim=(Point-P.Origin()).GetSafeNormal();
    PC.SetControlRotation(Aim.Rotation());
    if(Beat==36 && !S.Foes.IsEmpty())
    {
        switch(Id)
        {
            case 2: P.Act(3,0,Aim); break;
            case 3: K.Ammo=4; P.Act(1,0,Aim); P.Reload=.01f; break;
            case 4: P.TryDash(1,0); break;
            case 5: case 8: P.Wound(Id==5?500:15,FVMThreat::Enemy(R,S.Foes[0])); break;
            case 10: P.Skill=8; P.Act(2,0,Aim); break;
            case 11: P.Act(4,0,Aim); break;
            default:
            {
                TGuardValue<EVMSource> Gun(P.DamageSource,EVMSource::Gun);
                S.DamageFoe(0,(Id==0 || Id==6)?8000:10,VM::Kinetic,&P,Id==1 || Id==9);
                break;
            }
        }
    }
    if(Beat==46) Photo(TEXT("Combat"));
    if(Beat==61)
    {
        const bool ActiveNow=P.AwakeLast==Id && P.AwakeFlash>0 && K.Output.Effects>0;
        Check(ActiveNow,TEXT("personal feedback and effect damage"));
        if(ActiveNow) Mask|=1<<Id;
        if(Id==5) Check(!K.Awakened && !K.Has(5) && K.HP==K.MaxHP(),TEXT("one use resurrection"));
        else Check(P.AwakeTime>0,TEXT("cooldown active"));
        if(Id==10) Check(P.Skill<5,TEXT("melee refunds active cooldown"));
        if(Id==11) Check(P.Guard>2,TEXT("guard from shocked targets"));
    }
}
#endif
