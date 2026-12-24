#include "SkyDreamerWeather.h"
#include "SkyDreamerCabin.h"
#include "Components/AudioComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "EngineUtils.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SkyDreamer.h"
#include "SkyDreamerSky.h"

static constexpr float LightSnow = 0.2f;
static constexpr float HeavySnow = 1.f;

void USkyDreamerWeather::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	Settings = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Materials/MPC_Weather.MPC_Weather"));
	SecondsLeft = FMath::FRandRange(5.f, 10.f) * 60.f;
	for (TActorIterator<AActor> Actor(&World); Actor; ++Actor)
	{
		const bool bPlayer = Cast<APawn>(*Actor) != nullptr;
		Actor->ForEachComponent<UActorComponent>(false, [this, bPlayer](UActorComponent* Component)
		{
			if (UDirectionalLightComponent* Light = Cast<UDirectionalLightComponent>(Component))
			{
				ClearLights.Add(Light, Light->Intensity);
			}
			// The player's own breath stays out of the weather.
			else if (UAudioComponent* Sound = Cast<UAudioComponent>(Component); Sound && !bPlayer)
			{
				ClearSounds.Add(Sound, Sound->VolumeMultiplier);
			}
			else if (UExponentialHeightFogComponent* Found = Cast<UExponentialHeightFogComponent>(Component))
			{
				Fog = Found;
				ClearFog = Fog->FogDensity;
				ClearFogColor = Fog->FogInscatteringLuminance;
			}
		});
	}
#if !UE_BUILD_SHIPPING
	// Launch with -Snow=<0 to 1> to start in that weather and stay there.
	if (FParse::Value(FCommandLine::Get(), TEXT("-Snow="), Snow))
	{
		AutoSnow = Snow;
		SecondsLeft = MAX_flt;
	}
#endif
}

void USkyDreamerWeather::Choose(ESkyDreamerWeather NewChoice)
{
	Choice = NewChoice;
}

void USkyDreamerWeather::ChangeAutoWeather()
{
	if (AutoSnow > 0.f)
	{
		AutoSnow = 0.f;
		SecondsLeft = FMath::FRandRange(10.f, 20.f) * 60.f;
	}
	else if (FMath::FRand() < 0.67f)
	{
		AutoSnow = LightSnow;
		SecondsLeft = FMath::FRandRange(5.f, 10.f) * 60.f;
	}
	else
	{
		AutoSnow = HeavySnow;
		SecondsLeft = FMath::FRandRange(3.f, 5.f) * 60.f;
	}
	UE_LOG(LogSkyDreamer, Display, TEXT("Weather changes to snow %.1f for %.0f s"), AutoSnow, SecondsLeft);
}

void USkyDreamerWeather::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	SecondsLeft -= DeltaSeconds;
	if (SecondsLeft <= 0.f)
	{
		ChangeAutoWeather();
	}

	const bool bAuto = Choice == ESkyDreamerWeather::Auto;
	const float Target = bAuto ? AutoSnow
		: Choice == ESkyDreamerWeather::LightSnow ? LightSnow
		: Choice == ESkyDreamerWeather::HeavySnow ? HeavySnow : 0.f;
	Snow = FMath::FInterpConstantTo(Snow, Target, DeltaSeconds, bAuto ? 1.f / 90.f : 1.f / 15.f);

	const float Wind = FMath::Lerp(25.f, 220.f, Snow);
	Drift += FVector(Wind * 0.55f, Wind, -FMath::Lerp(70.f, 130.f, Snow)) * DeltaSeconds;

	ApplySnow();
}

void USkyDreamerWeather::ApplySnow()
{
	const float Clouds = FMath::SmoothStep(0.05f, 0.7f, Snow);
	const USkyDreamerSky* Sky = GetWorld()->GetSubsystem<USkyDreamerSky>();
	const float Brightness = Sky ? Sky->GetCloudBrightness() : 1.f;
	for (const TPair<TObjectPtr<UDirectionalLightComponent>, float>& Light : ClearLights)
	{
		const bool bAuroraGlow = !Light.Key->IsUsedAsAtmosphereSunLight();
		Light.Key->SetIntensity(Light.Value * FMath::Lerp(1.f, 0.6f, Clouds) * (bAuroraGlow && Sky ? Sky->GetAuroraStrength() : 1.f));
	}
	const APawn* Player = GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr;
	const float Up = Player ? float(Player->GetActorLocation().Z) : 0.f;
	// Grows all the way up the trail to the lookout, and on again to the summit.
	const float Height = FMath::SmoothStep(2000.f, 45000.f, Up) + 0.5f * FMath::SmoothStep(45000.f, 94000.f, Up);
	const bool bIndoors = Player && ASkyDreamerDoor::IsIndoors(GetWorld(), Player->GetActorLocation());
	for (const TPair<TObjectPtr<UAudioComponent>, float>& Sound : ClearSounds)
	{
		// Walls stand between the player and sounds on the other side of them.
		const bool bWalled = bIndoors != ASkyDreamerDoor::IsIndoors(GetWorld(), Sound.Key->GetComponentLocation());
		// The wind blows harder up the mountain.
		const float Gusts = Sound.Key->Sound && Sound.Key->Sound->GetName() == TEXT("Wind") ? FMath::Lerp(1.f, 2.6f, Height) : 1.f;
		// Falling snow swallows the high tones.
		Sound.Key->SetLowPassFilterEnabled(Clouds > 0.f || bWalled);
		Sound.Key->SetLowPassFilterFrequency(bWalled ? 600.f : FMath::Lerp(18000.f, 1500.f, FMath::Sqrt(Clouds)));
		Sound.Key->SetVolumeMultiplier(Sound.Value * Gusts * FMath::Lerp(1.f, 0.8f, Clouds) * (bWalled ? 0.3f : 1.f));
	}
	if (Fog)
	{
		Fog->SetFogDensity(FMath::Lerp(ClearFog, 0.035f, FMath::Square(Clouds)));
		Fog->SetFogInscatteringColor(FMath::Lerp(ClearFogColor, FLinearColor(0.0115f, 0.0135f, 0.0165f) * Brightness, Clouds));
	}
	if (Settings)
	{
		UKismetMaterialLibrary::SetScalarParameterValue(this, Settings, TEXT("Snow"), Snow);
		UKismetMaterialLibrary::SetScalarParameterValue(this, Settings, TEXT("CloudBrightness"), Brightness);
		UKismetMaterialLibrary::SetVectorParameterValue(this, Settings, TEXT("Drift"), FLinearColor(Drift));
	}
}
