#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "SprintArena.h"
#include "SprintBrazier.h"
#include "SprintCharacter.h"
#include "SprintDemoGameMode.h"
#include "SprintGuard.h"
#include "SprintNightMaterials.h"
#include "SprintTorch.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Editor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NavigationData.h"
#include "NavigationSystem.h"
#include "Tests/AutomationEditorCommon.h"

namespace SprintNightTest
{
    void Key(APlayerController& Controller, FKey Button, bool bDown)
    {
        Controller.InputKey(FInputKeyEventArgs::CreateSimulated(Button, bDown ? IE_Pressed : IE_Released, bDown ? 1.f : 0.f));
    }

    void Place(ACharacter& Character, FVector Position)
    {
        Character.GetCharacterMovement()->StopMovementImmediately();
        Character.SetActorLocation(Position, false, nullptr, ETeleportType::TeleportPhysics);
    }

    bool HasWardDetour(UWorld& World, ASprintBrazier& Brazier)
    {
        UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(&World);
        const ANavigationData* Data = Nav ? Nav->GetDefaultNavDataInstance(FNavigationSystem::DontCreate) : nullptr;
        const FVector Center = Brazier.GetActorLocation();
        const FVector Extent(35, 35, 130);
        FNavLocation Inside, Left, Right;
        if (!Data || Nav->ProjectPointToNavigation(Center, Inside, Extent, Data) ||
            !Nav->ProjectPointToNavigation(Center - FVector(445, 0, 0), Left, Extent, Data) ||
            !Nav->ProjectPointToNavigation(Center + FVector(445, 0, 0), Right, Extent, Data))
        {
            return false;
        }
        FPathFindingQuery Query(&Brazier, *Data, Left.Location, Right.Location);
        Query.SetAllowPartialPaths(false);
        const FPathFindingResult Path = Nav->FindPathSync(Query);
        return Path.IsSuccessful() && Path.Path.IsValid() && Path.Path->GetPathPoints().Num() > 2;
    }

    class FExerciseNight final : public IAutomationLatentCommand
    {
    public:
        explicit FExerciseNight(FAutomationTestBase& InTest) : Test(InTest) {}

