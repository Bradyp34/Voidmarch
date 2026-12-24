#include "VMConversion.h"
#if !UE_BUILD_SHIPPING
#include "VMConversionArt.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "UnrealClient.h"

bool VMConversion::Test(AVMState& S,AVMPilot& P)
{
    using V=FVector;
    auto& K=P.Kit;
    int Errors=0,Checks=0;
    auto Check=[&](bool OK,const TCHAR* Text)
    {
        ++Checks;
        if(!OK)
        {
            UE_LOG(LogTemp,Error,TEXT("VM CONVERSION FAIL %s"),Text);
            ++Errors;
        }
    };
    if(S.Puppets.Num()!=3 || S.Foes.Num()!=3) return false;
    FVMRun R;
    R.VisitVersion=FVMRun::CurrentVisit;
    R.Leg=4;
    Check(R.Cache() && Option(R,0)==Bank && Option(R,1)==Fork && Option(R,2)==Delay &&
        Option(R,3)==Stock,TEXT("one depot offers every conversion and a reset"));
    R.VisitVersion=5; // Resumed itineraries still rotate two offers per depot.
    for(int Seed=1;Seed<=512;++Seed)
    {
        R.Seed=Seed;
        int Mask=0;
        for(int Stop:{4,8})
        {
            R.Leg=Stop;
            const int A=Option(R,0),B=Option(R,1);
            if(A==B || A<Bank || A>Delay || B<Bank || B>Delay || Option(R,2)!=Stock) return false;
            Mask|=(1<<A)|(1<<B);
        }
        if(Mask!=14) return false;
    }
    const V Origin=P.Origin(),Body=S.Puppets[0].Model.Core();
    const V Ray=(Body-Origin).GetSafeNormal();
    const V Ground=(V(Body.X,Body.Y,-Body.Z)-Origin).GetSafeNormal();
    auto Ready=[&](int Mode,int Gun=0)
    {
        Reset(P);
        K=FVMKit();
        K.Conversion=Mode; K.Gun=Gun; K.Ammo=K.MaxAmmo();
        P.Buff=0; P.Scoped=true;
        P.HitMark=0;
        for(auto& F:S.Foes)
        {
            F.HP=F.MaxHP=5000; F.Shield=F.MaxShield=0; F.Burn=F.Slow=0;
            F.ElementMarks=0;
        }
    };
    auto Fire=[&](V D)
    {
        P.FireTimer=-1;
        const int Ammo=K.Ammo;
        P.Shoot(D);
        Check(K.Ammo==Ammo-1 && P.FireTimer>0,TEXT("one ammo debit and ordinary cadence"));
    };
    auto Damage=[&](int I){return 5000.f-S.Foes[I].HP;};
    const int Seen=S.Run.SeenConversions;
    Ready(Delay);
    S.Run.Stage=VM::Base;
    Fire(Ray);
    Check(S.Run.SeenConversions==Seen && K.Shots==0 && P.PrimeTime==0 && Damage(0)==0,TEXT("safe lobby"));
    S.Run.Stage=VM::Fight;
    Ready(Stock);Fire(Ray);
    const float Base=Damage(0);
    Check(Base>0 && Damage(1)==0 && Damage(2)==0,TEXT("standard impact"));
    Ready(Bank);Fire(Ray);
    Check(FMath::IsNearlyEqual(Damage(0),.82f*Base,.02f),TEXT("bank direct penalty"));
    Ready(Bank);Fire(Ground);
    const float Banked=Damage(0);
    Check(K.Output.Gun>0 && K.Output.Gun==K.DamageDone,TEXT("bank shot credited to gun"));
    Check(FMath::IsNearlyEqual(Banked,1.8f*K.Arm().Impact*(K.WeakHits?1.84f:1.f),.02f),TEXT("floor reflection reaches body"));
    Ready(Bank);
    const V Spot=S.Puppets[0].Model.WeakSpot();
    Fire((V(Spot.X,Spot.Y,-Spot.Z)-Origin).GetSafeNormal());
    Check(K.WeakHits==1 && FMath::IsNearlyEqual(Damage(0),1.8f*1.84f*K.Arm().Impact,.02f),TEXT("reflected weak hit"));
    for(int Gun:{1,10})
    {
        Ready(Bank,Gun);
        Fire((V(Spot.X,Spot.Y,-Spot.Z)-Origin).GetSafeNormal());
        const float HeatBonus=S.Foes[0].Type==0 && K.Arm().Element==VM::Heat?1.41f:1.f;
        const float Volley=1.8f*1.84f*K.Arm().Lanes*K.Arm().Impact*HeatBonus;
        Check(K.WeakHits==1 && FMath::IsNearlyEqual(Damage(0),Volley,.05f),TEXT("bank spends shotgun volley once"));
    }
    Ready(Bank,5);
    Fire(Ground);
    Check(Damage(0)>K.Arm().Impact*1.8f && S.Foes[0].Burn>0,TEXT("bank transfers launcher blast to reflected impact"));
    Check(K.Output.Gun>0 && K.Output.Gun==K.DamageDone,TEXT("reflected blast credited to gun"));
    Ready(Bank,5);Fire(V::UpVector);
    Check(!Damage(0) && !Damage(1) && !Damage(2),TEXT("no launcher blast on sky miss"));
    Ready(Bank);
    Fire(V::UpVector);
    Check(Damage(0)==0,TEXT("sky has no ricochet"));
    Ready(Fork);Fire(Ray);
    const float Split=Damage(0),Left=Damage(1),Right=Damage(2);
    Check(K.Output.Gun==FMath::RoundToInt(Split) && K.Output.Effects>0,TEXT("fork children count as effects"));
    Check(P.Crit && FMath::IsNearlyEqual(P.ShownDamage,Split+Left+Right,.02f),TEXT("fork displays full hit total"));
    Check(FMath::IsNearlyEqual(Split,.85f*Base,.02f) && FMath::IsNearlyEqual(Left,.6f*K.Arm().Impact,.02f) &&
        FMath::IsNearlyEqual(Right,Left,.02f),TEXT("fork distributes two bounded secondary hits"));
    Ready(Fork);
    const V Cap=(Body+S.Puppets[1].Model.Core())*.5;
    S.Level.Solids.Emplace(Cap-V(170,8,300),Cap+V(170,8,300));
    Fire(Ray);
    Check(Damage(1)==0 && Damage(2)>0,TEXT("fork stops at cover"));
    S.Level.Solids.Pop();
    Ready(Bank);
    const V Stop=Body-V(88,0,0);
    S.Level.Solids.Emplace(Stop-V(5,50,400),Stop+V(5,50,400));
    Fire(Ground);
    Check(Damage(0)==0,TEXT("reflected ray stops at second surface"));
    S.Level.Solids.Pop();
    Ready(Delay);Fire(Ray);
    Check(P.PrimeFoe==0 && P.PrimeTime>0 && P.Aftershocks.IsEmpty(),TEXT("prime one zone"));
    Fire(Ray);
    const float Before=Damage(0);
    Step(P,Fuse-.02f);
    Check(FMath::IsNearlyEqual(Before,Base*1.7f,.02f) && Damage(0)==Before && P.Aftershocks.Num()==1,TEXT("delay does not pay early"));
    Step(P,.03f);
    const float Delayed=Damage(0);
    Check(FMath::IsNearlyEqual(Delayed-Before,1.25f*K.Arm().Impact,.02f) && P.Aftershocks.IsEmpty(),TEXT("shock resolves once"));
    Step(P,2);
    Check(Delayed==Damage(0),TEXT("no recursive damage"));
    Ready(Delay);Fire(Ray);
    Step(P,PairTime+.02f);Fire(Ray);
    Check(P.PrimeFoe==0 && P.Aftershocks.IsEmpty(),TEXT("prime expires"));
    FShot Other;
    Other.Record(0,0,500,Body,!P.PrimeWeak);
    Other.Resolve(P);
    Check(P.PrimeWeak==Other.Weak && P.Aftershocks.IsEmpty(),TEXT("changing hit zones primes again"));
    Other.Resolve(P);
    ++S.Foes[0].Reinforcement;
    const float BeforeReuse=Damage(0);
    Step(P,Fuse+.01f);
    Check(Damage(0)==BeforeReuse && P.Aftershocks.IsEmpty(),TEXT("no damage to reused target slot"));
    --S.Foes[0].Reinforcement;
    Ready(Delay);Fire(Ray);
    ++K.Gun;
    Step(P,.02f);
    Check(!P.PrimeTime,TEXT("gun swap clears incomplete pair"));
    Ready(Delay);Fire(Ray);
    FVMDrop Spare;
    Spare.ID=7819;Spare.Gun=K.Gun;Spare.Mod=3;Spare.Ammo=1;
    Spare.Pos=P.GetActorLocation()-V(0,0,89);
    S.Drops.Add(Spare);
    S.TryDrop(&P,Spare.ID);
    Check(K.Mod==3 && !P.PrimeTime && K.Conversion==Delay,TEXT("same-model replacement clears prime and keeps conversion"));
    for(int Gun=0;Gun<int(UE_ARRAY_COUNT(VM::Guns));++Gun)
    {
        Ready(Delay,Gun);
        Fire(Ray);
        Check(P.PrimeFoe==0 && P.Aftershocks.IsEmpty(),TEXT("one prime per trigger across all weapons"));
        Fire(Ray);
        Check(P.Aftershocks.Num()==1 && !P.PrimeTime,TEXT("single pair across all weapons"));
    }
    Ready(Stock);
    Check(S.Run.SeenConversions==14 && S.Profile && S.Profile->Account.SeenConversions==14,TEXT("shot discovers all modes"));
    UE_LOG(LogTemp,Display,TEXT("VM CONVERSION comparison base=%.2f bank=%.2f fork=%.2f/%.2f/%.2f pair=%.2f guns=%d schedules=512 checks=%d errors=%d"),
        Base,Banked,Split,Left,Right,Delayed,int(UE_ARRAY_COUNT(VM::Guns)),Checks,Errors);
    return !Errors;
}

