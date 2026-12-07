#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SprintTorch.generated.h"

class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMeshComponent;

UCLASS()
class SPRINTDEMO_API ASprintTorch : public AActor
{
    GENERATED_BODY()

public:
    ASprintTorch();
    virtual void Tick(float DeltaSeconds) override;

    static constexpr float Capacity = 60.f;
    float GetFuel() const { return Fuel; }
    bool IsLit() const { return bLit; }
    bool Illuminates(const AActor& Target) const;
    void Toggle();

    UFUNCTION()
    void RefillAtBrazier();

protected:
    virtual void BeginPlay() override;

private:
    void UpdateLight();

    UPROPERTY(VisibleAnywhere, Category="Torch")
    TObjectPtr<UStaticMeshComponent> Ember;

    UPROPERTY(VisibleAnywhere, Category="Torch")
    TObjectPtr<UPointLightComponent> Light;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> EmberMaterial;

    UPROPERTY(VisibleInstanceOnly, Category="Torch")
    float Fuel = Capacity;

    UPROPERTY(VisibleInstanceOnly, Category="Torch")
    bool bLit = false;
};
