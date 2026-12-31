// Copyright Epic Games, Inc. All Rights Reserved.
// Use of this file is governed by the Unreal Engine End User License Agreement in LICENSE.txt (https://www.unrealengine.com/eula), unless a custom license from Epic governs your use.

#include "SkyDreamerCharacter.h"
#include "SkyDreamerCabin.h"
#include "Engine/LocalPlayer.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/Controller.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Engine/OverlapResult.h"
#include "LandscapeProxy.h"
#include "Kismet/GameplayStatics.h"
#include "SkyDreamer.h"
#include "Components/AudioComponent.h"
#include "SkyDreamerCamp.h"
#include "SkyDreamerAnimal.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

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

	Panting = CreateDefaultSubobject<UAudioComponent>(TEXT("Panting"));
	Panting->SetupAttachment(RootComponent);
	Panting->bAutoActivate = false;
	Panting->bAllowSpatialization = false;

	for (const TCHAR* Name : { TEXT("SitterLegs"), TEXT("SitterBody"), TEXT("SitterHead"), TEXT("SitterArms"), TEXT("SitterStick"), TEXT("SitterPaddle") })
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(RootComponent);
		Part->SetUsingAbsoluteLocation(true);
		Part->SetUsingAbsoluteRotation(true);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetVisibility(false);
		Sitter.Add(Part);
	}

	for (const TCHAR* Name : { TEXT("WalkerBody"), TEXT("WalkerHead"), TEXT("WalkerArmL"), TEXT("WalkerArmR"), TEXT("WalkerThighL"), TEXT("WalkerThighR"), TEXT("WalkerShinL"), TEXT("WalkerShinR") })
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(RootComponent);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetOwnerNoSee(true);
		Part->bCastHiddenShadow = true;
		Walker.Add(Part);
	}

	Armful = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Armful"));
	Armful->SetupAttachment(RootComponent);
	Armful->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Armful->SetVisibility(false);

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
	// The template's robot stays hidden, shadow and all: the walker takes its place.
	GetMesh()->SetVisibility(false);
	GetMesh()->bCastHiddenShadow = false;
	GetMesh()->MarkRenderStateDirty();
	GetCharacterMovement()->BrakingDecelerationFlying = 120.f;
	for (int32 i = 0; i < FMath::Min(Walker.Num(), WalkerMeshes.Num()); ++i)
	{
		Walker[i]->SetStaticMesh(WalkerMeshes[i]);
	}
	Armful->SetStaticMesh(ArmfulMesh);

	for (int32 i = 0; i < FMath::Min(Sitter.Num(), SitterMeshes.Num()); ++i)
	{
		Sitter[i]->SetStaticMesh(SitterMeshes[i]);
	}
	if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
	{
		Hint = SNew(SOverlay)
			.Visibility(EVisibility::HitTestInvisible)
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 0, 0, 90)
			[
				SNew(STextBlock)
				.Text_Lambda([Self = TWeakObjectPtr<ASkyDreamerCharacter>(this)]()
				{
					return Self.IsValid() ? FText::Format(NSLOCTEXT("SkyDreamer", "Hint", "E   {0}"), Self->HintText) : FText::GetEmpty();
				})
				.Font(FCoreStyle::GetDefaultFontStyle("Light", 18))
				.ShadowOffset(FVector2D(1, 1))
				.ColorAndOpacity(FLinearColor(0.85f, 0.92f, 1.f))
			];
		Viewport->AddViewportWidgetContent(Hint.ToSharedRef(), 10);
	}
}

void ASkyDreamerCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport(); Viewport && Hint)
	{
		Viewport->RemoveViewportWidgetContent(Hint.ToSharedRef());
	}
	Hint.Reset();
	Super::EndPlay(Reason);
}

ASkyDreamerInteractable* ASkyDreamerCharacter::FindNearby() const
{
	if (Seat || bSwimming)
	{
		return nullptr;
	}
	ASkyDreamerInteractable* Best = nullptr;
	float Nearest = TNumericLimits<float>::Max();
	for (TActorIterator<ASkyDreamerInteractable> It(GetWorld()); It; ++It)
	{
		const float Distance = FVector::Dist2D(It->GetActorLocation(), GetActorLocation());
		if (Distance < It->Range && Distance < Nearest && FMath::Abs(It->GetActorLocation().Z - GetActorLocation().Z) < It->Range && It->IsAvailable(this))
		{
			Nearest = Distance;
			Best = *It;
		}
	}
	return Best;
}

