#include "VMGame.h"
#if !UE_BUILD_SHIPPING
#include "VMNav.h"
#include "VMObjective.h"
#include "VMJunction.h"
#include "VMConversion.h"
#include "GameFramework/PlayerController.h"

namespace VMCampaignInput
{
// Mirror a visible target in a flat patch of ground, then check both
// legs against the real terrain. Keep the usual direct aim on bad angles.
bool FloorShot(const AVMState& S,int I,FVector Eye,FVector& AimAt)
{
    const auto& Model=S.Puppets[I].Model;
    const FVector Center=Model.WeakSpot();
    if(FVector::Dist2D(Center,Eye)<300.) return false;
    FVector Mirror=Center;
    Mirror.Z=2.*S.Level.Floor((Center+Eye)*.5)-Center.Z;
    const FVector Ray=(Mirror-Eye).GetSafeNormal();
    if(Ray.Z>=-.02) return false;
    FVector N;
    const float Distance=S.Trace(Eye,Ray,VMConversion::Range,&N);
    if(N.Z<.99 || Distance<2 || Distance>=VMConversion::Range) return false;
    const FVector Start=Eye+Distance*Ray+.5*N;
    const FVector Out=Ray-2.*(Ray|N)*N;
    float Weak;
    const float Hit=VMConversion::Intersect(S.Foes[I],Model,Start,Out,0,Weak);
    if(Hit>=S.Trace(Start,Out,VMConversion::Range-Distance)) return false;
    AimAt=Mirror;
    return true;
}

// Read the same telegraphs as the HUD. Prefer an open lane that clears
// all pending hits, including the side projectiles of a fan volley.
FVector Dodge(const AVMState* S,FVector Here,FVector Velocity)
{
    FVMStrikes Danger;
    const auto& R=S->Run;
    const bool Storm=VMJunction::Enhanced(R) && R.GridTime>=0 && R.GridTime<=VMJunction::Warning;
    bool Threatened=Storm && FVector::Dist2D(Here,R.GridPoint)<VMJunction::ShockRadius+65;
    for(const FVMFoe& F:S->Foes)
    {
        if(F.HP<=0 || F.Attack<=0) continue;
        const FVMStrikes Zones=F.Strikes(&S->Level);
        for(int32 I=0;I<Zones.Num();++I)
        {
            if(F.Spent&(1<<I)) continue;
            const FVMStrike& Z=Zones[I];
            Danger.Add(Z);
            if(FVector::Dist2D(Here,Z.Closest(Here))<Z.Radius+55) Threatened=true;
        }
    }
    if(!Threatened) return FVector::ZeroVector;
    FVector Best=FVector::ZeroVector;
    double Score=-DBL_MAX;
    const FVector Moving=Velocity.GetSafeNormal2D();
    for(int32 I=0;I<12;++I)
    {
        const FVector Dir=FVector::ForwardVector.RotateAngleAxis(I*30,FVector::UpVector);
        for(double Distance:{420.,200.})
        {
            const FVector End=Here+Dir*Distance;
            if(!VMNav::Walkable(S->Level,Here,End,36)) continue;
            double Margin=Storm?FVector::Dist2D(End,R.GridPoint)-VMJunction::ShockRadius:DBL_MAX;
            for(const FVMStrike& Z:Danger)
                Margin=FMath::Min(Margin,FVector::Dist2D(End,Z.Closest(End))-Z.Radius);
            const double Value=Margin+90.*(Moving|Dir);
            if(Value>Score) { Score=Value; Best=Dir; }
            break;
        }
    }
    return Best;
}
}

