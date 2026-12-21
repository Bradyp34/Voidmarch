#include "VMGame.h"
#include "VMesh.h"

// The throw follows the ray selected by the camera. Pick an initial velocity
// that lands at the aim point under the current world's gravity.
void AVMState::Toss_Implementation(AVMPilot* Pilot, FVector_NetQuantize10 A, FVector_NetQuantize10 B, int32 Type, int32 Room)
{
    if(!IsValid(Pilot) || Run.Serial!=Room || Type<0 || Type>1) return;
    FVMThrown& Shot=Thrown.AddDefaulted_GetRef();
    Shot.Pilot=Pilot;
    Shot.Type=Type;
    Shot.At=A;
    Shot.Gravity=Run.World==1?1030:Run.World==4?1205:1607;
    Shot.Duration=FMath::Clamp(float(FVector::Dist(A,B))/(Type==0?2050.f:2460.f),.22f,1.f);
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
        float Before=Shot.Age;
        Shot.Age+=Dt;
        if(Shot.Age<=0) continue;
        if(Before<=0 && Shot.Visual.IsValid())
        {
            Shot.Visual->SetActorHiddenInGame(false);
            Sound(14,.46f,1.46f);
        }
        bool Landed=false;
        // Sweep the arc in small steps, including on a low frame rate.
        float Frame=FMath::Min(Shot.Age,Shot.Duration)-FMath::Max(0.f,Before);
        while(Frame>0 && !Landed)
        {
            float Step=FMath::Min(Frame,.0125f);
            FVector Delta=Shot.Velocity*Step-FVector(0,0,.5f*Shot.Gravity*Step*Step);
            Shot.Velocity.Z-=Shot.Gravity*Step;
            float Length=Delta.Size();
            FVector Axis=Delta.GetSafeNormal();
            float Allowed=Trace(Shot.At,Axis,Length);
            Landed=Allowed+.01f<Length;
            Shot.At+=Axis*(Landed?FMath::Max(0.f,Allowed-2):Allowed);
            Frame-=Step;
        }
        if(Shot.Visual.IsValid())
            Shot.Visual->SetActorLocationAndRotation(Shot.At,FRotator(540*Shot.Age,180*Shot.Age,245*Shot.Age));
        if(!Landed && Shot.Age<Shot.Duration) continue;
        if(HasAuthority())
        {
            bool Arc=Shot.Type==1;
            Burst(Shot.At,(Arc?495:428)*FMath::Sqrt(Shot.Factor),(Arc?165:204)*Shot.Factor,Arc?VM::Shock:VM::Kinetic,Shot.Pilot.Get());
        }
        if(Shot.Visual.IsValid()) Shot.Visual->Destroy();
        Thrown.RemoveAtSwap(J);
    }
}
