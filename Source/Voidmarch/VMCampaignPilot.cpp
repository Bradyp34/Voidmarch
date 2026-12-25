#include "VMGame.h"
#if !UE_BUILD_SHIPPING
#include "VMNav.h"
#include "VMObjective.h"
#include "VMJunction.h"
#include "VMConversion.h"
#include "VMArena.h"
#include "VMRupture.h"
#include "VMVisit.h"
#include "VMDeepBuild.h"
#include "VMLink.h"
#include "VMMelee.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"

namespace VMCampaignInput
{
bool DeepRun()
{
    static const bool Enabled=FParse::Param(FCommandLine::Get(),TEXT("VMDeepRun"));
    return Enabled;
}

// Read the marked objective and use the same inputs as a player. Preserve
// the original single-landing probe as a stable balance comparison.
struct FTask
{
    FVector Goal=FVector::ZeroVector;
    bool Jump=false,Melee=false,Shoot=false,Race=false;
};

FTask Objective(const AVMState& S,const AVMPilot& P,FVector Here,FVector Eye,FVector& AimAt)
{
    FTask Task;
    const auto& R=S.Run;
    const int Dest=R.Destination();
    const auto Nodes=VMObjective::Nodes(&S);
    Task.Goal=S.Level.Stations[0];
    // Standing still to aim through the entire timed course leaves too
    // little time. Run between rings, then turn and fight the survivors.
    Task.Race=Dest==4 && !VMVisit::Alternate(R) && R.ObjectiveStep>0 && R.Charge<1;
    bool Chosen=false;
    for(const auto& N:Nodes)
    {
        if(!N.Active || !VMObjective::Relevant(&P,N)) continue;
        if(!Chosen)
        {
            Task.Goal=N.Pos;
            Chosen=true;
        }
        if(Dest==7 && (R.ObjectiveStep%2))
        {
            // A primed vent stays highlighted until the whole team leaves.
            Task.Goal=Nodes.IsValidIndex(N.Id+1)?Nodes[N.Id+1].Pos:S.Level.Start;
            break;
        }
        if(Dest==6 && FVector::Dist2D(Here,N.Pos)<N.Radius-28)
        {
            Task.Goal=N.Pos;
            Task.Jump=true;
            break;
        }
        const FVector At=VMObjective::Center(R,N);
        if(Dest==3 && FVector::Dist(Eye,At)<224 && S.Clear(Eye,At))
        {
            Task.Melee=true;
            AimAt=At;
            break;
        }
        if(!VMObjective::Shootable(R) || !VMObjective::InRange(&P,N) || !S.Clear(Eye,At)) continue;
        const FVector Dir=(At-Eye).GetSafeNormal();
        const float Hit=VMConversion::Sphere(Eye,Dir,At,N.Radius);
        // Shooting through an unlit rune resets the cipher. Approach the
        // correct symbol instead if another one would intercept this shot.
        if(Nodes.ContainsByPredicate([&](const auto& Other){
            if(Other.Id==N.Id || !VMObjective::BlocksShot(R,Other)) return false;
            const FVector Center=VMObjective::Center(R,Other);
            return ((Center-Eye)|Dir)>0 && VMConversion::Sphere(Eye,Dir,Center,Other.Radius)<Hit;
        })) continue;
        Task.Shoot=true;
        AimAt=At;
        break;
    }
    return Task;
}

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
    const bool Deep=DeepRun();
    FVMStrikes Danger;
    const auto& R=S->Run;
    const bool Storm=VMJunction::Enhanced(R) && R.GridTime>=0 && R.GridTime<=VMJunction::Warning;
    bool Threatened=Storm && FVector::Dist2D(Here,R.GridPoint)<VMJunction::ShockRadius+65;
    for(const FVMFoe& F:S->Foes)
    {
        if(F.HP<=0) continue;
        if(Deep && F.RupturePhase)
        {
            for(const auto& Z:VMRupture::Field(*S,F))
            {
                const float Time=F.RuptureTime+Z.Delay;
                if(Time<=0 || Time>1.25f) continue;
                Danger.Add(FVMStrike{Z.At,Z.At,Z.Radius,Time});
                if(FVector::Dist2D(Here,Z.At)<Z.Radius+55) Threatened=true;
            }
        }
        if(F.Attack<=0) continue;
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
    const bool Deep=VMCampaignInput::DeepRun();
    const bool Links=Deep && VMDeepBuild::LinkPilot();
    const int Partners=Links?VMLink::Mask(P->Kit):0;
    // Only the single-landing tests deliberately take an opening hit.
    if(!S->Run.WaveBand){P->AddMovementInput(FVector::ForwardVector);return;}
    if(!Deep && S->Run.Leg==1 && P->Kit.DamageTaken==0) return;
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
        const double Interrupt=Deep?(F.RuptureTime>0?18000:F.CrownCast>0?12000:F.BrokenTime>0?7000:0):0;
        const double Score=Range+(F.Arrival<1?20000:0)-(F.Attack>0?5000:0)-(F.Type==2?750:0)-Interrupt;
        if(Score<Best) { Best=Score; Target=&F; TargetIndex=I; AimAt=Point; }
    }

