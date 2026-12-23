#include "VMGame.h"
#if !UE_BUILD_SHIPPING
#include "VMWeaponPose.h"
#include "Camera/CameraComponent.h"

// Called between the first gate opening and the camera matrix. Drive the
// real authority timers without ticking enemy AI or advancing the world.
bool VMWeaponTest(AVMState* S,AVMPilot* P)
{
    if(!S->Test || S->Run.Stage!=VM::Fight || S->Run.Countdown>0 || !P->IsLocallyControlled()) return false;
    // The melee burst must never damage the target used by the next test.
    TGuardValue<TArray<FVMFoe>> Enemies(S->Foes,{});
    TGuardValue<TArray<FVMDrop>> Field(S->Drops,{});
    TGuardValue<int32> Id(S->DropId,0);
    TGuardValue<float> Volume(P->Volume,0),Guard(P->Guard,0),FireTimer(P->FireTimer,0);
    TGuardValue<float> Cooldown(P->Grenade,0),Swing(P->Swing,0),Reload(P->Reload,0);
    TGuardValue<int32> AudioGun(P->ReloadGun,-1),NextBeat(P->NextCue,0);
    TGuardValue<float> Phase(P->CuePhase,0);
    TGuardValue<float> Message(P->MessageTime,0),Throw(P->ThrowTime,0);
    TGuardValue<FString> Notice(P->Notice,FString());
    const int32 Effects=S->Effects.Num(),Thrown=S->Thrown.Num();
    const FVMKit Original=P->Kit;
    const FVector Axis=P->Eye->GetForwardVector();
    constexpr float Dt=1.f/60.f;
    int32 Samples=0,Passed=0;
    double FirstMax=0,ObserverMax=0;
    auto Equip=[&]()
    {
        P->Weapon.Build(P->Eye,P->Kit.Gun,P->Kit.Blade,P->Kit.Power,P->Kit.Coat,P->Kit.Op);
    };
    for(int32 Family=0;Family<6;++Family)
    {
        auto& K=P->Kit;
        K=Original;
        K.Gun=Family; K.Ammo=1; K.Blade=Family%5; K.Power=Family%2;
        P->Reload=P->Swing=P->Grenade=0;
        Equip();
        bool Contact=true;
        auto Advance=[&](int32 Frames,float Delta)
        {
            for(int32 I=0;I<Frames;++I)
            {
                P->Drive(Delta);
                P->ReloadAudio();
                P->View(Delta,0,0);
                P->Body.Update(P,Delta);
                const double First=P->Weapon.ContactError(),Other=P->Body.ContactError();
                const double LocalReach=FVector::Dist(P->Origin(),P->Weapon.Muzzle());
                const double WorldReach=FVector::Dist(P->Origin(),P->Body.Muzzle());
                Contact&=First<.01 && Other<.01 && LocalReach>20 && LocalReach<145 && WorldReach>20 && WorldReach<145;
                FirstMax=FMath::Max(FirstMax,First);
                ObserverMax=FMath::Max(ObserverMax,Other);
                ++Samples;
            }
        };
        float Last=0;
        bool Beats=K.Arm().Family==Family;
        for(int32 I=0;I<4;++I)
        {
            const float At=VMArmory::ReloadBeat(Family,I);
            Beats&=At>Last && At<1;
            Last=At;
        }

        // Approach from below, then cross the exact completion time by 1 ms.
        const float Duration=K.ReloadTime();
        P->Act(1,0,Axis);
        bool Timing=FMath::IsNearlyEqual(P->Reload,Duration,.0001f) && K.Ammo==1;
        int32 Crossed=0;
        for(int32 I=1;I<=120;++I)
        {
            const float Step=(Duration-.001f)/120;
            Advance(1,Step);
            Timing&=K.Ammo==1 && FMath::IsNearlyEqual(P->Reload,Duration-I*Step,.0001f);
            if(Crossed<4 && 1.f-P->Reload/Duration>=VMArmory::ReloadBeat(Family,Crossed)) ++Crossed;
            Beats&=P->ReloadGun==K.Gun && P->NextCue==Crossed;
        }
        Advance(1,.002f);
        Beats&=Crossed==4 && P->ReloadGun==-1;
        Timing&=K.Ammo==K.MaxAmmo() && P->Reload==0;

        // Interrupt while the magazine is physically out of the weapon.
        K.Ammo=1;
        P->Act(1,0,Axis);
        Advance(24,Duration/60);
        bool Melee=P->Reload>0;
        P->Act(2,0,Axis);
        P->Act(1,0,Axis);
        Melee&=P->Swing>0 && P->Reload==0;
        Advance(34,Dt);
        Melee&=P->Swing==0 && P->Reload==0 && P->ReloadGun==-1 && K.Ammo==1;

        P->Act(1,0,Axis);
        Advance(24,Duration/60);
        bool Cast=P->Reload>0;
        const int32 Before=S->Thrown.Num();
        P->Act(3,0,Axis);
        P->Act(1,0,Axis);
        Cast&=S->Thrown.Num()==Before+1 && P->Reload==0;
        Advance(32,Dt);
        P->Act(1,0,Axis);
        Cast&=P->Reload==0 && P->ReloadGun==-1 && K.Ammo==1;
        Advance(2,Dt);
        P->Act(1,0,Axis);
        Cast&=P->Reload>0;

        // A long cooldown must not become a second cast when the player
        // exchanges the Mender glyph for a grenade.
        P->Grenade=0;
        K.Power=7;
        P->Act(3,0,Axis);
        Cast&=P->ThrowTime>0 && P->Grenade>17 && P->Reload==0;
        S->Drops.Reset();
        FVMDrop Payload;
        Payload.Power=0;
        S->AddDrop(Payload,P->GetActorLocation());
        S->TryDrop(P,S->Drops.Last().ID);
        Advance(34,Dt);
        P->Act(1,0,Axis);
        Cast&=K.Power==0 && P->Grenade>16 && P->ThrowPhase()==0 && P->Reload>0;

        // A pickup replaces the weapon, preserving the old magazine on
        // the floor. Advancing past the abandoned reload must not fill it.
        Advance(24,Duration/60);
        S->Drops.Reset();
        FVMDrop Drop;
        Drop.Gun=(Family+1)%6; Drop.Ammo=2; Drop.Mod=2; Drop.Tier=3;
        S->AddDrop(Drop,P->GetActorLocation());
        const int32 Pickup=S->Drops.Last().ID;
        bool Swap=P->Reload>0;
        S->TryDrop(P,Pickup);
        Swap&=K.Gun==Drop.Gun && K.Mod==Drop.Mod && K.Tier==Drop.Tier && K.Ammo==Drop.Ammo && P->Reload==0;
        Swap&=S->Drops.Num()==1 && S->Drops[0].ID!=Pickup && S->Drops[0].Gun==Family && S->Drops[0].Ammo==1;
        Equip();
        Advance(65,Duration/60);
        Swap&=K.Ammo==Drop.Ammo && P->Reload==0 && P->ReloadGun==-1;
        if(Contact && Beats && Timing && Melee && Cast && Swap) ++Passed;
        else UE_LOG(LogTemp,Error,TEXT("VM WEAPON FAIL family=%d contact=%d beats=%d timing=%d melee=%d cast=%d swap=%d"),
            Family,int32(Contact),int32(Beats),int32(Timing),int32(Melee),int32(Cast),int32(Swap));
    }
    // Every model, including all variants, stays on the optical axis through
    // the action stroke. The shotgun hand follows its pump, the others brace.
    int32 Models=0;
    for(int32 Gun=0;Gun<int32(UE_ARRAY_COUNT(VM::Guns));++Gun)
    {
        const int32 Family=VM::Guns[Gun].Family;
        const int32 Op=Gun%int32(UE_ARRAY_COUNT(VM::Ops));
        P->Weapon.Build(P->Eye,Gun,Original.Blade,Gun%2,Original.Coat,Op);
        const auto Rest=VMArmory::SampleWeapon(Family,0);
        const FTransform Eye=P->Eye->GetComponentTransform();
        double Travel=0;
        bool Valid=true;
        for(int32 Tick=0;Tick<=54;++Tick)
        {
            const float Step=1.f/120.f;
            const float Kick=FMath::Exp(-18.f*Tick*Step);
            const auto Action=VMArmory::SampleWeapon(Family,0,Kick);
            const FVector Slide=Action.Bolt.GetTranslation();
            const FVector Follow=Action.Support.GetTranslation()-Rest.Support.GetTranslation();
            Travel=FMath::Max(Travel,-Slide.X);
            Valid&=Follow.Equals(Family==1?Slide:FVector::ZeroVector,.001);
            if(Tick==54) Valid&=Slide.IsNearlyZero();
            P->Weapon.Animate(Step,1,0,0,0,0,0,Kick,0,0,0);
            const FVector Rear=Eye.InverseTransformPosition(P->Weapon.Sight());
            const FVector Front=Eye.InverseTransformPosition(P->Weapon.SightFront());
            const FVector Bore=Eye.InverseTransformPosition(P->Weapon.Muzzle());
            Valid&=Rear.X>0 && Front.X>Rear.X && Bore.X>Front.X && Bore.X<145;
            Valid&=FMath::Abs(Rear.Y)+FMath::Abs(Rear.Z)+FMath::Abs(Front.Y)+FMath::Abs(Front.Z)<.001;
            Valid&=P->Weapon.SightVisible() && P->Weapon.ContactError()<.01;
        }
        if(Valid && Travel>1.) ++Models;
        else UE_LOG(LogTemp,Error,TEXT("VM WEAPON CYCLE FAIL gun=%d travel=%.3f"),Gun,Travel);
    }
    UE_LOG(LogTemp,Display,TEXT("VM WEAPON CYCLES models=%d"),Models);
    while(S->Effects.Num()>Effects)
        if(auto* Actor=S->Effects.Pop().Actor.Get()) Actor->Destroy();
    while(S->Thrown.Num()>Thrown)
        if(auto* Actor=S->Thrown.Pop().Visual.Get()) Actor->Destroy();
    P->Kit=Original;
    P->Grenade=P->Reload=P->Swing=0;
    Equip();
    P->Body.Update(P,Dt);
    UE_LOG(LogTemp,Display,TEXT("VM WEAPON families=%d samples=%d first_cm=%.6f observer_cm=%.6f"),
        Passed,Samples,FirstMax,ObserverMax);
    return Passed==6 && Models==int32(UE_ARRAY_COUNT(VM::Guns));
}
#endif // !UE_BUILD_SHIPPING
