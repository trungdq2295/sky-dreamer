#include "SkyDreamerSky.h"
#include "CelestialVaultDaySequenceActor.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SkyDreamer.h"

void USkyDreamerSky::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	Settings = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Materials/MPC_Weather.MPC_Weather"));
	NextBurst = FMath::FRandRange(2.f, 5.f) * 60.f;
	BurstLength = FMath::FRandRange(70.f, 120.f);
	NextShootingStar = FMath::FRandRange(20.f, 60.f);
	for (TActorIterator<ACelestialVaultDaySequenceActor> Actor(&World); Actor; ++Actor)
	{
		Sky = *Actor;
	}
	if (!Sky)
	{
		return;
	}
	Sky->ForEachComponent<UDirectionalLightComponent>(false, [this](UDirectionalLightComponent* Light)
	{
		(Light->GetName().Contains(TEXT("Moon")) ? Moon : Sun) = Light;
	});
	MakeBrightStarsStandOut();
	SetClock(Clock);
#if !UE_BUILD_SHIPPING
	// Launch with -Hour=<0 to 24>, -ClockRate=<times real speed>, -Reindeer or -Burst to see that part of the sky at once.
	float Value;
	if (FParse::Value(FCommandLine::Get(), TEXT("-Hour="), Value))
	{
		Sky->SetTimeOfDay(Value);
	}
	if (FParse::Value(FCommandLine::Get(), TEXT("-ClockRate="), Value))
	{
		Sky->SetPlayRate(Value);
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("Reindeer")))
	{
		bReindeerOut = true;
		Reindeer = 1.f;
		ReindeerSeconds = -1000.f;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("Burst")))
	{
		NextBurst = 0.f;
		NextShootingStar = 0.f;
	}
#endif
}

void USkyDreamerSky::SetClock(ESkyDreamerClock NewClock)
{
	Clock = NewClock;
	if (Sky)
	{
		Sky->SetPlayRate(Clock == ESkyDreamerClock::Real ? 1.f : Clock == ESkyDreamerClock::Slow ? 12.f : 120.f);
	}
}

static float DegreesUp(const UDirectionalLightComponent* Light)
{
	return Light ? FMath::RadiansToDegrees(FMath::Asin(-Light->GetForwardVector().Z)) : -90.f;
}

float USkyDreamerSky::GetCloudBrightness() const
{
	const float Night = FMath::Lerp(0.35f, 1.f, FMath::SmoothStep(-3.f, 6.f, DegreesUp(Moon)));
	return Night * FMath::Pow(10.f, 2.4f * FMath::Clamp((DegreesUp(Sun) + 11.f) / 8.f, 0.f, 1.f));
}

void USkyDreamerSky::MakeBrightStarsStandOut()
{
	Sky->ForEachComponent<UInstancedStaticMeshComponent>(false, [this](UInstancedStaticMeshComponent* Component)
	{
		if (Component->GetName() != TEXT("Stars") || Component->NumCustomDataFloats < 4)
		{
			return;
		}
		Stars = Component;
		int32 Changed = 0;
		for (int32 Star = 0; Star < Stars->GetInstanceCount(); ++Star)
		{
			const float Magnitude = Stars->PerInstanceSMCustomData[Star * Stars->NumCustomDataFloats + 3];
			const float Bright = FMath::SmoothStep(0.f, 1.2f, 3.4f - Magnitude);
			Stars->SetCustomDataValue(Star, 3, Magnitude - 0.7f - 3.8f * Bright);
			Changed += Bright > 0.f;
		}
		Stars->MarkRenderStateDirty();
		UE_LOG(LogSkyDreamer, Display, TEXT("%d of %d stars made brighter"), Changed, Stars->GetInstanceCount());
	});
}

void USkyDreamerSky::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Seconds += DeltaSeconds;
	if (Settings)
	{
		TickAurora(DeltaSeconds);
		TickShootingStar(DeltaSeconds);
		TickReindeer(DeltaSeconds);
	}
}

void USkyDreamerSky::TickAurora(float DeltaSeconds)
{
	const float Since = Seconds - NextBurst;
	const float Burst = FMath::SmoothStep(0.f, 15.f, Since) * (1.f - FMath::SmoothStep(BurstLength - 30.f, BurstLength, Since));
	if (Since > BurstLength)
	{
		NextBurst = Seconds + FMath::FRandRange(5.f, 10.f) * 60.f;
		BurstLength = FMath::FRandRange(70.f, 120.f);
	}
	const float Mood = 0.85f + 0.25f * FMath::PerlinNoise1D(Seconds / 70.f + 0.5f);
	AuroraStrength = FMath::Lerp(Mood, 1.7f, Burst);
	AuroraSeconds += DeltaSeconds * FMath::Lerp(1.f, 3.5f, Burst);
	UKismetMaterialLibrary::SetScalarParameterValue(this, Settings, TEXT("AuroraTime"), AuroraSeconds);
	UKismetMaterialLibrary::SetScalarParameterValue(this, Settings, TEXT("AuroraStrength"), AuroraStrength);
	UKismetMaterialLibrary::SetScalarParameterValue(this, Settings, TEXT("AuroraBurst"), Burst);
}