    // Luna's downlinks require real, in-range gun contacts. Keep the
    // dodging and recoil rules while turning the aim off the enemy mesh.
    const bool Hold=S->Run.Hold() && S->Run.Charge<1;
    const bool DeepTask=Deep && Hold && S->Run.World>0;
    VMCampaignInput::FTask Task;
    if(DeepTask) Task=VMCampaignInput::Objective(*S,*P,Here,Eye,AimAt);
    bool ShootNode=Task.Shoot;
    if(!DeepTask && Hold && VMObjective::Shootable(S->Run))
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
    // Optional pilot comparison. Try the normal dash in response to one
    // visible, late wind-up. Don't spend it on every early warning.
    static const bool Counter=FParse::Param(FCommandLine::Get(),TEXT("VMCounterPilot"));
    if(Deep && Counter && !Move.IsNearlyZero() && P->CanDash() &&
        VMNav::Walkable(S->Level,Here,Here+Move*390,40))
    {
        float Soonest=FLT_MAX;
        for(const FVMFoe& F:S->Foes)
        {
            if(F.HP<=0 || F.Freeze>0 || F.Attack<=0) continue;
            const auto Marks=F.Strikes(&S->Level);
            for(int I=0;I<Marks.Num();++I)
            {
                float Delay=0;
                if((F.Spent&(1<<I)) || !VMNav::Threatens(*S,F,Marks[I],Here,&Delay)) continue;
                if(Delay>0) Soonest=FMath::Min(Soonest,Delay);
            }
        }
        if(Soonest<.21f)
        {
            const auto Axes=P->GetActorRotation().UnrotateVector(Move);
            if(P->TryDash(Axes.X,Axes.Y))
                UE_LOG(LogTemp,Display,TEXT("VM DEEP DASH world=%d leg=%d"),S->Run.World,S->Run.Leg);
        }
        else if(Soonest<.39f) Move=FVector::ZeroVector;
    }
    if(Deep && S->Run.Boss() && !VMArena::Safe(S,P))
    {
        const auto& R=S->Run;
        const int Dest=R.Destination();
        if(Dest==1 || ((Dest==2 || Dest==7) && VMVisit::AlternateBoss(R)))
            Task.Jump=VMArena::UntilHit(R)<.42f;
        else if(Dest!=2 && Move.IsNearlyZero())
        {
            // Follow the warning outwards. Slide around cover rather than
            // continually pushing into a wall as the timer counts down.
            const FVector Away=(Here-R.ArenaPoint).GetSafeNormal2D(UE_SMALL_NUMBER,FVector::ForwardVector);
            for(int Angle:{0,45,-45,90,-90,135,-135,180})
            {
                const FVector Dir=Away.RotateAngleAxis(Angle,FVector::UpVector);
                if(VMNav::Walkable(S->Level,Here,Here+Dir*180,40)){Move=Dir;break;}
            }
        }
    }
    if(Move.IsNearlyZero())
    {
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
            if(DeepTask) Goal=Task.Goal;
            else if(Hold && !ShootNode)
                for(const auto& N:VMObjective::Nodes(S))
                    if(N.Active && !N.Complete){Goal=N.Pos;break;}
            if(!ShootNode && !Task.Melee && FVector::Dist2D(Here,Goal)>(DeepTask?85.:Hold?140.:50.))
                Move=(S->Waypoint(Here,Goal,55)-Here).GetSafeNormal2D();
        }
        else if(Partners && Target && Target->Arrival>=1)
        {
            // Move into spell range between telegraphs. With only a blade
            // match, approach a normal enemy closely enough for a swipe.
            const double Range=Partners==(1<<2) && !Target->Boss?185.:1550.;
            if(FVector::Dist2D(Here,Target->Pos)>Range)
                Move=(S->Waypoint(Here,Target->Pos,55)-Here).GetSafeNormal2D();
        }
    }
    if(!Move.IsNearlyZero()) P->AddMovementInput(Move);

    const bool Banking=!ShootNode && !Task.Melee && P->Kit.Conversion==VMConversion::Bank && Target && Target->Arrival>=1 &&
        VMCampaignInput::FloorShot(*S,TargetIndex,Eye,AimAt);
    bool Aligned=false;
    if(Target || ShootNode || Task.Melee || !Move.IsNearlyZero())
    {
        FRotator Look=(Target || ShootNode || Task.Melee)?(AimAt-Eye).Rotation():Move.Rotation();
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
    const bool Protect=Ready && Target && Target->Arrival>=1 && P->Kit.Barrier<=8;
    const bool Glyph=Protect && P->Kit.Power==7 && P->Grenade<=0;
    const bool PulseReady=Protect && !Glyph && P->Kit.Op==1 && P->Skill<=0;
    // Schedule identical attempts with or without the effect enabled. Allow
    // time to land a follow-up and recover before spending the next primer.
    int Action=0;
    if(Links && Ready && Target && Target->Arrival>=1 && !ShootNode && !Task.Melee &&
        !Task.Race && !Glyph && Aligned && P->Kit.Ammo>0)
    {
        static int Room=INDEX_NONE;
        static float Next=0;
        if(Room!=S->Run.Serial){Room=S->Run.Serial; Next=0;}
        const auto& Blade=VMMelee::Stats[P->Kit.Blade];
        const double Distance=FVector::Dist(Eye,AimAt);
        const bool Swing=Distance<Blade.Reach+.75f*Blade.Radius;
        const bool Pulse=P->Skill<=0 && Closest<620;
        const bool Cast=P->Grenade<=0 && Distance<1775;
        if(S->RunClock>=Next)
        {
            if(Swing && (Partners&(1<<2))) Action=2;
            else if(Pulse && (Partners&(1<<3))) Action=3;
            else if(Cast && (Partners&(1<<1))) Action=1;
            if(Action)
            {
                Next=S->RunClock+VMLink::Cooldown+1.5f;
                UE_LOG(LogTemp,Display,TEXT("VM DEEP PRIMER world=%d leg=%d slot=%d element=%d"),
                    S->Run.World,S->Run.Leg,Action,VMLink::Element(P->Kit));
            }
        }
        if(!Action && Pulse && !(Partners&(1<<3))) Action=3;
        if(!Action && Cast && !(Partners&(1<<1))) Action=1;
    }
    const bool Aim=Ready && !Action && (Target || ShootNode) && !Glyph && !PulseReady && !Task.Melee && !Task.Race && P->Kit.Ammo>0;
    if(Deep)
    {
        Key(VM::JumpKey,Task.Jump && P->GetCharacterMovement()->IsMovingOnGround());
        Key(VM::MeleeKey,Action==2 || (Ready && Task.Melee && Aligned && !Glyph && !PulseReady));
    }
    Key(VM::CastKey,Glyph || Action==1);
    Key(VM::SkillKey,PulseReady || Action==3);
    Key(VM::ReloadKey,Ready && !Glyph && !PulseReady && !Task.Melee && P->Kit.Ammo==0);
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
