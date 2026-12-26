#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SkyDreamerWeather.generated.h"

class UAudioComponent;
class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UMaterialParameterCollection;

enum class ESkyDreamerWeather : uint8 { Auto, Clear, LightSnow, HeavySnow };

/** One amount of snow, from 0 for a clear night to 1 for heavy snow, drives everything the weather changes. */
UCLASS()
class USkyDreamerWeather : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	void Choose(ESkyDreamerWeather NewChoice);

	ESkyDreamerWeather GetChoice() const { return Choice; }

	/** How much snow is falling now, from 0 for a clear night to 1 for heavy snow. */
	float GetSnow() const { return Snow; }

	virtual void OnWorldBeginPlay(UWorld& World) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(USkyDreamerWeather, STATGROUP_Tickables); }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override
	{
		return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
	}

private:
	void ChangeAutoWeather();

	void ApplySnow();

	/** What the map was built with, on a clear night. */
	UPROPERTY()
	TMap<TObjectPtr<UDirectionalLightComponent>, float> ClearLights;

	UPROPERTY()
	TMap<TObjectPtr<UAudioComponent>, float> ClearSounds;

	UPROPERTY()
	TObjectPtr<UExponentialHeightFogComponent> Fog;

	float ClearFog = 0.f;
	FLinearColor ClearFogColor = FLinearColor::Black;

	UPROPERTY()
	TObjectPtr<UMaterialParameterCollection> Settings;

	ESkyDreamerWeather Choice = ESkyDreamerWeather::Auto;
	float Snow = 0.f;
	float AutoSnow = 0.f;
	float SecondsLeft = 0.f;
	/** How far the wind and gravity have carried the flakes. */
	FVector Drift = FVector::ZeroVector;
};
