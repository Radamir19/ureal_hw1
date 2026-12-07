#include "SprintBrazier.h"
#include "SprintNightMaterials.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "NavAreas/NavArea_Null.h"
#include "NavModifierComponent.h"
#include "UObject/ConstructorHelpers.h"

ASprintBrazier::ASprintBrazier()
{
    // The modifier cuts paths around the sanctuary. The ghost-only collision
    // boundary also holds while dynamic navigation tiles are rebuilding.
    UBoxComponent* Ward = CreateDefaultSubobject<UBoxComponent>(TEXT("Sanctuary"));
    SetRootComponent(Ward);
    Ward->SetMobility(EComponentMobility::Static);
    Ward->InitBoxExtent(FVector(WardHalfWidth, WardHalfWidth, 220.f));
    Ward->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Ward->SetCollisionResponseToAllChannels(ECR_Ignore);
    Ward->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Block);
    Ward->SetGenerateOverlapEvents(false);
    UNavModifierComponent* Modifier = CreateDefaultSubobject<UNavModifierComponent>(TEXT("SanctuaryNavigation"));
    Modifier->SetAreaClass(UNavArea_Null::StaticClass());

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    auto MakeMesh = [&](FName Name, UStaticMesh* Mesh, float Height, const FVector& Scale)
    {
        UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Part->SetMobility(EComponentMobility::Static);
        Part->SetupAttachment(Ward);
        Part->SetStaticMesh(Mesh);
        Part->SetRelativeLocation(FVector(0, 0, Height));
        Part->SetRelativeScale3D(Scale);
        Part->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
        Part->SetCanEverAffectNavigation(false);
        return Part;
    };
    MakeMesh(TEXT("Plinth"), Cylinder.Object, 15.f, FVector(0.9, 0.9, 0.3));
    MakeMesh(TEXT("Column"), Cylinder.Object, 60.f, FVector(0.38, 0.38, 0.8));
    MakeMesh(TEXT("FireBowl"), Sphere.Object, 104.f, FVector(1.05, 1.05, 0.38));
    Flame = MakeMesh(TEXT("Flame"), Sphere.Object, 136.f, FVector(0.55, 0.55, 0.76));
    Flame->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Flame->SetCastShadow(false);

    UPointLightComponent* Fire = CreateDefaultSubobject<UPointLightComponent>(TEXT("Firelight"));
    Fire->SetupAttachment(Ward);
    Fire->SetMobility(EComponentMobility::Movable);
    Fire->SetRelativeLocation(FVector(0, 0, 171));
    Fire->SetIntensityUnits(ELightUnits::Lumens);
    Fire->SetLightColor(FLinearColor(1.f, 0.38f, 0.10f));
    Fire->SetIntensity(8500.f);
    Fire->SetAttenuationRadius(650.f);
}

void ASprintBrazier::BeginPlay()
{
    Super::BeginPlay();
    if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, SprintNightMaterials::Ember))
    {
        Flame->SetMaterial(0, Material);
    }
}

bool ASprintBrazier::Shelters(const FVector& Location) const
{
    const FVector Local = GetActorTransform().InverseTransformPosition(Location);
    return FMath::Abs(Local.X) <= WardHalfWidth && FMath::Abs(Local.Y) <= WardHalfWidth && FMath::Abs(Local.Z) <= 220.f;
}

const ASprintBrazier* ASprintBrazier::FindShelter(const UWorld& World, const FVector& Location)
{
    for (TActorIterator<ASprintBrazier> It(&World); It; ++It)
    {
        if (It->Shelters(Location)) return *It;
    }
    return nullptr;
}

bool ASprintBrazier::CanRefillFrom(const FVector& Location) const
{
    return Shelters(Location) && FVector::DistSquared2D(GetActorLocation(), Location) <= FMath::Square(RefillRadius);
}
