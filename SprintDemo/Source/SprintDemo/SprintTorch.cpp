#include "SprintTorch.h"
#include "SprintBrazier.h"
#include "SprintNightMaterials.h"
#include "CollisionQueryParams.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

ASprintTorch::ASprintTorch()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Grip")));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

    UStaticMeshComponent* Handle = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Handle"));
    Handle->SetMobility(EComponentMobility::Movable);
    Handle->SetupAttachment(RootComponent);
    Handle->SetStaticMesh(Cylinder.Object);
    Handle->SetRelativeScale3D(FVector(0.065, 0.065, 0.38));
    Handle->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Handle->SetCanEverAffectNavigation(false);

    Ember = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ember"));
    Ember->SetMobility(EComponentMobility::Movable);
    Ember->SetupAttachment(RootComponent);
    Ember->SetStaticMesh(Sphere.Object);
    Ember->SetRelativeLocation(FVector(0, 0, 22));
    Ember->SetRelativeScale3D(FVector(0.13, 0.13, 0.22));
    Ember->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Ember->SetCanEverAffectNavigation(false);
    Ember->SetCastShadow(false);

    Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Torchlight"));
    Light->SetupAttachment(RootComponent);
    Light->SetRelativeLocation(FVector(0, 0, 28));
    Light->SetMobility(EComponentMobility::Movable);
    Light->SetIntensityUnits(ELightUnits::Lumens);
    Light->SetLightColor(FLinearColor(1.f, 0.51f, 0.17f));
    Light->SetVisibility(false);
}

void ASprintTorch::BeginPlay()
{
    Super::BeginPlay();
    if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, SprintNightMaterials::Ember))
    {
        EmberMaterial = Ember->CreateDynamicMaterialInstance(0, Material);
    }
    UpdateLight();
}

void ASprintTorch::Toggle()
{
    bLit = !bLit && Fuel > 0.f;
    UpdateLight();
}

void ASprintTorch::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!bLit) return;
    Fuel = FMath::Max(0.f, Fuel - DeltaSeconds);
    bLit = Fuel > 0.f;
    UpdateLight();
}

void ASprintTorch::UpdateLight()
{
    const float Fraction = Fuel / Capacity;
    Light->SetAttenuationRadius(FMath::Lerp(260.f, 900.f, Fraction));
    Light->SetIntensity(bLit ? FMath::Lerp(180.f, 5600.f, Fraction) : 0.f);
    Light->SetVisibility(bLit);
    if (EmberMaterial)
    {
        EmberMaterial->SetScalarParameterValue(SprintNightMaterials::Heat, bLit ? FMath::Lerp(1.0f, 8.f, Fraction) : 0.025f);
    }
    SetActorTickEnabled(bLit);
}

void ASprintTorch::RefillAtBrazier()
{
    const AActor* Carrier = GetParentActor();
    if (!Carrier) return;
    const FVector Position = Carrier->GetActorLocation();
    const ASprintBrazier* Fire = ASprintBrazier::FindShelter(*GetWorld(), Position);
    if (Fire && Fire->CanRefillFrom(Position))
    {
        Fuel = Capacity;
        UpdateLight();
    }
}

bool ASprintTorch::Illuminates(const AActor& Target) const
{
    const FVector Origin = Light->GetComponentLocation();
    if (!bLit || FVector::DistSquared(Origin, Target.GetActorLocation()) > FMath::Square(Light->AttenuationRadius))
    {
        return false;
    }
    FCollisionQueryParams Query(SCENE_QUERY_STAT(SprintTorchVisibility), false, this);
    Query.AddIgnoredActor(GetParentActor());
    Query.AddIgnoredActor(&Target);
    return !GetWorld()->LineTraceTestByChannel(Origin, Target.GetActorLocation(), ECC_Visibility, Query);
}
