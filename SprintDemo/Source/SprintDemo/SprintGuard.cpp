#include "SprintGuard.h"
#include "SprintCharacter.h"
#include "SprintDemo.h"
#include "SprintGuardBehavior.h"
#include "SprintNightMaterials.h"
#include "SprintTorch.h"
#include "BrainComponent.h"
#include "Animation/AnimInstance.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Hearing.h"
#include "UObject/ConstructorHelpers.h"

ASprintGuard::ASprintGuard()
{
    PrimaryActorTick.bCanEverTick = true;
    AIControllerClass = ASprintGuardController::StaticClass();
    AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
    GetCapsuleComponent()->InitCapsuleSize(34.f, 96.f);
    GetCapsuleComponent()->SetCollisionObjectType(ECC_GameTraceChannel1);
    bUseControllerRotationYaw = false;

    UCharacterMovementComponent* Movement = GetCharacterMovement();
    Movement->MaxWalkSpeed = SprintGuardBehavior::PatrolSpeed;
    Movement->bOrientRotationToMovement = true;
    Movement->RotationRate = FRotator(0.f, 540.f, 0.f);

    static const ConstructorHelpers::FObjectFinder<USkeletalMesh> MeshAsset(
        TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
    static const ConstructorHelpers::FClassFinder<UAnimInstance> AnimationAsset(
        TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed"));
    GetMesh()->SetSkeletalMeshAsset(MeshAsset.Object);
    GetMesh()->SetAnimInstanceClass(AnimationAsset.Class);
    GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -96.f), FRotator(0.f, -90.f, 0.f));
}

void ASprintGuard::BeginPlay()
{
    Super::BeginPlay();
    if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, SprintNightMaterials::Ghost))
    {
        GhostMaterial = UMaterialInstanceDynamic::Create(Material, this);
        for (int32 Slot = 0; Slot < GetMesh()->GetNumMaterials(); ++Slot)
        {
            GetMesh()->SetMaterial(Slot, GhostMaterial);
        }
    }
}

void ASprintGuard::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (Health <= 0.f)
    {
        DissolveElapsed += DeltaSeconds;
        if (GhostMaterial)
        {
            GhostMaterial->SetScalarParameterValue(SprintNightMaterials::Dissolve,
                FMath::Min(DissolveElapsed / DissolveDuration, 1.f));
        }
        if (DissolveElapsed >= DissolveDuration)
        {
            Destroy();
        }
        return;
    }

    const ASprintCharacter* Player = Cast<ASprintCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
    const ASprintTorch* Torch = Player ? Player->GetTorch() : nullptr;
    bInTorchlight = Torch && Torch->Illuminates(*this);
    if (!bInTorchlight) return;

    Health = FMath::Max(0.f, Health - LightDamagePerSecond * DeltaSeconds);
    if (GhostMaterial)
    {
        GhostMaterial->SetScalarParameterValue(SprintNightMaterials::Vitality, Health / MaxHealth);
    }
    if (Health <= 0.f)
    {
        if (AAIController* AI = Cast<AAIController>(GetController()))
        {
            if (UBrainComponent* Brain = AI->GetBrainComponent()) Brain->StopLogic(TEXT("Banished"));
            AI->StopMovement();
        }
        GetCharacterMovement()->DisableMovement();
        SetActorEnableCollision(false);
    }
}

ESprintGuardState ASprintGuard::GetGuardState() const
{
    if (Health <= 0.f) return ESprintGuardState::Dissolving;
    const ASprintGuardController* GuardController = Cast<ASprintGuardController>(GetController());
    return GuardController ? GuardController->GetGuardState() : ESprintGuardState::Patrol;
}

ASprintGuardController::ASprintGuardController()
{
    UAIPerceptionComponent* Hearing = CreateDefaultSubobject<UAIPerceptionComponent>(TEXT("Perception"));
    SetPerceptionComponent(*Hearing);

    UAISenseConfig_Hearing* HearingConfig = CreateDefaultSubobject<UAISenseConfig_Hearing>(TEXT("Hearing"));
    HearingConfig->HearingRange = ASprintCharacter::SprintHearingRange;
    HearingConfig->DetectionByAffiliation.bDetectEnemies = true;
    HearingConfig->DetectionByAffiliation.bDetectFriendlies = true;
    HearingConfig->DetectionByAffiliation.bDetectNeutrals = true;
    Hearing->ConfigureSense(*HearingConfig);
    Hearing->OnTargetPerceptionUpdated.AddDynamic(this, &ASprintGuardController::OnNoisePerceived);
}

void ASprintGuardController::OnPossess(APawn* InPawn)
{
    Super::OnPossess(InPawn);
    if (!GuardTree)
    {
        GuardTree = SprintGuardBehavior::CreateTree(this);
    }

    UBlackboardComponent* Board = nullptr;
    if (UseBlackboard(GuardTree->BlackboardAsset, Board))
    {
        Board->SetValueAsVector(SprintGuardBehavior::Home, GetNavAgentLocation());
        if (RunBehaviorTree(GuardTree))
        {
            return;
        }
    }

    UE_LOG(LogSprintDemo, Error, TEXT("Could not start the guard Behavior Tree."));
}

void ASprintGuardController::OnUnPossess()
{
    PendingSprintNoise.Reset();
    if (UBlackboardComponent* Board = GetBlackboardComponent())
    {
        Board->ClearValue(SprintGuardBehavior::Player);
        Board->ClearValue(SprintGuardBehavior::NoiseLocation);
        Board->ClearValue(SprintGuardBehavior::Destination);
        Board->ClearValue(SprintGuardBehavior::LightBarrier);
    }
    Super::OnUnPossess();
}

void ASprintGuardController::OnNoisePerceived(AActor* Actor, FAIStimulus Stimulus)
{
    if (GetPawn() && IsValid(Actor) && Actor->IsA<ASprintCharacter>() &&
        Stimulus.WasSuccessfullySensed() && Stimulus.Tag == ASprintCharacter::SprintFootstepTag)
    {
        PendingSprintNoise = Stimulus.StimulusLocation;
    }
}

TOptional<FVector> ASprintGuardController::ConsumeSprintNoise()
{
    TOptional<FVector> Noise = PendingSprintNoise;
    PendingSprintNoise.Reset();
    return Noise;
}

ESprintGuardState ASprintGuardController::GetGuardState() const
{
    using namespace SprintGuardBehavior;
    const UBlackboardComponent* Board = GetBlackboardComponent();
    if (Board && Board->GetValueAsBool(LightBarrier)) return ESprintGuardState::Repelled;
    if (Board && IsValid(Board->GetValueAsObject(Player)))
    {
        return ESprintGuardState::Chase;
    }
    return Board && Board->IsVectorValueSet(NoiseLocation) ? ESprintGuardState::Investigate : ESprintGuardState::Patrol;
}
