#include "SkyDreamerCamp.h"
#include "Components/PointLightComponent.h"
#include "SkyDreamerCharacter.h"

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
