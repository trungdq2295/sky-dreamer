// Copyright Epic Games, Inc. All Rights Reserved.
// Use of this file is governed by the Unreal Engine End User License Agreement in LICENSE.txt (https://www.unrealengine.com/eula), unless a custom license from Epic governs your use.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "SkyDreamerCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UAudioComponent;
class ASkyDreamerCampfire;
class ASkyDreamerInteractable;
class ASkyDreamerSeat;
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

	/** The player's own body, only seen while sitting */
	// Transient: a saved copy of the list would hide parts added since.
	UPROPERTY(VisibleAnywhere, Transient, Category="Components")
	TArray<TObjectPtr<UStaticMeshComponent>> Sitter;

	/** The player's own body on foot: seen in the third person view, and its shadow in the first. */
	UPROPERTY(VisibleAnywhere, Transient, Category="Components")
	TArray<TObjectPtr<UStaticMeshComponent>> Walker;
	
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
	TObjectPtr<USoundBase> BreathSound;

	UPROPERTY(EditAnywhere, Category="Sound")
	TArray<TObjectPtr<USoundBase>> SnowSteps;

	UPROPERTY(EditAnywhere, Category="Sound")
	TArray<TObjectPtr<USoundBase>> WoodSteps;

	UPROPERTY(EditAnywhere, Category="Sound")
	TArray<TObjectPtr<USoundBase>> WaterSteps;

	UPROPERTY(EditAnywhere, Category="Sound")
	TArray<TObjectPtr<USoundBase>> SwimStrokes;

	/** Legs, body, head, arms and stick */
	UPROPERTY(EditAnywhere, Category="Sitting")
	TArray<TObjectPtr<UStaticMesh>> SitterMeshes;

	/** Body, head, left and right arm, left and right thigh, left and right shin */
	UPROPERTY(EditAnywhere, Category="Walking")
	TArray<TObjectPtr<UStaticMesh>> WalkerMeshes;

	/** The split wood carried in both arms. */
	UPROPERTY(EditAnywhere, Category="Walking")
	TObjectPtr<UStaticMesh> ArmfulMesh;

	/** A length of trunk carried from a felled tree to the woodpile. */
	UPROPERTY(EditAnywhere, Category="Walking")
	TObjectPtr<UStaticMesh> LogMesh;

	UPROPERTY(VisibleAnywhere, Transient, Category="Components")
	TObjectPtr<UStaticMeshComponent> Armful;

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

public:
	void SitOn(ASkyDreamerSeat* Chosen);

	bool IsCarryingWood() const { return bCarryingWood; }

	bool IsCarryingLog() const { return bCarryingLog; }

	const ASkyDreamerSeat* GetSeat() const { return Seat; }

	/** Stands still at a chopping block, facing the stump, while the arms swing the axe. */
	void StartChopping(const FVector& Feet, float Yaw);

	void StopChopping();

	/** How far the arms are raised from hanging down, in degrees. */
	void SetChopArms(float Pitch) { ChopArms = Pitch; }

	void TakeWood() { bCarryingWood = true; }

	/** Hands over the wood carried, if any. */
	bool GiveWood()
	{
		const bool bHad = bCarryingWood;
		bCarryingWood = false;
		return bHad;
	}

	void TakeLog() { bCarryingLog = true; }

	bool GiveLog()
	{
		const bool bHad = bCarryingLog;
		bCarryingLog = false;
		return bHad;
	}

protected:

	virtual void Tick(float DeltaSeconds) override;

	virtual void Landed(const FHitResult& Hit) override;

	void PlayStep(float Volume);

	void UpdateSwimming();

	void UseOrStand();

	/** F keeps a fish pulled up through the ice. */
	void KeepFish();

	void Zoom(float Steps);

	void ZoomIn() { Zoom(1.f); }

	void ZoomOut() { Zoom(-1.f); }

	void StandUp();

	void UpdateSitting(float DeltaSeconds);

	void UpdateBreath(float DeltaSeconds);

	/** Poses the body on foot: heavy steps, arms hanging, the head lifting to the sky when standing still. */
	void UpdateWalker(float DeltaSeconds);

	/** V switches between looking through the eyes and from behind. */
	void ToggleView();

	bool bThirdPerson = false;

	bool bCarryingWood = false;

	bool bCarryingLog = false;

	bool bChopping = false;

	float ChopArms = 0.f;

	/** How far through the step cycle, in cycles. */
	float WalkPhase = 0.f;

	float StillTime = 0.f;

	float HeadPitch = 0.f;

	float HeadYaw = 0.f;

	/** From 0 walking to 1 running, eased. */
	float Jog = 0.f;

	UPROPERTY()
	TObjectPtr<UAudioComponent> Panting;

	/** Builds up while climbing and fades when resting, 0 to 1. */
	float Effort = 0.f;

	void PoseSitter();

	ASkyDreamerInteractable* FindNearby() const;

	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	/** The seat in use, or null when standing. */
	UPROPERTY()
	TObjectPtr<ASkyDreamerSeat> Seat;

	/** The fire within reach of the seat, if any. */
	UPROPERTY()
	TObjectPtr<ASkyDreamerCampfire> Fire;

	/** Seconds since sitting down. */
	float SitTime = 0.f;

	FVector StoodAt = FVector::ZeroVector;

	/** 0 looks through the eyes, 1 looks from behind the sitter. */
	float SitView = 0.f;

	/** Turns the camera around the sitter without the jumps of the first look. */
	FVector SitCamera = FVector::ZeroVector;

	TSharedPtr<class SWidget> Hint;

	float HintOpacity = 0.f;

	/** Whether the kayak is close enough to land to step out. */
	bool bCanLand = false;

	float LandingCheck = 0.f;

	/** The last text shown, kept while the hint fades out. */
	FText HintText;

	/** How far the camera stays from the sitter: 1 is the usual distance. */
	float SitZoom = 1.f;

	float SitZoomWanted = 1.f;

	/** Tips the camera down when it has to rise over a slope behind the seat. */
	float SitTilt = 0.f;

	/** Things by the seat that the camera may pass through, such as the chair's back. */
	TArray<TObjectPtr<AActor>> SitBeside;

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

