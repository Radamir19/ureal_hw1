#include "SprintDemoPlayerController.h"
#include "SprintDemo.h"
#include "Blueprint/UserWidget.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "UObject/ConstructorHelpers.h"
#include "Widgets/Input/SVirtualJoystick.h"

ASprintDemoPlayerController::ASprintDemoPlayerController()
{
    static ConstructorHelpers::FObjectFinder<UInputMappingContext> TorchContext(TEXT("/Game/Input/IMC_Torch.IMC_Torch"));
    TorchMappingContext = TorchContext.Object;
}

void ASprintDemoPlayerController::BeginPlay()
{
    Super::BeginPlay();
    if (IsLocalPlayerController() && ShouldUseTouchControls() && MobileControlsWidgetClass)
    {
        MobileControlsWidget = CreateWidget<UUserWidget>(this, MobileControlsWidgetClass);
        if (MobileControlsWidget)
        {
            MobileControlsWidget->AddToPlayerScreen(0);
        }
        else
        {
            UE_LOG(LogSprintDemo, Error, TEXT("Could not create mobile controls."));
        }
    }
}

void ASprintDemoPlayerController::SetupInputComponent()
{
    Super::SetupInputComponent();
    if (!IsLocalPlayerController())
    {
        return;
    }

    UEnhancedInputLocalPlayerSubsystem* Subsystem =
        ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
    if (!Subsystem)
    {
        return;
    }

    if (TorchMappingContext)
    {
        Subsystem->AddMappingContext(TorchMappingContext, 1);
    }
    for (UInputMappingContext* Context : DefaultMappingContexts)
    {
        if (Context)
        {
            Subsystem->AddMappingContext(Context, 0);
        }
    }
    if (!ShouldUseTouchControls())
    {
        for (UInputMappingContext* Context : MobileExcludedMappingContexts)
        {
            if (Context)
            {
                Subsystem->AddMappingContext(Context, 0);
            }
        }
    }
}

bool ASprintDemoPlayerController::ShouldUseTouchControls() const
{
    return SVirtualJoystick::ShouldDisplayTouchInterface() || bForceTouchControls;
}