// Live solo combat. Only steer the character, turn the controller and
// press bound keys. ReadInput and Drive handle the sight, recoil, ammo,
// cooldowns and damage through the same paths as an interactive session.
void VMCampaignPilot(AVMState* S,AVMPilot* P,APlayerController* PC,float Dt,int& BankAims)
{
    if(!S->Test || S->GetNetMode()!=NM_Standalone || S->Run.Stage!=VM::Fight ||
       P->Screen!=VM::None || P->Kit.HP<=0) return;
    P->Auto=false;
    // Wait for one genuine attack at the entry before dodging or firing.
    // Otherwise a perfect run would never exercise incoming damage.
    if(!S->Run.WaveBand){P->AddMovementInput(FVector::ForwardVector);return;}
    if(S->Run.Leg==1 && P->Kit.DamageTaken==0) return;
    const FVector Here=P->GetActorLocation(),Eye=P->Origin();
    const FVMFoe* Target=nullptr;
    int TargetIndex=INDEX_NONE;
    const FVMFoe* Nearest=nullptr;
    FVector AimAt=FVector::ZeroVector;
    double Closest=DBL_MAX,Best=DBL_MAX;
    for(int32 I=0;I<S->Foes.Num();++I)
    {
        const FVMFoe& F=S->Foes[I];
        if(F.HP<=0) continue;
        const double Range=FVector::Dist2D(Here,F.Pos);
        if(Range<Closest) { Closest=Range; Nearest=&F; }
        if(!S->Puppets.IsValidIndex(I) || !S->Puppets[I].Actor.IsValid()) continue;
        const FVMCreature& Model=S->Puppets[I].Model;
        FVector Point=Model.WeakSpot();
        if(!S->Clear(Eye,Point))
        {
            Point=Model.Core();
            if(!S->Clear(Eye,Point)) continue;
        }
        // Track arrivals but let each creature emerge before firing.
        // Interrupt wind-ups first and favor ranged enemies at equal distance.
        const double Score=Range+(F.Arrival<1?20000:0)-(F.Attack>0?5000:0)-(F.Type==2?750:0);
        if(Score<Best) { Best=Score; Target=&F; TargetIndex=I; AimAt=Point; }
    }

    // Luna's downlinks require real, in-range gun contacts. Keep the
    // dodging and recoil rules while turning the aim off the enemy mesh.
    bool ShootNode=false;
    if(S->Run.Hold() && S->Run.Charge<1 && VMObjective::Shootable(S->Run))
    {
        for(const auto& N:VMObjective::Nodes(S))
        {
            if(!N.Active || !VMObjective::InRange(P,N)) continue;
            const FVector At=VMObjective::Center(S->Run,N);
            if(!S->Clear(Eye,At)) continue;
            ShootNode=true;
            AimAt=At;
            break;
        }
    }
    FVector Move=VMCampaignInput::Dodge(S,Here,P->GetVelocity());
    if(Move.IsNearlyZero())
    {
        const bool Hold=S->Run.Hold() && S->Run.Charge<1;
        const bool Advance=!Hold && !Nearest && S->Run.WaveBand<3;
        // Optional comparison with the ordinary dodge-only run on the same
        // seed. Return to the field between attacks, never override a dodge.
        static const bool SeekCover=FParse::Param(FCommandLine::Get(),TEXT("VMHoldShelter"));
        if(SeekCover && VMJunction::Boss(S->Run) && S->Run.Junction==VMJunction::Shelter &&
            S->Run.GridTime>0 && FVector::Dist2D(Here,S->Run.GridPoint)>150.)
            Move=(S->Waypoint(Here,S->Run.GridPoint,55)-Here).GetSafeNormal2D();
        else if(Advance || Hold || (!Target && Nearest))
        {
            FVector Goal=Advance?S->Level.Stations[2]:Hold?S->Level.Stations[0]:FVector(Nearest->Pos);
            if(Hold && !ShootNode)
                for(const auto& N:VMObjective::Nodes(S))
                    if(N.Active && !N.Complete){Goal=N.Pos;break;}
            if(!ShootNode && FVector::Dist2D(Here,Goal)>(Hold?140.:50.))
                Move=(S->Waypoint(Here,Goal,55)-Here).GetSafeNormal2D();
        }
    }
    if(!Move.IsNearlyZero()) P->AddMovementInput(Move);

    const bool Banking=!ShootNode && P->Kit.Conversion==VMConversion::Bank && Target && Target->Arrival>=1 &&
        VMCampaignInput::FloorShot(*S,TargetIndex,Eye,AimAt);
    bool Aligned=false;
    if(Target || ShootNode || !Move.IsNearlyZero())
    {
        FRotator Look=(Target || ShootNode)?(AimAt-Eye).Rotation():Move.Rotation();
        Look.Pitch=FMath::Clamp(Look.Pitch-P->Recoil.Pitch,-86.,86.);
        Look.Yaw-=P->Recoil.Yaw;
        PC->SetControlRotation(FMath::RInterpConstantTo(PC->GetControlRotation(),Look,Dt,540.f));
        Aligned=PC->GetControlRotation().Equals(Look,.1);
    }
    auto Key=[&](VM::EBind Action,bool Held)
    {
        const FKey Button=P->Binds[Action];
        if(PC->IsInputKeyDown(Button)!=Held)
            PC->InputKey(FInputKeyEventArgs::CreateSimulated(Button,Held?IE_Pressed:IE_Released,Held?1.f:0.f));
    };
    const bool Ready=S->Run.Countdown<=0 && !P->Casting() && P->Swing<=0 && P->Reload<=0;
    const bool Heal=Ready && P->Kit.MaxHP()-P->Kit.HP>=42;
    const bool Glyph=Heal && P->Kit.Power==7 && P->Grenade<=0;
    const bool Restore=Heal && !Glyph && P->Kit.Op==1 && P->Skill<=0;
    const bool Aim=Ready && (Target || ShootNode) && !Glyph && !Restore && P->Kit.Ammo>0;
    Key(VM::CastKey,Glyph);
    Key(VM::SkillKey,Restore);
    Key(VM::ReloadKey,Ready && !Glyph && !Restore && P->Kit.Ammo==0);
    Key(VM::AimKey,Aim);
    const bool Fire=Aim && (ShootNode || (Target && Target->Arrival>=1)) && Aligned && P->Aim>=1 && P->FireTimer<=0;
    // Count ADS trigger requests with a positive in-game preview, not hits.
    if(Fire && Banking)
    {
        FVector Bounce,End;
        bool Hits=false;
        if(VMConversion::Preview(*P,Bounce,End,Hits) && Hits) ++BankAims;
    }
    Key(VM::FireKey,Fire);
}
#endif // !UE_BUILD_SHIPPING