// Independent of the campaign pilot, hold an identical formation for each
// shot and use ordinary input on the walk up to the fabricator.
void VMConversionTest(AVMState& S,AVMPilot& P,APlayerController& PC,int Frame,bool Capture)
{
    using namespace VMConversion;
    static int Errors=0,Choice=0;
    if(!S.Test || S.GetNetMode()!=NM_Standalone) return;
    auto Check=[&](bool OK,const TCHAR* What)
    {
        if(!OK){++Errors;UE_LOG(LogTemp,Error,TEXT("VM CONVERSION FAIL %s frame=%d"),What,Frame);}
    };
    auto Photo=[&](const TCHAR* Name)
    {
        if(!Capture) return;
        const FString Dir=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Review"));
        IFileManager::Get().MakeDirectory(*Dir,true);
        FScreenshotRequest::RequestScreenshot(Dir/(FString(Name)+TEXT(".png")),false,false);
    };
    auto Key=[&](int When,FKey Button)
    {
        if(Frame==When || Frame==When+2)
            PC.InputKey(FInputKeyEventArgs::CreateSimulated(Button,Frame==When?IE_Pressed:IE_Released,Frame==When?1.f:0.f));
    };
    auto& R=S.Run;
    auto& K=P.Kit;
    P.MessageTime=0;
    if(Frame==8)
    {
        P.Menu(VM::None);
        K=FVMKit();
        R.World=0;
        R.Seed=483404;
        R.VisitVersion=FVMRun::CurrentVisit;
        R.ChoiceBits=2<<2;
        S.SetRoom(4,4,false);
        R.Stage=VM::Gate;
        R.Remaining=S.Pending=0;
        K.Claimed=true;
        S.Save(true);
        Choice=Option(R,0);
    }
    if(Frame==16)
    {
        P.GetCharacterMovement()->StopMovementImmediately();
        P.SetActorLocation(S.Level.Stations[0]+FVector(-158,0,92));
        PC.SetControlRotation(FRotator::ZeroRotator);
        P.View(.016f,0,0);
    }
    if(Frame>=16 && Frame<60) P.Auto=false;
    Key(21,EKeys::E);
    Key(28,EKeys::Tab);
    Key(34,EKeys::Gamepad_RightShoulder);
    if(Frame==40)
    {
        Check(P.Screen==VM::Shop && P.Panel==2 && P.PageTabs()==3 && P.Count()==4,TEXT("three fabricator tabs and four conversion rows"));
        Check(!K.Conversion && !R.SeenConversions,TEXT("menu does not discover or equip"));
        Photo(TEXT("62-Depot"));
    }
    Key(42,EKeys::Gamepad_FaceButton_Bottom);
    if(Frame==49)
    {
        Check(K.Conversion==Choice && Hidden(R,Choice) && S.Profile && !S.Profile->Kits.IsEmpty() &&
            S.Profile->Kits[0].Conversion==Choice,TEXT("pad installs without revealing"));
        P.Choose(2);
        Check(K.Conversion==Delay && !R.SeenConversions,TEXT("third conversion available immediately"));
        P.Choose(3);
        Check(!K.Conversion,TEXT("remove conversion"));
        P.Choose(0);
        P.Menu(VM::None);
    }
    if(Frame==54)
    {
        S.EnterBase();
        Check(K.Conversion==Stock,TEXT("no lobby carryover"));
        S.Launch(0,true);
        Check(R.Leg==4 && R.Stage==VM::Gate && K.Conversion==Choice && !R.SeenConversions,TEXT("resume equipped at depot"));
    }
    if(Frame==65)
    {
        P.Menu(VM::Archive); P.Panel=7; P.Selected=0;
        Check(P.Count()==3 && P.PageTabs()==8 && Hidden(R,1),TEXT("archive hidden"));
    }
    if(Frame==73) Photo(TEXT("62-Hidden"));
    if(Frame==76)
    {
        P.Menu(VM::None);
        R.ChoiceBits|=2<<8;
        S.SetRoom(5,1);
        Check(K.Conversion==Choice && !P.PrimeTime,TEXT("equipped into next encounter"));
        R.WaveBand=3; R.Remaining=3;
        S.Pending=0;
        S.Foes.Reset();
        for(int I:{0,-1,1})
        {
            auto& F=S.Foes.AddDefaulted_GetRef();
            F.Pos=S.Level.Start+FVector(900+I*I*125,332*I,0);
            F.Pos.Z=S.Level.Floor(F.Pos);
            F.Yaw=180;F.Arrival=1;F.Freeze=500;F.Wait=300;
            F.HP=F.MaxHP=5000;
        }
        P.Guard=0;
        P.FOV=90;
    }
    if(Frame<88) return;
    if(S.Puppets.Num()!=3 || !S.Puppets[0].Actor.IsValid())
    {
        UE_LOG(LogTemp,Error,TEXT("VM CONVERSION FAIL targets"));
        FPlatformMisc::RequestExitWithStatus(false,3);return;
    }
    if(Frame==91)
    {
        for(const auto& F:S.Foes) Check(F.HP==F.MaxHP,TEXT("frozen target"));
        if(!Capture) Check(Test(S,P),TEXT("matched fixtures"));
    }
    const FVector Body=S.Puppets[0].Model.Core();
    const FVector Dir=(Body-P.Origin()).GetSafeNormal();
    const FVector Ground=(FVector(Body.X,Body.Y,-Body.Z)-P.Origin()).GetSafeNormal();
    auto Fire=[&](FVector D){P.FireTimer=-1;P.Shoot(D);};
    if(Frame==94 || Frame==160 || Frame==200)
    {
        Reset(P);
        K=FVMKit();
        K.Conversion=Frame==94?Bank:Frame==160?Fork:Delay;
        K.Ammo=K.MaxAmmo();
        P.WantsScope=P.Scoped=Frame==94;
        P.Recoil={};
        P.Guard=0;
    }
    if(Frame<160) PC.SetControlRotation(Ground.Rotation());
    else PC.SetControlRotation(Dir.Rotation());
    if(Frame==137)
    {
        FVector BouncePoint,End;bool Hit=false;
        Check(Preview(P,BouncePoint,End,Hit) && Hit,TEXT("ADS preview predicts hit"));
        Photo(TEXT("62-Guide"));
    }
    if(Frame==140) Fire(Ground);
    if(Frame==144 || Frame==189 || Frame==231 || Frame==264)
    {
        if(Capture) Check(VMConversionArt::Visible(S),TEXT("visible conversion effect"));
        Photo(Frame==144?TEXT("62-Bank"):Frame==189?TEXT("62-Fork"):Frame==231?TEXT("62-Prime"):TEXT("62-Shock"));
    }
    if(Frame==185 || Frame==220 || Frame==236) Fire(Dir);
    if(Frame==285)
    {
        Check(!P.PrimeTime && P.Aftershocks.IsEmpty() && R.SeenConversions==14,TEXT("effects complete and all modes discovered"));
        P.Menu(VM::Archive);
        P.Panel=7;
        P.Selected=1;
    }
    if(Frame==298) Photo(TEXT("62-Archive"));
    if(Frame==302)
    {
        P.Menu(VM::None);
        S.Finish(false);
        Check(!K.Conversion && !R.CanResume && R.SeenConversions==14,TEXT("defeat clears loadout only"));
        S.EnterBase();
        S.Launch(0,false);
        Check(K.Conversion==Stock && !P.PrimeTime && R.SeenConversions==14,TEXT("fresh run keeps discoveries only"));
        UE_LOG(LogTemp,Display,TEXT("VM CONVERSION COMPLETE errors=%d"),Errors);
        S.Test=false;
        FPlatformMisc::RequestExitWithStatus(false,Errors?3:0);
    }
}
#endif
