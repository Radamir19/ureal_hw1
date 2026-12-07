#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SprintBrazier.generated.h"

class UStaticMeshComponent;

UCLASS()
class SPRINTDEMO_API ASprintBrazier : public AActor
{
    GENERATED_BODY()

public:
    ASprintBrazier();
    static constexpr float WardHalfWidth = 300.f;
    static constexpr float RefillRadius = 210.f;
    bool Shelters(const FVector& Location) const;
    bool CanRefillFrom(const FVector& Location) const;
    static const ASprintBrazier* FindShelter(const UWorld& World, const FVector& Location);

protected:
    virtual void BeginPlay() override;

private:
    UPROPERTY(VisibleAnywhere, Category="Brazier")
    TObjectPtr<UStaticMeshComponent> Flame;
};
