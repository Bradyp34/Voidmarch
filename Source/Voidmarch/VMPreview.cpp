#include "VMPreview.h"
#include "VMesh.h"
#include "VMLevel.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/World.h"
AVMPreview::AVMPreview()
{
    bIsEditorOnlyActor=true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Origin")));
    auto* Sun=CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("PreviewSun"));
    Sun->SetupAttachment(GetRootComponent());
    Sun->SetRelativeRotation(FRotator(-39,-47,0));
    Sun->SetIntensity(4.2f);
    Sun->SetMobility(EComponentMobility::Movable);
    Sun->SetHiddenInGame(true);
    SetActorEnableCollision(false);
    SetActorHiddenInGame(true);
}
void AVMPreview::OnConstruction(const FTransform& X)
{
    Super::OnConstruction(X);
    RenderPreview();
}
void AVMPreview::PostRegisterAllComponents()
{
    Super::PostRegisterAllComponents();
    RenderPreview();
}
void AVMPreview::RenderPreview()
{
#if WITH_EDITOR
    if(!GetWorld() || GetWorld()->WorldType!=EWorldType::Editor || HasAnyFlags(RF_ClassDefaultObject)) return;
    if(IsValid(Geometry) && LastPlanet==Planet && LastSeed==Seed) return;
    if(!IsValid(Geometry))
    {
        Geometry=NewObject<UProceduralMeshComponent>(this,NAME_None,RF_Transient);
        Geometry->SetupAttachment(RootComponent);
        Geometry->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Geometry->SetCanEverAffectNavigation(false);
        Geometry->RegisterComponent();
    }
    LastPlanet=Planet; LastSeed=Seed;
    FVMLevel Site;
    FVMesh Mesh;
    Site.Generate(Seed,Planet,&Mesh);
    Mesh.Apply(Geometry);
#endif
}