void ASkyDreamerCharacter::UseOrStand()
{
	ASkyDreamerIceHole* IceHole = Cast<ASkyDreamerIceHole>(Seat);
	if (IceHole && IceHole->Use(false))
	{
		return;
	}
	if (ASkyDreamerKayak* Kayak = Cast<ASkyDreamerKayak>(Seat))
	{
		FVector Landing;
		if (Kayak->FindLanding(Landing))
		{
			StoodAt = Landing + FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 5.f);
			StandUp();
		}
	}
	else if (Seat)
	{
		StandUp();
	}
	else if (ASkyDreamerInteractable* Nearby = FindNearby())
	{
		Nearby->Interact(this);
	}
}

void ASkyDreamerCharacter::KeepFish()
{
	if (ASkyDreamerIceHole* IceHole = Cast<ASkyDreamerIceHole>(Seat))
	{
		IceHole->Use(true);
	}
}

void ASkyDreamerCharacter::Zoom(float Steps)
{
	if (Seat)
	{
		SitZoomWanted = FMath::Clamp(SitZoomWanted * FMath::Pow(0.85f, Steps), 0.45f, 2.2f);
	}
}

void ASkyDreamerCharacter::SitOn(ASkyDreamerSeat* Chosen)
{
	Seat = Chosen;
	SitZoom = SitZoomWanted = 1.f;
	SitBeside.Reset();
	TArray<FOverlapResult> Near;
	GetWorld()->OverlapMultiByChannel(Near, Seat->GetActorLocation(), FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(130.f));
	for (const FOverlapResult& Each : Near)
	{
		// Walls of a room are never seen through, however close the seat stands to them.
		if (Each.GetActor() && !Each.GetActor()->IsA<ALandscapeProxy>() && !Each.GetActor()->ActorHasTag(TEXT("Wall")))
		{
			SitBeside.AddUnique(Each.GetActor());
		}
	}
	StoodAt = GetActorLocation();
	GetCharacterMovement()->DisableMovement();
	GetCharacterMovement()->StopMovementImmediately();
	SetActorEnableCollision(false);
	SetActorLocation(Seat->GetActorLocation() + FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
	GetController()->SetControlRotation(FRotator(0.f, Seat->GetActorRotation().Yaw, 0.f));
	Fire = nullptr;
	for (TActorIterator<ASkyDreamerCampfire> It(GetWorld()); It; ++It)
	{
		if (FVector::Dist2D(It->GetActorLocation(), Seat->GetActorLocation()) < 300.f)
		{
			Fire = *It;
		}
	}
	SitTime = 0.f;
#if !UE_BUILD_SHIPPING
	FParse::Value(FCommandLine::Get(), TEXT("-SitTime="), SitTime);
#endif
	UE_LOG(LogSkyDreamer, Display, TEXT("Sat down on %s"), *Seat->GetName());
}

void ASkyDreamerCharacter::StandUp()
{
	if (ASkyDreamerSaddle* Saddle = Cast<ASkyDreamerSaddle>(Seat))
	{
		// Off to the left side of the reindeer, wherever it has carried the rider.
		ASkyDreamerAnimal* Mount = Saddle->Mount();
		StoodAt = Mount->GetActorLocation() - Mount->GetActorRightVector() * 110.f + FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 20.f);
		Mount->SetRidden(false);
	}
	Seat = nullptr;
	SetActorLocation(StoodAt);
	SetActorEnableCollision(true);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
}

// Rises from 0 to 1 and back, once in every period.
static float Moment(float Time, float Period, float Start, float Length)
{
	const float Into = FMath::Fmod(Time, Period) - Start;
	return FMath::SmoothStep(0.f, Length * 0.3f, Into) * (1.f - FMath::SmoothStep(Length * 0.7f, Length, Into));
}

