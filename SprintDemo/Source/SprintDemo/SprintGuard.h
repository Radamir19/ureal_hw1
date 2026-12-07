#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "GameFramework/Character.h"
#include "Perception/AIPerceptionTypes.h"
#include "SprintGuard.generated.h"

class UBehaviorTree;
class UMaterialInstanceDynamic;

enum class ESprintGuardState : uint8
{
    Patrol,
    Investigate,
    Chase,
    Repelled,
    Dissolving
};

UCLASS()
class SPRINTDEMO_API ASprintGuard : public ACharacter
{
    GENERATED_BODY()

public:
    ASprintGuard();
    ESprintGuardState GetGuardState() const;
    virtual void Tick(float DeltaSeconds) override;

    static constexpr float MaxHealth = 100.f;
    static constexpr float LightDamagePerSecond = 25.f;
    static constexpr float DissolveDuration = 1.5f;
    float GetHealth() const { return Health; }
    bool IsInTorchlight() const { return bInTorchlight; }

protected:
    virtual void BeginPlay() override;

private:
    UPROPERTY(VisibleInstanceOnly, Category="Ghost")
    float Health = MaxHealth;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> GhostMaterial;

    bool bInTorchlight = false;
    float DissolveElapsed = 0.f;
};

UCLASS()
class SPRINTDEMO_API ASprintGuardController : public AAIController
{
    GENERATED_BODY()

public:
    ASprintGuardController();
    TOptional<FVector> ConsumeSprintNoise();
    ESprintGuardState GetGuardState() const;

protected:
    virtual void OnPossess(APawn* InPawn) override;
    virtual void OnUnPossess() override;

private:
    UFUNCTION()
    void OnNoisePerceived(AActor* Actor, FAIStimulus Stimulus);

    UPROPERTY(Transient)
    TObjectPtr<UBehaviorTree> GuardTree;

    TOptional<FVector> PendingSprintNoise;
};
