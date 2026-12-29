// Copyright Epic Games, Inc. All Rights Reserved.


#include "WEVORAPlayerController.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"
#include "Blueprint/UserWidget.h"
#include "WEVORA.h"
#include "Widgets/Input/SVirtualJoystick.h"
#include "UI/WEVORAReticleWidget.h"
#include "Debug/WEVORARenderDebugWidget.h"
#include "InputCoreTypes.h"

void AWEVORAPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (IsLocalPlayerController() && bShowSpellReticle)
	{
		SpellReticleWidget = CreateWidget<UWEVORAReticleWidget>(this);
		if (SpellReticleWidget)
		{
			SpellReticleWidget->ForceVolatile(true);
			SpellReticleWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
			SpellReticleWidget->AddToPlayerScreen(10);
		}
	}

	// only spawn touch controls on local player controllers
	if (IsLocalPlayerController() && ShouldUseTouchControls())
	{
		// spawn the mobile controls widget
		MobileControlsWidget = CreateWidget<UUserWidget>(this, MobileControlsWidgetClass);

		if (MobileControlsWidget)
		{
			// add the controls to the player screen
			MobileControlsWidget->AddToPlayerScreen(0);

		} else {

			UE_LOG(LogWEVORA, Error, TEXT("Could not spawn mobile controls widget."));

		}

	}
}

void AWEVORAPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

#if !UE_BUILD_SHIPPING
	if (IsLocalPlayerController() && InputComponent)
	{
		InputComponent->BindKey(EKeys::F10, IE_Pressed, this, &AWEVORAPlayerController::ToggleRenderDebugPanel);
	}
#endif

	// only add IMCs for local player controllers
	if (IsLocalPlayerController())
	{
		// Add Input Mapping Contexts
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			for (UInputMappingContext* CurrentContext : DefaultMappingContexts)
			{
				Subsystem->AddMappingContext(CurrentContext, 0);
			}

			// only add these IMCs if we're not using mobile touch input
			if (!ShouldUseTouchControls())
			{
				for (UInputMappingContext* CurrentContext : MobileExcludedMappingContexts)
				{
					Subsystem->AddMappingContext(CurrentContext, 0);
				}
			}
		}
	}
}

bool AWEVORAPlayerController::ShouldUseTouchControls() const
{
	// are we on a mobile platform? Should we force touch?
	return SVirtualJoystick::ShouldDisplayTouchInterface() || bForceTouchControls;
}

void AWEVORAPlayerController::ToggleRenderDebugPanel()
{
#if !UE_BUILD_SHIPPING
	if (!IsLocalPlayerController())
	{
		return;
	}

	if (RenderDebugWidget)
	{
		// Removing from parent triggers NativeDestruct -> EndDebugSession -> full CVar restore.
		RenderDebugWidget->RemoveFromParent();
		RenderDebugWidget = nullptr;

		FInputModeGameOnly GameMode;
		SetInputMode(GameMode);
		bShowMouseCursor = false;
	}
	else
	{
		RenderDebugWidget = CreateWidget<UWEVORARenderDebugWidget>(this);
		if (RenderDebugWidget)
		{
			RenderDebugWidget->AddToPlayerScreen(100);
			FInputModeGameAndUI InputMode;
			InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
			InputMode.SetHideCursorDuringCapture(false);
			SetInputMode(InputMode);
			bShowMouseCursor = true;
		}
	}
#endif
}