void ASkyDreamerCharacter::PoseSitter()
{
	const auto Turn = [](const FVector& Joint, const FRotator& Rotation)
	{
		return FTransform(-Joint) * FTransform(Rotation, Joint);
	};
	const float Breath = FMath::Sin(SitTime * 1.35f);
	const float Sigh = Moment(SitTime, 29.f, 13.f, 5.f);
	const float LookUp = Moment(SitTime, 47.f, 22.f, 11.f);
	const float Poke = Fire ? Moment(SitTime, 17.f, 4.f, 5.f) : 0.f;
	const float Settle = 5.f * FMath::Exp(-SitTime * 0.9f);

	const FTransform Place = Seat->GetActorTransform();
	const FTransform Body = Turn(FVector(0.f, 0.f, 50.f), FRotator(0.6f * Breath + 2.2f * Sigh + 1.2f * LookUp + Settle, 0.f, 0.f));
	const FTransform Head = Turn(FVector(31.f, 0.f, 97.f), FRotator(
		-27.f + 0.8f * Breath + 7.f * Sigh + 52.f * LookUp + 2.5f * FMath::PerlinNoise1D(SitTime * 0.23f),
		9.f * FMath::PerlinNoise1D(SitTime * 0.13f + 7.f),
		4.f * FMath::PerlinNoise1D(SitTime * 0.11f + 31.f)));
	const ASkyDreamerIceHole* IceHole = Cast<ASkyDreamerIceHole>(Seat);
	const FTransform Arms = Turn(FVector(38.f, 0.f, 67.f), FRotator(
		(IceHole ? IceHole->GetArmLift() : 0.f) + 0.3f * Breath + Poke * (1.2f + 2.4f * FMath::Sin(SitTime * 4.2f)), Poke * 2.f * FMath::Sin(SitTime * 2.3f), 0.f));

	if (const ASkyDreamerSaddle* Saddle = Cast<ASkyDreamerSaddle>(Seat))
	{
		// Upright on the reindeer's back, swaying with its steps.
		const float Pace = FMath::Clamp(Saddle->Mount()->GetSpeed() / 400.f, 0.f, 1.f);
		const FTransform Upright = Turn(FVector(0.f, 0.f, 50.f), FRotator(22.f + 0.6f * Breath + 1.5f * Sigh - 6.f * Pace, 0.f, 0.f));
		const FTransform Look = Turn(FVector(31.f, 0.f, 97.f), FRotator(-20.f + 0.8f * Breath + 35.f * LookUp, 9.f * FMath::PerlinNoise1D(SitTime * 0.13f + 7.f), 0.f));
		const FTransform Riding[] = { FTransform::Identity, Upright, Look * Upright, Arms * Upright, Arms, Arms };
		for (int32 i = 0; i < Sitter.Num(); ++i)
		{
			Sitter[i]->SetWorldTransform(Riding[i] * Place);
		}
		return;
	}
	if (const ASkyDreamerKayak* Kayak = Cast<ASkyDreamerKayak>(Seat))
	{
		// Upright in the cockpit, with the paddle dipping one blade and then the other.
		const float Stroke = Kayak->Stroke * UE_PI * 2.f;
		const float Roll = 24.f * Kayak->Effort * FMath::Sin(Stroke);
		const float Yaw = -20.f * Kayak->Effort * FMath::Cos(Stroke);
		const FTransform Upright = Turn(FVector(0.f, 0.f, 50.f), FRotator(25.f + 0.6f * Breath + 1.5f * Sigh, 0.35f * Yaw, 0.45f * Roll)) * FTransform(FVector(0.f, 0.f, -44.f));
		const FTransform Look = Turn(FVector(31.f, 0.f, 97.f), FRotator(-24.f + 0.8f * Breath + 40.f * LookUp * (1.f - Kayak->Effort), -0.35f * Yaw + 9.f * FMath::PerlinNoise1D(SitTime * 0.13f + 7.f), 0.f));
		const FTransform Paddle = Turn(FVector(48.f, 0.f, 44.f), FRotator(0.f, Yaw, Roll));
		const FTransform Kayaking[] = { FTransform::Identity, Upright, Look * Upright, Arms, Arms, Paddle };
		for (int32 i = 0; i < Sitter.Num(); ++i)
		{
			Sitter[i]->SetWorldTransform(Kayaking[i] * Place);
		}
		return;
	}
	const FTransform Parts[] = { FTransform::Identity, Body, Head * Body, Arms, Arms, Arms };
	for (int32 i = 0; i < Sitter.Num(); ++i)
	{
		Sitter[i]->SetWorldTransform(Parts[i] * Place);
	}
	if (Poke > 0.f)
	{
		Fire->Stir(Poke);
	}
}

