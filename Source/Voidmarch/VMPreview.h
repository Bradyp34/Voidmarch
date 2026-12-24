#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VMPreview.generated.h"

class UProceduralMeshComponent;

// Editor-only layout explorer. The runtime game resolves its own seed at deployment.
UCLASS()
class AVMPreview : public AActor
{
    GENERATED_BODY()
public:
    AVMPreview();
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void PostRegisterAllComponents() override;
    UPROPERTY(EditAnywhere,Category="Generator",meta=(ClampMin="-1",ClampMax="9",ToolTip="-1 orbital base, 0 Earth, 1 Luna, 2 Mars, 3 Europa, 4 Belt, 5 Ruins, 6 Deimos, 7 Io, 8 Titan, 9 Neptune"))
    int32 Planet=0;
    UPROPERTY(EditAnywhere,Category="Generator") int32 Seed=481537;
    UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> Geometry;
    int32 LastPlanet=-2,LastSeed=0;
    void RenderPreview();
};
