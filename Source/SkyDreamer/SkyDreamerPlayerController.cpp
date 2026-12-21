// Copyright Epic Games, Inc. All Rights Reserved.
// Use of this file is governed by the Unreal Engine End User License Agreement in LICENSE.txt (https://www.unrealengine.com/eula), unless a custom license from Epic governs your use.


#include "SkyDreamerPlayerController.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"
#include "Blueprint/UserWidget.h"
#include "Engine/GameViewportClient.h"
#include "Kismet/KismetSystemLibrary.h"
#include "SkyDreamer.h"
#include "SkyDreamerPauseMenu.h"
#include "SkyDreamerSky.h"
#include "SkyDreamerWeather.h"
#include "TimerManager.h"
#include "Widgets/Input/SVirtualJoystick.h"

void ASkyDreamerPlayerController::BeginPlay()
{
	Super::BeginPlay();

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

			UE_LOG(LogSkyDreamer, Error, TEXT("Could not spawn mobile controls widget."));

		}

	}
}

void ASkyDreamerPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &ASkyDreamerPlayerController::OpenPauseMenu);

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

bool ASkyDreamerPlayerController::ShouldUseTouchControls() const
{
	// are we on a mobile platform? Should we force touch?
	return SVirtualJoystick::ShouldDisplayTouchInterface() || bForceTouchControls;
}

void ASkyDreamerPlayerController::OpenPauseMenu()
{
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (PauseMenu || !Viewport)
	{
		return;
	}
	PauseMenu = SNew(SSkyDreamerPauseMenu)
		.Weather(GetWorld()->GetSubsystem<USkyDreamerWeather>())
		.Sky(GetWorld()->GetSubsystem<USkyDreamerSky>())
		.OnResume(FSimpleDelegate::CreateUObject(this, &ASkyDreamerPlayerController::ClosePauseMenu))
		.OnQuit(FSimpleDelegate::CreateUObject(this, &ASkyDreamerPlayerController::QuitGame));
	Viewport->AddViewportWidgetContent(PauseMenu.ToSharedRef(), 100);
	SetPause(true);
	SetShowMouseCursor(true);
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(PauseMenu);
	SetInputMode(Mode);
}

void ASkyDreamerPlayerController::ClosePauseMenu()
{
	if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport(); Viewport && PauseMenu)
	{
		Viewport->RemoveViewportWidgetContent(PauseMenu.ToSharedRef());
	}
	PauseMenu.Reset();
	SetShowMouseCursor(false);
	SetInputMode(FInputModeGameOnly());
	SetPause(false);

	// Capturing the mouse again reports one huge movement.
	SetIgnoreLookInput(true);
	FTimerHandle Timer;
	GetWorldTimerManager().SetTimer(Timer, FTimerDelegate::CreateWeakLambda(this, [this]() { SetIgnoreLookInput(false); }), 0.2f, false);
}

void ASkyDreamerPlayerController::QuitGame()
{
	UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
}