        bool Update() override
        {
            if (Start == 0.0) Start = FPlatformTime::Seconds();
            if (FPlatformTime::Seconds() - Start > 90.0)
            {
                Test.AddError(FString::Printf(TEXT("Night integration timed out at stage %d"), static_cast<int32>(Stage)));
                return true;
            }
            UWorld* World = GEditor ? GEditor->PlayWorld : nullptr;
            ASprintDemoGameMode* Mode = World ? World->GetAuthGameMode<ASprintDemoGameMode>() : nullptr;
            ASprintArena* Arena = Mode ? Mode->GetSprintArena() : nullptr;
            APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
            ASprintCharacter* Player = PC ? Cast<ASprintCharacter>(PC->GetPawn()) : nullptr;
            ASprintTorch* Torch = Player ? Player->GetTorch() : nullptr;
            if (!Arena || !PC || !PC->PlayerInput || !Torch) return false;
            ASprintGuard* Guard = Arena->GetGuard();
            if (Stage == EStage::Destroyed) return !IsValid(Guard);
            if (!IsValid(Guard))
            {
                if (Stage == EStage::Start) return false;
                Test.AddError(TEXT("Ghost disappeared before its dissolve could be observed"));
                return true;
            }
            ASprintGuardController* AI = Cast<ASprintGuardController>(Guard->GetController());
            if (!AI || !AI->GetBlackboardComponent()) return false;
            UPointLightComponent* Light = Torch->FindComponentByClass<UPointLightComponent>();
            UMaterialInstanceDynamic* Skin = Cast<UMaterialInstanceDynamic>(Guard->GetMesh()->GetMaterial(0));
            if (!Light || !Skin)
            {
                Test.AddError(TEXT("Missing torch point light or dynamic ghost skin"));
                return true;
            }

            const FVector Origin = Arena->GetActorLocation();
            const float Now = World->GetTimeSeconds();
            auto Advance = [&](EStage Next)
            {
                Stage = Next;
                StageStart = Now;
                return false;
            };
            switch (Stage)
            {
            case EStage::Start:
            {
                int32 Fires = 0;
                for (TActorIterator<ASprintBrazier> It(World); It; ++It)
                {
                    ++Fires;
                    if (FMath::Abs(It->GetActorLocation().X - Origin.X) < 100.f) Fire = *It;
                }
                Test.TestEqual(TEXT("Three braziers on the original arena"), Fires, 3);
                if (!Test.TestNotNull(TEXT("Central brazier"), Fire.Get())) return true;
                Test.TestTrue(TEXT("A complete path goes around the excluded fire circle"), HasWardDetour(*World, *Fire.Get()));
                Test.TestTrue(TEXT("Translucent ghost skin"), Skin->GetBlendMode() == BLEND_Translucent);
                const USceneComponent* Mount = Torch->GetRootComponent()->GetAttachParent();
                Test.TestTrue(TEXT("Torch follows the player's right hand"), Torch->GetParentActor() == Player && Mount &&
                    Mount->GetAttachParent() == Player->GetMesh() && Mount->GetAttachSocketName() == TEXT("hand_r"));
                const TInlineComponentArray<UStaticMeshComponent*> Parts(Torch);
                for (UStaticMeshComponent* Part : Parts)
                {
                    if (UMaterialInstanceDynamic* Material = Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0))) Ember = Material;
                }
                if (!Test.TestNotNull(TEXT("Dynamic torch ember"), Ember.Get())) return true;
                Test.TestFalse(TEXT("Torch starts off"), Torch->IsLit());
                Test.TestEqual(TEXT("Initial fuel"), Torch->GetFuel(), ASprintTorch::Capacity);
                AI->StopMovement();
                Place(*Guard, Origin + FVector(-270, 0, 100));
                Place(*Player, Origin + FVector(-770, 0, 100));
                Key(*PC, EKeys::F, true);
                return Advance(EStage::Cover);
            }
            case EStage::Cover:
                if (!Torch->IsLit() || Now - StageStart < 0.4f) return false;
                Key(*PC, EKeys::F, false);
                Test.TestTrue(TEXT("F lights both the point light and the ember"), Light->IsVisible() && Light->Intensity > 0.f &&
                    Ember->K2_GetScalarParameterValue(SprintNightMaterials::Heat) > 1.f);
                Test.TestFalse(TEXT("Arena cover blocks torchlight"), Torch->Illuminates(*Guard));
                Test.TestEqual(TEXT("Cover prevents damage"), Guard->GetHealth(), ASprintGuard::MaxHealth);
                AI->StopMovement();
                Place(*Guard, Origin + FVector(300, -620, 100));
                Place(*Player, Origin + FVector(0, -620, 100));
                return Advance(EStage::Exposure);
            case EStage::Exposure:
                if (Guard->GetHealth() > 94.f || Guard->GetGuardState() != ESprintGuardState::Repelled ||
                    AI->GetMoveStatus() == EPathFollowingStatus::Moving) return false;
                Test.TestTrue(TEXT("Material follows remaining HP"), FMath::IsNearlyEqual(
                    Skin->K2_GetScalarParameterValue(SprintNightMaterials::Vitality), Guard->GetHealth() / ASprintGuard::MaxHealth));
                Key(*PC, EKeys::F, true);
                return Advance(EStage::Chase);
            case EStage::Chase:
                if (Torch->IsLit() || Guard->GetGuardState() != ESprintGuardState::Chase) return false;
                Key(*PC, EKeys::F, false);
                Remaining = Torch->GetFuel();
                Test.TestTrue(TEXT("Burning spent fuel"), Remaining < ASprintTorch::Capacity);
                Key(*PC, EKeys::E, true);
                return Advance(EStage::Outside);
            case EStage::Outside:
                if (Now - StageStart < 0.25f) return false;
                Key(*PC, EKeys::E, false);
                Test.TestEqual(TEXT("E away from fire leaves fuel unchanged"), Torch->GetFuel(), Remaining);
                AI->StopMovement();
                Place(*Guard, Fire->GetActorLocation() + FVector(0, 565, 100));
                Place(*Player, Fire->GetActorLocation() + FVector(0, 130, 100));
                return Advance(EStage::Shelter);
            case EStage::Shelter:
                if (Guard->GetGuardState() != ESprintGuardState::Repelled || Now - StageStart < 0.6f) return false;
                Test.TestFalse(TEXT("Ghost stays outside the sanctuary"), Fire->Shelters(Guard->GetActorLocation()));
                Test.TestFalse(TEXT("A brazier protects even with the torch off"), Torch->IsLit());
                Key(*PC, EKeys::E, true);
                return Advance(EStage::Refill);
            case EStage::Refill:
                if (Torch->GetFuel() != ASprintTorch::Capacity) return false;
                Key(*PC, EKeys::E, false);
                Key(*PC, EKeys::F, true);
                return Advance(EStage::BurnOut);
            case EStage::BurnOut:
            {
                if (!Torch->IsLit()) return false;
                Key(*PC, EKeys::F, false);
                const float Brightness = Light->Intensity;
                const float Radius = Light->AttenuationRadius;
                // Advance the production fuel clock without spending a minute of real time in PIE.
                Torch->Tick(ASprintTorch::Capacity * 0.75f);
                Test.TestTrue(TEXT("Less fuel lowers both radius and intensity"), Light->Intensity < Brightness && Light->AttenuationRadius < Radius);
                Torch->Tick(ASprintTorch::Capacity);
                Torch->Toggle();
                Test.TestTrue(TEXT("Empty torch stays dark"), !Torch->IsLit() && !Light->IsVisible() && Torch->GetFuel() == 0.f &&
                    Ember->K2_GetScalarParameterValue(SprintNightMaterials::Heat) < 0.1f);
                Key(*PC, EKeys::E, true);
                return Advance(EStage::Relight);
            }
            case EStage::Relight:
                if (Torch->GetFuel() != ASprintTorch::Capacity) return false;
                Key(*PC, EKeys::E, false);
                AI->StopMovement();
                Place(*Guard, Origin + FVector(300, -620, 100));
                Place(*Player, Origin + FVector(0, -620, 100));
                Key(*PC, EKeys::F, true);
                return Advance(EStage::Banish);
            case EStage::Banish:
            {
                if (Guard->GetGuardState() != ESprintGuardState::Dissolving) return false;
                const float Mask = Skin->K2_GetScalarParameterValue(SprintNightMaterials::Dissolve);
                if (Mask <= 0.f) return false;
                Test.TestTrue(TEXT("Noise dissolve advances while the zero-HP actor still exists"), Guard->GetHealth() == 0.f && Mask < 1.f);
                Key(*PC, EKeys::F, false);
                return Advance(EStage::Destroyed);
            }
            case EStage::Destroyed:
                break;
            }
            return false;
        }

    private:
        enum class EStage { Start, Cover, Exposure, Chase, Outside, Shelter, Refill, BurnOut, Relight, Banish, Destroyed };
        FAutomationTestBase& Test;
        double Start = 0.0;
        EStage Stage = EStage::Start;
        float StageStart = 0.f;
        float Remaining = 0.f;
        TWeakObjectPtr<ASprintBrazier> Fire;
        TWeakObjectPtr<UMaterialInstanceDynamic> Ember;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSprintNightIntegrationTest, "SprintDemo.Integration.NightTorchAndGhost",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSprintNightIntegrationTest::RunTest(const FString& Parameters)
{
    if (!GEditor || GEditor->PlayWorld)
    {
        AddError(TEXT("Start the night test outside a PIE session"));
        return false;
    }
    ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/ThirdPerson/Lvl_ThirdPerson")));
    ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
    ADD_LATENT_AUTOMATION_COMMAND(SprintNightTest::FExerciseNight(*this));
    ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
    return true;
}

#endif