void USkyDreamerSky::TickShootingStar(float DeltaSeconds)
{
#if !UE_BUILD_SHIPPING
	// Launch with -ShootingStars to see one after another, right where you look.
	static const bool bMany = FParse::Param(FCommandLine::Get(), TEXT("ShootingStars"));
	NextShootingStar = bMany ? FMath::Min(NextShootingStar, ShootingStarStart + ShootingStarLength) : NextShootingStar;
#endif
	if (Seconds >= NextShootingStar)
	{
		// The Ursids fall around 22 December and seem to come from the Little Dipper, close to the pole of the sky.
		const FVector Origin = FRotator(70.f, 0.f, 0.f).Vector();
		ShootingStarFrom = FRotator(FMath::FRandRange(25.f, 75.f), FMath::FRandRange(-180.f, 180.f), 0.f).Vector();
#if !UE_BUILD_SHIPPING
		if (const APlayerController* Player = GetWorld()->GetFirstPlayerController(); bMany && Player)
		{
			ShootingStarFrom = (Player->GetControlRotation() + FRotator(FMath::FRandRange(8.f, 20.f), FMath::FRandRange(-25.f, 25.f), 0.f)).Vector();
		}
#endif
		const FVector Away = FVector::VectorPlaneProject(ShootingStarFrom - Origin, ShootingStarFrom).GetSafeNormal();
		ShootingStarTo = (ShootingStarFrom + Away * FMath::FRandRange(0.25f, 0.6f)).GetSafeNormal();
		ShootingStarLength = FMath::FRandRange(0.4f, 1.1f);
		ShootingStarBrightness = FMath::FRandRange(0.4f, 1.5f);
		ShootingStarStart = Seconds;
		NextShootingStar = Seconds + ShootingStarLength + FMath::FRandRange(25.f, 80.f);
	}
	const float Way = (Seconds - ShootingStarStart) / FMath::Max(ShootingStarLength, 0.01f);
	const bool bFalling = Way >= 0.f && Way < 1.f;
	const FVector Head = FMath::Lerp(ShootingStarFrom, ShootingStarTo, Way);
	const FVector Tail = FMath::Lerp(ShootingStarFrom, ShootingStarTo, FMath::Max(0.f, Way - 0.65f));
	UKismetMaterialLibrary::SetScalarParameterValue(this, Settings, TEXT("ShootingStar"),
		bFalling ? ShootingStarBrightness * FMath::Sin(Way * UE_PI) : 0.f);
	UKismetMaterialLibrary::SetVectorParameterValue(this, Settings, TEXT("ShootingStarHead"), FLinearColor(Head));
	UKismetMaterialLibrary::SetVectorParameterValue(this, Settings, TEXT("ShootingStarTail"), FLinearColor(Tail));
}

void USkyDreamerSky::TickReindeer(float DeltaSeconds)
{
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (!Stars || !Player)
	{
		return;
	}
	// The middle of Art/T_Reindeer.png among the stars of 2026, in radians. The plugin mirrors Y.
	const double Ra = FMath::DegreesToRadians(50.73), Dec = FMath::DegreesToRadians(49.10);
	const FTransform& Turn = Stars->GetComponentTransform();
	const FVector Forward = Turn.TransformVectorNoScale(FVector(FMath::Cos(Dec) * FMath::Cos(Ra), -FMath::Cos(Dec) * FMath::Sin(Ra), FMath::Sin(Dec)));
	const FVector Up = Turn.TransformVectorNoScale(FVector(-FMath::Sin(Dec) * FMath::Cos(Ra), FMath::Sin(Dec) * FMath::Sin(Ra), FMath::Cos(Dec)));
	const FVector Right = Turn.TransformVectorNoScale(FVector(FMath::Sin(Ra), FMath::Cos(Ra), 0.));

	const double Facing = Player->GetControlRotation().Vector() | Forward;
	ReindeerSeconds += DeltaSeconds;
	ReindeerRest -= DeltaSeconds;
	if (bReindeerOut)
	{
		if (!bReindeer || ReindeerSeconds > 60.f || (ReindeerSeconds > 15.f && Facing < 0.6))
		{
			bReindeerOut = false;
			ReindeerRest = 90.f;
			ReindeerSeconds = 0.f;
		}
	}
	else if (!bReindeer || Facing < 0.85 || ReindeerRest > 0.f)
	{
		ReindeerSeconds = 0.f;
	}
	else if (ReindeerSeconds > 3.f)
	{
		bReindeerOut = true;
		ReindeerSeconds = 0.f;
	}
	Reindeer = FMath::FInterpConstantTo(Reindeer, bReindeerOut ? 1.f : 0.f, DeltaSeconds, 1.f / 7.f);
	UKismetMaterialLibrary::SetScalarParameterValue(this, Settings, TEXT("Reindeer"), FMath::SmoothStep(0.f, 1.f, Reindeer));
	UKismetMaterialLibrary::SetVectorParameterValue(this, Settings, TEXT("ReindeerForward"), FLinearColor(Forward));
	UKismetMaterialLibrary::SetVectorParameterValue(this, Settings, TEXT("ReindeerRight"), FLinearColor(Right));
	UKismetMaterialLibrary::SetVectorParameterValue(this, Settings, TEXT("ReindeerUp"), FLinearColor(Up));
}
