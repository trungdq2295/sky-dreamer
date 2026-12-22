#include "SkyDreamerCamp.h"
#include "Components/PointLightComponent.h"
#include "SkyDreamerCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "LandscapeProxy.h"
#include "SkyDreamer.h"

ASkyDreamerCampfire::ASkyDreamerCampfire()
{
	PrimaryActorTick.bCanEverTick = true;
	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	RootComponent = Light;
	Light->SetMobility(EComponentMobility::Movable);
	Light->IntensityUnits = ELightUnits::Lumens;
	Light->Intensity = Brightness;
	Light->bUseTemperature = true;
	Light->Temperature = 1900.f;
	Light->AttenuationRadius = 2200.f;
	Light->SourceRadius = 14.f;
}

void ASkyDreamerCampfire::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Time = GetWorld()->GetTimeSeconds();
	Light->SetIntensity(Brightness * (1.f + 0.22f * FMath::PerlinNoise1D(Time * 2.3f) + 0.16f * FMath::PerlinNoise1D(Time * 7.1f + 40.f) + 0.45f * Stirred));
	Stirred = FMath::FInterpTo(Stirred, 0.f, DeltaSeconds, 1.5f);
}

ASkyDreamerSeat::ASkyDreamerSeat()
{
	Prompt = NSLOCTEXT("SkyDreamer", "Sit", "Sit down");
}

void ASkyDreamerSeat::Interact(ASkyDreamerCharacter* Player)
{
	Player->SitOn(this);
}

ASkyDreamerKayak::ASkyDreamerKayak()
{
	PrimaryActorTick.bCanEverTick = true;
	Prompt = NSLOCTEXT("SkyDreamer", "Kayak", "Get in the kayak");
	// The kayak floats below the pier, so it is reached from higher up.
	Range = 260.f;
	Hull = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Hull"));
	Hull->SetupAttachment(RootComponent);
	Hull->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Hull->SetMobility(EComponentMobility::Movable);
}

void ASkyDreamerKayak::Paddle(float Forward, float Turn)
{
	WantForward = Forward;
	WantTurn = Turn;
}

bool ASkyDreamerKayak::Blocked(const FVector& From, const FVector& To) const
{
	FHitResult Hit;
	FCollisionQueryParams Query(NAME_None, false, this);
	Query.AddIgnoredActor(UGameplayStatics::GetPlayerPawn(this, 0));
	if (GetWorld()->SweepSingleByChannel(Hit, From + FVector(0.f, 0.f, 12.f), To + FVector(0.f, 0.f, 12.f), FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(28.f), Query))
	{
		return true;
	}
	// The shore rises under the bow before it stands out of the water.
	return GetWorld()->LineTraceSingleByChannel(Hit, To + FVector(0.f, 0.f, 50.f), To - FVector(0.f, 0.f, 22.f), ECC_Visibility, Query);
}

void ASkyDreamerKayak::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Time = GetWorld()->GetTimeSeconds();
	const float Pull = FMath::Abs(WantForward) + 0.6f * FMath::Abs(WantTurn);
	Effort = FMath::FInterpTo(Effort, FMath::Min(1.f, Pull), DeltaSeconds, 3.f);
	const float Before = Stroke;
	Stroke += DeltaSeconds * Effort * 0.55f * (WantForward < 0.f ? -1.f : 1.f);
	if (FMath::FloorToInt(Before * 2.f) != FMath::FloorToInt(Stroke * 2.f) && Strokes.Num() > 0 && Effort > 0.3f)
	{
		const FVector Blade = GetActorLocation() + GetActorRightVector() * (FMath::Frac(Stroke) < 0.5f ? 110.f : -110.f);
		UGameplayStatics::PlaySoundAtLocation(this, Strokes[FMath::RandRange(0, Strokes.Num() - 1)], Blade, FMath::RandRange(0.7f, 1.f), FMath::RandRange(0.9f, 1.1f));
	}

	// The boat speeds up with each pull of the paddle and glides on long after.
	Speed += WantForward * 150.f * DeltaSeconds * (0.6f + 0.4f * FMath::Abs(FMath::Sin(Stroke * UE_PI * 2.f)));
	Speed -= Speed * (FMath::Abs(Speed) > 40.f ? 0.22f : 0.6f) * DeltaSeconds;
	Speed = FMath::Clamp(Speed, -TopSpeed * 0.4f, TopSpeed);
	TurnSpeed = FMath::FInterpTo(TurnSpeed, WantTurn * 34.f, DeltaSeconds, 1.6f);

	FRotator Heading(0.f, GetActorRotation().Yaw + TurnSpeed * DeltaSeconds, 0.f);
	const FVector Here = GetActorLocation();
	FVector Next = Here + Heading.Vector() * Speed * DeltaSeconds;
	const FVector Bow = Heading.Vector() * (Speed >= 0.f ? 200.f : -200.f);
	if (Blocked(Here + Bow, Next + Bow))
	{
		Speed *= -0.15f;
		Next = Here;
	}
	SetActorLocationAndRotation(FVector(Next.X, Next.Y, Here.Z), Heading);

	// Small waves rock the hull, more when it runs fast.
	Rocking = FMath::FInterpTo(Rocking, FMath::Abs(Speed) / TopSpeed, DeltaSeconds, 1.f);
	Hull->SetRelativeRotation(FRotator(1.2f * FMath::Sin(Time * 0.9f) + 1.5f * Rocking, 0.f, 2.f * FMath::Sin(Time * 0.7f + 1.f) + 0.08f * TurnSpeed));
	Hull->SetRelativeLocation(FVector(0.f, 0.f, 1.5f * FMath::Sin(Time * 1.1f)));
	WantForward = WantTurn = 0.f;
}

bool ASkyDreamerKayak::FindLanding(FVector& Spot) const
{
	FCollisionQueryParams Query(NAME_None, false, this);
	Query.AddIgnoredActor(UGameplayStatics::GetPlayerPawn(this, 0));
	for (float Reach : { 120.f, 200.f, 300.f })
	{
		for (int32 i = 0; i < 12; ++i)
		{
			const FVector Try = GetActorLocation() + GetActorRotation().RotateVector(FRotator(0.f, i * 30.f + 90.f, 0.f).Vector() * Reach);
			FHitResult Hit;
			if (GetWorld()->LineTraceSingleByChannel(Hit, Try + FVector(0.f, 0.f, 300.f), Try - FVector(0.f, 0.f, 100.f), ECC_Visibility, Query)
				&& Hit.ImpactPoint.Z > GetActorLocation().Z + 15.f && Hit.ImpactNormal.Z > 0.75f)
			{
				Spot = Hit.ImpactPoint;
				return true;
			}
		}
	}
	return false;
}
