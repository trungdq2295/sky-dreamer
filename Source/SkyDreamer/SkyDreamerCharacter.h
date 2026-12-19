// Copyright Epic Games, Inc. All Rights Reserved.
// Use of this file is governed by the Unreal Engine End User License Agreement in LICENSE.txt (https://www.unrealengine.com/eula), unless a custom license from Epic governs your use.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "SkyDreamerCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UInputAction;
struct FInputActionValue;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

/**
 *  A simple player-controllable third person character
 *  Implements a controllable orbiting camera
 */
UCLASS(abstract)
class ASkyDreamerCharacter : public ACharacter
{
	GENERATED_BODY()

	/** Camera boom positioning the camera behind the character */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USpringArmComponent* CameraBoom;

	/** Follow camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FollowCamera;
	
protected:

	/** Jump Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* JumpAction;

	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* RunAction;

	UPROPERTY(EditAnywhere, Category="Movement", meta=(ForceUnits="cm/s"))
	float WalkSpeed = 180.f;

	UPROPERTY(EditAnywhere, Category="Movement", meta=(ForceUnits="cm/s"))
	float RunSpeed = 450.f;

	UPROPERTY(EditAnywhere, Category="Movement", meta=(ForceUnits="cm/s"))
	float SwimSpeed = 90.f;

	UPROPERTY(EditAnywhere, Category="Movement", meta=(ForceUnits="cm/s"))
	float FastSwimSpeed = 150.f;

	UPROPERTY(EditAnywhere, Category="Movement", meta=(ForceUnits="cm"))
	float WaterLevel = 0.f;

	UPROPERTY(EditAnywhere, Category="Sound")
	TArray<TObjectPtr<USoundBase>> SnowSteps;

	UPROPERTY(EditAnywhere, Category="Sound")
	TArray<TObjectPtr<USoundBase>> WoodSteps;

	UPROPERTY(EditAnywhere, Category="Sound")
	TArray<TObjectPtr<USoundBase>> WaterSteps;

	UPROPERTY(EditAnywhere, Category="Sound")
	TArray<TObjectPtr<USoundBase>> SwimStrokes;

	/** Move Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MoveAction;

	/** Look Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* LookAction;

	/** Mouse Look Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MouseLookAction;

public:

	/** Constructor */
	ASkyDreamerCharacter();	

protected:

	virtual void BeginPlay() override;

	virtual void Tick(float DeltaSeconds) override;

	virtual void Landed(const FHitResult& Hit) override;

	void PlayStep(float Volume);

	void UpdateSwimming();

	/** How far the feet are below the surface. */
	float WaterDepth() const;

	bool bSwimming = false;

	bool bRunning = false;

	float DistanceSinceStep = 0.f;

	int32 LastStep = 0;

	/** Initialize input action bindings */
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

protected:

	/** Called for movement input */
	void Move(const FInputActionValue& Value);

	/** Called for looking input */
	void Look(const FInputActionValue& Value);

public:

	/** Handles move inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoMove(float Right, float Forward);

	/** Handles look inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoLook(float Yaw, float Pitch);

	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoRunStart();

	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoRunEnd();

	/** Handles jump pressed inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpStart();

	/** Handles jump pressed inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpEnd();

public:

	/** Returns CameraBoom subobject **/
	FORCEINLINE class USpringArmComponent* GetCameraBoom() const { return CameraBoom; }

	/** Returns FollowCamera subobject **/
	FORCEINLINE class UCameraComponent* GetFollowCamera() const { return FollowCamera; }
};

