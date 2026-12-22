#include "VMGame.h"
#include "VMesh.h"
#include "VMAbility.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Engine/World.h"

namespace VMFlight
{
constexpr float Hull=6.f;

// Monsters are animated meshes without collision. Sweep their gameplay
// volumes along the same segment as the scenery and take the nearest hit.
double FirstFoe(const TArray<FVMFoe>& Foes,FVector From,FVector Delta)
{
    const double Length=Delta.Size();
    if(Length<UE_SMALL_NUMBER) return 2.;
    const FVector Axis=Delta/Length;
    double Earliest=2.;
    for(const auto& F:Foes)
    {
        if(F.HP<=0) continue;
        const FVector Center=F.Pos+FVector(0,0,(F.Type==0?42:100)*F.Size());
        const double Radius=Hull+((F.Type==0?42:F.Type==1?64:48)+(F.Shield>0?10:0))*F.Size();
        const FVector To=Center-From;
        const double Along=To|Axis;
        const double Disc=Radius*Radius-(To^Axis).SizeSquared();
        if(Disc<0) continue;
        const double Half=FMath::Sqrt(Disc);
        if(Along+Half>=0) Earliest=FMath::Min(Earliest,FMath::Max(0.,Along-Half)/Length);
    }
    return Earliest;
}

bool Advance(AVMState* State,FVMThrown& Shot,float Remaining)
{
    const FCollisionShape Sphere=FCollisionShape::MakeSphere(Hull);
    const FCollisionObjectQueryParams Scenery(ECC_WorldStatic);
    const FVector Gravity(0,0,-Shot.Gravity);
    while(Remaining>0 && !Shot.Resting)
    {
        const float Step=FMath::Min(Remaining,1.f/120.f);
        const FVector Delta=(Shot.Velocity+Gravity*(.5*Step))*Step;
        FHitResult Hit;
        const bool Blocked=State->GetWorld()->SweepSingleByObjectType(Hit,Shot.At,Shot.At+Delta,
            FQuat::Identity,Scenery,Sphere);
        const double FoeTime=FirstFoe(State->Foes,Shot.At,Delta);
        if(FoeTime<=1. && (!Blocked || FoeTime<Hit.Time))
        {
            Shot.At+=Delta*FoeTime;
            Shot.Normal=FVector::ZeroVector; // Body hit, no ground residue.
            return true;
        }
        if(!Blocked)
        {
            Shot.At+=Delta;
            Shot.Velocity+=Gravity*Step;
            Remaining-=Step;
            continue;
        }

        // Keep the burst just outside the surface so cover still blocks it.
        // Work off the sphere centre, not the point on the face of the wall.
        const FVector Normal=Hit.Normal.GetSafeNormal();
        Shot.At+=Delta*Hit.Time+Normal*(.2+Hit.PenetrationDepth);
        Shot.Normal=Normal;
        if(Shot.Type==1 || Normal.IsNearlyZero()) return true;
        Shot.Velocity+=Gravity*(Step*Hit.Time);
        const double Speed=Shot.Velocity|Normal;
        if(Speed<0)
        {
            const FVector Tangent=Shot.Velocity-Normal*Speed;
            Shot.Velocity=Tangent*.68-Normal*(Speed*.36);
            if(Speed<-90) VMAbility::FlightCue(State,Shot.At,Shot.Type,true);
            ++Shot.Bounces;
        }
        // Bound repeated zero-time contacts in corners. A resting grenade
        // stays armed until the fuse, even when the physics step is skipped.
        if(Shot.Bounces>=8 || (Normal.Z>.65 && Shot.Velocity.SizeSquared()<100.*100.))
        {
            Shot.Velocity=FVector::ZeroVector;
            Shot.Resting=true;
        }
        Remaining-=FMath::Max(Step*Hit.Time,.0005f);
    }
    return false;
}
}

// The throw follows the ray selected by the camera. Pick an initial velocity
// that lands at the aim point under the current world's gravity.
void AVMState::Toss_Implementation(AVMPilot* Pilot, FVector_NetQuantize10 A, FVector_NetQuantize10 B, int32 Type, int32 Room)
{
    if(!IsValid(Pilot) || Run.Serial!=Room || Type<0 || Type>1) return;
    FVMThrown& Shot=Thrown.AddDefaulted_GetRef();
    Shot.Pilot=Pilot;
    Shot.Type=Type;
    Shot.Room=Room;
    Shot.At=A;
    Shot.Gravity=Run.World==1?1030:Run.World==4?1205:1607;
    Shot.Duration=FMath::Clamp(float(FVector::Dist(A,B))/(Type==0?2050.f:2460.f),.22f,1.f);
    Shot.Fuse=Type==0?FMath::Clamp(Shot.Duration+.22f,.62f,1.12f):Shot.Duration+.05f;
    Shot.Velocity=(B-A)/Shot.Duration+FVector(0,0,.5f*Shot.Gravity*Shot.Duration);
    Shot.Factor=Pilot->Kit.Payload;
    auto* Obj=GetWorld()->SpawnActor<AActor>();
    auto* Root=NewObject<USceneComponent>(Obj);
    Obj->SetRootComponent(Root);
    Root->RegisterComponent();
    Obj->SetActorLocation(A);
    FVMesh Shape;
    VMArmory::PowerModel(Shape,Type);
    Shape.Attach(Root,false);
    Obj->SetActorHiddenInGame(true);
    Shot.Visual=Obj;
}
void AVMState::Flight(float Dt)
{
    for(int J=Thrown.Num()-1; J>=0; --J)
    {
        auto& Shot=Thrown[J];
        if(Shot.Room!=Run.Serial)
        {
            if(Shot.Visual.IsValid()) Shot.Visual->Destroy();
            Thrown.RemoveAtSwap(J);
            continue;
        }
        float Before=Shot.Age;
        Shot.Age+=Dt;
        if(Shot.Age<=0) continue;
        if(Before<=0)
        {
            if(Shot.Visual.IsValid()) Shot.Visual->SetActorHiddenInGame(false);
            VMAbility::FlightCue(this,Shot.At,Shot.Type,false);
        }
        const float Frame=FMath::Min(Shot.Age,Shot.Fuse)-FMath::Max(0.f,Before);
        const bool Contact=VMFlight::Advance(this,Shot,Frame);
        if(Shot.Visual.IsValid())
        {
            Shot.Visual->SetActorLocation(Shot.At);
            if(!Shot.Resting) Shot.Visual->SetActorRotation(FRotator(540*Shot.Age,180*Shot.Age,245*Shot.Age));
        }
        if(!Contact && Shot.Age<Shot.Fuse) continue;
        // Remove the flight before dispatching effects or damage. A second
        // contact or another frame can never resolve the same throw twice.
        const FVMThrown Impact=Shot;
        if(Shot.Visual.IsValid()) Shot.Visual->Destroy();
        Thrown.RemoveAtSwap(J);
        if(HasAuthority() && Impact.Room==Run.Serial)
        {
            const bool Arc=Impact.Type==1;
            const float Radius=(Arc?495:428)*FMath::Sqrt(Impact.Factor);
            const FVector Normal=Contact || Impact.Resting?Impact.Normal:Level.FloorNormal(Impact.At);
            AbilityImpact(Impact.Pilot.Get(),Impact.Type,Impact.At,Radius,Impact.Room,Normal);
            Burst(Impact.At,Radius,(Arc?165:204)*Impact.Factor,Arc?VM::Shock:VM::Kinetic,Impact.Pilot.Get(),false,true);
        }
    }
}
