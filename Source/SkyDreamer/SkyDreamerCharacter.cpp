// Copyright Epic Games, Inc. All Rights Reserved.
// Use of this file is governed by the Unreal Engine End User License Agreement in LICENSE.txt (https://www.unrealengine.com/eula), unless a custom license from Epic governs your use.

#include "SkyDreamerCharacter.h"
#include "Engine/LocalPlayer.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/Controller.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "Engine/StaticMeshActor.h"
#include "Kismet/GameplayStatics.h"
#include "SkyDreamer.h"

// Depth of the feet in cm. The gap between them stops flickering between swimming and walking.
static constexpr float FloatDepth = 146.f;
static constexpr float SwimDepth = 150.f;
static constexpr float StandDepth = 138.f;

ASkyDreamerCharacter::ASkyDreamerCharacter()
{
	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);
		
	// Don't rotate when the controller rotates. Let that just affect the camera.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// Configure character movement
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 500.0f, 0.0f);

	// Note: For faster iteration times these variables, and many more, can be tweaked in the Character Blueprint
	// instead of recompiling to adjust them
	GetCharacterMovement()->JumpZVelocity = 500.f;
	GetCharacterMovement()->AirControl = 0.35f;
	GetCharacterMovement()->MaxWalkSpeed = 500.f;
	GetCharacterMovement()->MinAnalogWalkSpeed = 20.f;
	GetCharacterMovement()->BrakingDecelerationWalking = 2000.f;
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;

	// Create a camera boom (pulls in towards the player if there is a collision)
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 400.0f;
	CameraBoom->bUsePawnControlRotation = true;

	// Create a follow camera
	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	// Note: The skeletal mesh and anim blueprint references on the Mesh component (inherited from Character) 
	// are set in the derived blueprint asset named ThirdPersonCharacter (to avoid direct content references in C++)
}

void ASkyDreamerCharacter::BeginPlay()
{
	Super::BeginPlay();
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;

	CameraBoom->TargetArmLength = 0.f;
	CameraBoom->SocketOffset = FVector::ZeroVector;
	CameraBoom->TargetOffset = FVector(0.f, 0.f, 72.f);
	CameraBoom->bDoCollisionTest = false;
	GetMesh()->SetOwnerNoSee(true);
	GetMesh()->bCastHiddenShadow = true;
	GetMesh()->MarkRenderStateDirty();
	GetCharacterMovement()->BrakingDecelerationFlying = 120.f;
}

void ASkyDreamerCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UpdateSwimming();

	const float Speed = GetVelocity().Size2D();
	if (Speed < 10.f || !(bSwimming || GetCharacterMovement()->IsMovingOnGround()))
	{
		return;
	}
	DistanceSinceStep += Speed * DeltaSeconds;
	if (bSwimming)
	{
		if (DistanceSinceStep >= 130.f)
		{
			DistanceSinceStep = 0.f;
			PlayStep(1.f);
		}
		return;
	}
	const float Running = FMath::GetRangePct(WalkSpeed, RunSpeed, Speed);
	if (DistanceSinceStep >= FMath::Lerp(95.f, 165.f, FMath::Clamp(Running, 0.f, 1.f)))
	{
		DistanceSinceStep = 0.f;
		PlayStep(FMath::Lerp(1.f, 1.3f, FMath::Clamp(Running, 0.f, 1.f)));
	}
}

float ASkyDreamerCharacter::WaterDepth() const
{
	return WaterLevel - (GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
}

void ASkyDreamerCharacter::UpdateSwimming()
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	const float Depth = WaterDepth();
	if (!bSwimming && Depth > SwimDepth)
	{
		const bool bFell = Movement->IsFalling();
		bSwimming = true;
		// Unreal's own swimming needs a water volume, which cannot be made from a script.
		Movement->SetMovementMode(MOVE_Flying);
		DistanceSinceStep = 0.f;
		PlayStep(bFell ? 1.8f : 1.f);
	}
	else if (bSwimming)
	{
		const FVector Location = GetActorLocation();
		FHitResult Bed;
		FCollisionQueryParams Query(NAME_None, false, this);
		const FVector Reach(Location.X, Location.Y, WaterLevel - StandDepth);
		if (Location.Z > Reach.Z && GetWorld()->LineTraceSingleByChannel(Bed, Location, Reach, ECC_Pawn, Query))
		{
			bSwimming = false;
			Movement->SetMovementMode(MOVE_Walking);
		}
	}

	if (bSwimming)
	{
		Movement->MaxFlySpeed = bRunning ? FastSwimSpeed : SwimSpeed;
		const float Bob = 3.f * FMath::Sin(GetWorld()->GetTimeSeconds() * 1.5f);
		Movement->Velocity.Z = FMath::Clamp((Depth - FloatDepth + Bob) * 3.f, -150.f, 150.f);
	}
	const float Drag = FMath::GetMappedRangeValueClamped(FVector2D(20.f, SwimDepth), FVector2D(1.f, 0.45f), Depth);
	Movement->MaxWalkSpeed = (bRunning ? RunSpeed : WalkSpeed) * Drag;
}

void ASkyDreamerCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	DistanceSinceStep = 0.f;
	PlayStep(1.4f);
}

void ASkyDreamerCharacter::PlayStep(float Volume)
{
	FFindFloorResult Floor;
	GetCharacterMovement()->FindFloor(GetCapsuleComponent()->GetComponentLocation(), Floor, false);
	const bool bWood = Cast<AStaticMeshActor>(Floor.HitResult.GetActor()) != nullptr;
	const bool bWater = WaterDepth() > 4.f;
	const TArray<TObjectPtr<USoundBase>>& Steps = bSwimming ? SwimStrokes : bWater ? WaterSteps : bWood ? WoodSteps : SnowSteps;
	if (Steps.IsEmpty())
	{
		return;
	}
	LastStep = (LastStep + 1 + FMath::RandHelper(Steps.Num() - 1)) % Steps.Num();
	UGameplayStatics::PlaySound2D(this, Steps[LastStep], Volume * FMath::FRandRange(0.8f, 1.f), FMath::FRandRange(0.93f, 1.07f));
	UE_LOG(LogSkyDreamer, Verbose, TEXT("Step on %s"), bSwimming ? TEXT("swim") : bWater ? TEXT("water") : bWood ? TEXT("wood") : TEXT("snow"));
}

void ASkyDreamerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent)) {
		
		// Jumping
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);

		if (RunAction)
		{
			EnhancedInputComponent->BindAction(RunAction, ETriggerEvent::Started, this, &ASkyDreamerCharacter::DoRunStart);
			EnhancedInputComponent->BindAction(RunAction, ETriggerEvent::Completed, this, &ASkyDreamerCharacter::DoRunEnd);
		}

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ASkyDreamerCharacter::Move);
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &ASkyDreamerCharacter::Look);

		// Looking
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &ASkyDreamerCharacter::Look);
	}
	else
	{
		UE_LOG(LogSkyDreamer, Error, TEXT("'%s' Failed to find an Enhanced Input component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}

void ASkyDreamerCharacter::Move(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D MovementVector = Value.Get<FVector2D>();

	// route the input
	DoMove(MovementVector.X, MovementVector.Y);
}

void ASkyDreamerCharacter::Look(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	// route the input
	DoLook(LookAxisVector.X, LookAxisVector.Y);
}

void ASkyDreamerCharacter::DoMove(float Right, float Forward)
{
	if (GetController() != nullptr)
	{
		// find out which way is forward
		const FRotator Rotation = GetController()->GetControlRotation();
		const FRotator YawRotation(0, Rotation.Yaw, 0);

		// get forward vector
		const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);

		// get right vector 
		const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

		// add movement 
		AddMovementInput(ForwardDirection, Forward);
		AddMovementInput(RightDirection, Right);
	}
}

void ASkyDreamerCharacter::DoLook(float Yaw, float Pitch)
{
	// Capturing the mouse at launch reports one huge movement.
	if (GetWorld()->GetTimeSeconds() < 1.f)
	{
		return;
	}

	if (GetController() != nullptr)
	{
		// add yaw and pitch input to controller
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void ASkyDreamerCharacter::DoJumpStart()
{
	// signal the character to jump
	Jump();
}

void ASkyDreamerCharacter::DoJumpEnd()
{
	// signal the character to stop jumping
	StopJumping();
}

void ASkyDreamerCharacter::DoRunStart()
{
	bRunning = true;
}

void ASkyDreamerCharacter::DoRunEnd()
{
	bRunning = false;
}