void ASkyDreamerCharacter::StartChopping(const FVector& Feet, float Yaw)
{
	bChopping = true;
	ChopArms = 30.f;
	SetActorLocationAndRotation(Feet + FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.f), FRotator(0.f, Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	if (AController* Own = GetController())
	{
		Own->SetControlRotation(FRotator(-28.f, Yaw, 0.f));
	}
}

void ASkyDreamerCharacter::StopChopping()
{
	bChopping = false;
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
}

void ASkyDreamerCharacter::ToggleView()
{
	bThirdPerson = !bThirdPerson;
	for (UStaticMeshComponent* Part : Walker)
	{
		Part->SetOwnerNoSee(!bThirdPerson);
	}
}

void ASkyDreamerCharacter::UpdateWalker(float DeltaSeconds)
{
	for (UStaticMeshComponent* Part : Walker)
	{
		Part->SetHiddenInGame(Seat != nullptr);
	}
	Armful->SetVisibility((bCarryingWood || bCarryingLog) && !Seat);
	Armful->SetStaticMesh(bCarryingLog ? LogMesh : ArmfulMesh);
	if (Seat || Walker.Num() < 8)
	{
		StillTime = 0.f;
		return;
	}
	const auto Turn = [](const FVector& Joint, const FRotator& Rotation)
	{
		return FTransform(-Joint) * FTransform(Rotation, Joint);
	};
	const float Speed = GetVelocity().Size2D();
	const bool bAir = GetCharacterMovement()->IsFalling() && !bSwimming;
	const float Moving = FMath::Clamp(Speed / 60.f, 0.f, 1.f);
	Jog = FMath::FInterpTo(Jog, FMath::SmoothStep(WalkSpeed + 40.f, RunSpeed - 40.f, Speed), DeltaSeconds, 4.f);
	// One cycle is two steps: long and slow walking, longer running.
	WalkPhase += DeltaSeconds * Speed / FMath::Lerp(150.f, 230.f, Jog);
	StillTime = Speed < 10.f ? StillTime + DeltaSeconds : 0.f;
	const float Cycle = WalkPhase * UE_TWO_PI;
	const float Breath = FMath::Sin(GetWorld()->GetTimeSeconds() * FMath::Lerp(1.35f, 2.6f, Effort));

	// Standing a while, the head lifts slowly to the sky; walking, it hangs low, still following the view a little.
	const FRotator View = GetControlRotation();
	const float ViewPitch = FRotator::NormalizeAxis(View.Pitch);
	const float Sky = FMath::SmoothStep(3.f, 9.f, StillTime);
	const float WantedPitch = FMath::Lerp(-14.f * Moving + 0.5f * ViewPitch, FMath::Max(32.f, ViewPitch), Sky);
	HeadPitch = FMath::FInterpTo(HeadPitch, FMath::Clamp(WantedPitch, -40.f, 50.f), DeltaSeconds, Sky > 0.f ? 0.6f : 3.f);
	HeadYaw = FMath::FInterpTo(HeadYaw, FMath::Clamp(FRotator::NormalizeAxis(View.Yaw - GetActorRotation().Yaw), -70.f, 70.f), DeltaSeconds, 4.f);

	const float Bob = Moving * (FMath::Lerp(2.f, 4.5f, Jog) * FMath::Cos(2.f * Cycle) - 1.f);
	const float Lean = -FMath::Lerp(5.f, 12.f, Jog) * Moving - 0.6f * Breath + 3.f * Sky;
	const FTransform Ground(FVector(0.f, 0.f, -GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
	const FTransform Hips = FTransform(FVector(0.f, 0.f, Bob)) * Ground;
	const FTransform Body = Turn(FVector(0.f, 0.f, 92.f), FRotator(Lean, 0.3f * HeadYaw, 2.5f * Moving * FMath::Sin(Cycle))) * Hips;
	Walker[0]->SetRelativeTransform(Body);
	// Held against the chest, low enough to be seen only when looking down.
	Armful->SetRelativeTransform(FTransform(FRotator(0.f, 90.f, 0.f), bCarryingLog ? FVector(32.f, 0.f, 92.f) : FVector(30.f, 0.f, 104.f)) * Body);
	Walker[1]->SetRelativeTransform(Turn(FVector(2.f, 0.f, 146.f), FRotator(HeadPitch - Lean, 0.7f * HeadYaw, 0.f)) * Body);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const float Swing = Side == 0 ? 1.f : -1.f;
		UStaticMeshComponent* Arm = Walker[2 + Side];
		UStaticMeshComponent* Thigh = Walker[4 + Side];
		UStaticMeshComponent* Shin = Walker[6 + Side];
		// The left parts lie at +y in make_camp.py, but the import may mirror them.
		const auto Y = [](const UStaticMeshComponent* Part, float Y) { return Part->GetStaticMesh() && Part->GetStaticMesh()->GetBounds().Origin.Y < 0.f ? -Y : Y; };
		const float Stride = Swing * FMath::Sin(Cycle);
		const float Lift = FMath::Max(0.f, Swing * FMath::Cos(Cycle));
		float Hip = Moving * FMath::Lerp(20.f, 34.f, Jog) * Stride;
		float Knee = -Moving * (FMath::Lerp(32.f, 75.f, Jog) * Lift + 4.f);
		if (bAir)
		{
			Hip = 25.f;
			Knee = -45.f;
		}
		const FTransform ThighPose = Turn(FVector(0.f, Y(Thigh, 9.f), 92.f), FRotator(Hip, 0.f, 0.f)) * Hips;
		Thigh->SetRelativeTransform(ThighPose);
		Shin->SetRelativeTransform(Turn(FVector(1.f, Y(Shin, 10.f), 50.f), FRotator(Knee, 0.f, 0.f)) * ThighPose);
		const bool bCarrying = bCarryingWood || bCarryingLog;
		const float ArmSwing = bChopping ? ChopArms : bCarrying ? 62.f : -Stride * Moving * FMath::Lerp(12.f, 32.f, Jog);
		Arm->SetRelativeTransform(Turn(FVector(0.f, Y(Arm, 21.f), 136.f), FRotator(ArmSwing - 20.f * Jog, 0.f, bCarrying || bChopping ? 0.f : Y(Arm, 1.f) * -(6.f + 2.f * Jog))) * Body);
	}
}

void ASkyDreamerCharacter::UpdateBreath(float DeltaSeconds)
{
	const bool bClimbing = !Seat && !bSwimming && GetCharacterMovement()->IsMovingOnGround() && GetVelocity().Z > 25.f;
	Effort = bClimbing ? FMath::Min(1.f, Effort + DeltaSeconds / 40.f * FMath::Clamp(GetVelocity().Z / 80.f, 0.5f, 2.f))
		: FMath::Max(0.f, Effort - DeltaSeconds / 14.f);
	const float Volume = 0.9f * FMath::SmoothStep(0.2f, 1.f, Effort);
	if (Volume > 0.f && BreathSound)
	{
		if (!Panting->IsPlaying())
		{
			Panting->SetSound(BreathSound);
			Panting->Play();
		}
		Panting->SetVolumeMultiplier(Volume);
	}
	else if (Panting->IsPlaying())
	{
		Panting->Stop();
	}
}

void ASkyDreamerCharacter::UpdateSitting(float DeltaSeconds)
{
	ASkyDreamerInteractable* Nearby = FindNearby();
	if (Nearby)
	{
		HintText = Nearby->Prompt;
	}
	ASkyDreamerKayak* Kayak = Cast<ASkyDreamerKayak>(Seat);
	ASkyDreamerSaddle* Saddle = Cast<ASkyDreamerSaddle>(Seat);
	if (Saddle)
	{
		HintText = NSLOCTEXT("SkyDreamer", "GetOff", "Get off");
	}
	LandingCheck -= DeltaSeconds;
	if (Kayak && LandingCheck < 0.f)
	{
		FVector Landing;
		bCanLand = Kayak->FindLanding(Landing);
		LandingCheck = 0.3f;
		HintText = NSLOCTEXT("SkyDreamer", "GetOut", "Get out");
	}
	const bool bStill = Saddle && SitView >= 1.f && Saddle->Mount()->GetSpeed() < 10.f;
	const ASkyDreamerIceHole* IceHole = Cast<ASkyDreamerIceHole>(Seat);
	const bool bCalled = IceHole && IceHole->GetCall(HintText);
	HintOpacity = FMath::FInterpConstantTo(HintOpacity, Nearby || (Kayak && bCanLand && SitView >= 1.f) || bStill || bCalled ? 0.8f : 0.f, DeltaSeconds, bCalled ? 6.f : 3.f);
	if (Hint)
	{
		// The text's own colour does not fade its shadow, so the whole hint fades instead.
		Hint->SetRenderOpacity(HintOpacity);
	}
	SitView = Seat ? FMath::FInterpConstantTo(SitView, 1.f, DeltaSeconds, 0.6f) : 0.f;
	for (UStaticMeshComponent* Part : Sitter)
	{
		const int32 Index = Sitter.IndexOfByKey(Part);
		// Legs, arms on the knees, stick and paddle each show only where they belong.
		const bool bShown = Kayak ? (Index == 1 || Index == 2 || Index == 5) : Saddle ? Index <= 3 : (Index != 5 && (Index != 4 || Fire));
		Part->SetVisibility(SitView > 0.25f && bShown);
	}

	const FVector Eyes(0.f, 0.f, 72.f);
	// Behind the walker the arm pulls in short of walls and trees; through the eyes, and on any seat, it has no length.
	CameraBoom->TargetArmLength = FMath::FInterpTo(CameraBoom->TargetArmLength, bThirdPerson && !Seat ? 300.f : 0.f, DeltaSeconds, 8.f);
	CameraBoom->bDoCollisionTest = bThirdPerson && !Seat;
	if (!Seat)
	{
		CameraBoom->TargetOffset = bThirdPerson ? FVector(0.f, 0.f, 55.f) : Eyes;
		FollowCamera->SetRelativeRotation(FRotator::ZeroRotator);
		SitTilt = 0.f;
		return;
	}
	SitTime += DeltaSeconds;
	if (Kayak || Saddle)
	{
		SetActorLocation(Seat->GetActorLocation() + FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
	}
	PoseSitter();

	// The camera circles the sitter with the mouse. It sinks when the player looks up, so the sitter stays in view below the sky.
	const FRotator View = GetControlRotation();
	const float Up = FMath::SmoothStep(-5.f, 50.f, float(FRotator::NormalizeAxis(View.Pitch)));
	SitZoom = FMath::FInterpTo(SitZoom, SitZoomWanted, DeltaSeconds, 6.f);
	const FVector Behind = FRotator(0.f, View.Yaw, 0.f).RotateVector(FVector(-FMath::Lerp(270.f, 200.f, Up) * SitZoom, 45.f * FMath::Min(SitZoom, 1.f), 0.f));
	const FVector Floor = Seat->GetActorLocation();
	FVector Wanted = Floor + Behind;
	FHitResult Ground;
	FCollisionQueryParams Query(NAME_None, false, this);
	const bool bGround = GetWorld()->LineTraceSingleByChannel(Ground, Wanted + FVector(0.f, 0.f, 160.f), Wanted - FVector(0.f, 0.f, 400.f), ECC_Visibility, Query);
	const float Lowest = FMath::Max(bGround ? Ground.ImpactPoint.Z : WaterLevel, WaterLevel) + 28.f;
	Wanted.Z = FMath::Max(Floor.Z + FMath::Lerp(150.f, 34.f, Up) * FMath::Lerp(0.6f, 1.f, FMath::Min(SitZoom, 1.f)), Lowest);
	// Walls and trees come between the camera and the sitter only when zoomed out, so the camera stops in front of them.
	const FVector Head = Floor + FVector(0.f, 0.f, 100.f);
	FHitResult Wall;
	FCollisionQueryParams Clear(NAME_None, false, this);
	Clear.AddIgnoredActors(SitBeside);
	float Tilt = 0.f;
	FVector FirstWall = Wanted;
	// A slope rising behind the seat lifts the camera over it, looking down at the sitter.
	for (int32 Lift = 0; Lift < 8; ++Lift)
	{
		const FVector Try = Wanted + FVector(0.f, 0.f, 60.f * Lift);
		if (!GetWorld()->SweepSingleByChannel(Wall, Head, Try, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(15.f), Clear))
		{
			Wanted = Try;
			Tilt = -FMath::RadiansToDegrees(FMath::Atan2(60.f * Lift, FVector::Dist2D(Try, Floor)));
			break;
		}
		if (Lift == 0)
		{
			FirstWall = Wall.Location;
		}
		if (Lift == 7)
		{
			// Indoors the ceiling stops the camera rising, so it stays where the wall first stopped it.
			Wanted = FirstWall;
		}
	}
	// Indoors, a window lets the camera through the wall, so it is kept inside the room.
	if (ASkyDreamerDoor::IsIndoors(GetWorld(), Head))
	{
		for (int32 Step = 0; Step < 20 && !ASkyDreamerDoor::IsIndoors(GetWorld(), Wanted); ++Step)
		{
			Wanted = FMath::Lerp(Wanted, Head, 0.15f);
		}
	}
	const FVector Offset = Wanted - GetActorLocation();
	// With no room behind the seat the camera would be inside the sitter, so the sitter steps out of view.
	if (FVector::Dist(Wanted, Head) < 90.f)
	{
		for (UStaticMeshComponent* Part : Sitter)
		{
			Part->SetVisibility(false);
		}
	}
	SitCamera = SitView < 0.1f ? Offset : FMath::VInterpTo(SitCamera, Offset, DeltaSeconds, 9.f);
	CameraBoom->TargetOffset = FMath::Lerp(FVector(0.f, 0.f, 20.f), SitCamera, FMath::SmoothStep(0.f, 1.f, SitView));
	SitTilt = FMath::FInterpTo(SitTilt, Tilt, DeltaSeconds, 4.f);
	FollowCamera->SetRelativeRotation(FRotator(SitTilt * FMath::SmoothStep(0.f, 1.f, SitView), 0.f, 0.f));
}

void ASkyDreamerCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UpdateSitting(DeltaSeconds);
	UpdateBreath(DeltaSeconds);
	UpdateWalker(DeltaSeconds);
	if (Seat)
	{
		return;
	}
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
	const bool bWood = Cast<AStaticMeshActor>(Floor.HitResult.GetActor()) != nullptr && !Floor.HitResult.GetActor()->ActorHasTag(TEXT("Snowy"));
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
	PlayerInputComponent->BindKey(EKeys::E, IE_Pressed, this, &ASkyDreamerCharacter::UseOrStand);
	PlayerInputComponent->BindKey(EKeys::F, IE_Pressed, this, &ASkyDreamerCharacter::KeepFish);
	PlayerInputComponent->BindKey(EKeys::V, IE_Pressed, this, &ASkyDreamerCharacter::ToggleView);
	PlayerInputComponent->BindKey(EKeys::MouseScrollUp, IE_Pressed, this, &ASkyDreamerCharacter::ZoomIn);
	PlayerInputComponent->BindKey(EKeys::MouseScrollDown, IE_Pressed, this, &ASkyDreamerCharacter::ZoomOut);

	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent)) {
		
		// Jumping
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &ASkyDreamerCharacter::DoJumpStart);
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
	if (ASkyDreamerKayak* Kayak = Cast<ASkyDreamerKayak>(Seat))
	{
		Kayak->Paddle(Forward, Right);
		return;
	}
	if (ASkyDreamerSaddle* Saddle = Cast<ASkyDreamerSaddle>(Seat))
	{
		Saddle->Mount()->Ride(Forward, Right, bRunning);
		return;
	}
	if (Seat)
	{
		// The key that walked here may still be down.
		if (SitView >= 1.f)
		{
			StandUp();
		}
		return;
	}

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
	if (Cast<ASkyDreamerKayak>(Seat))
	{
		return;
	}
	if (ASkyDreamerSaddle* Saddle = Cast<ASkyDreamerSaddle>(Seat))
	{
		Saddle->Mount()->Leap();
		return;
	}
	if (Seat)
	{
		StandUp();
		return;
	}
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
