#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SkyDreamerSky.generated.h"

class ACelestialVaultDaySequenceActor;
class UDirectionalLightComponent;
class UInstancedStaticMeshComponent;
class UMaterialParameterCollection;

enum class ESkyDreamerClock : uint8 { Real, Slow, Fast };

/** Moves the night along: the clock, the moods of the aurora, shooting stars and the reindeer among the stars. */
UCLASS()
class USkyDreamerSky : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	void SetClock(ESkyDreamerClock NewClock);

	ESkyDreamerClock GetClock() const { return Clock; }

	/** With night only, dawn never comes: the screen fades to dark and the clock goes back to the start of the night. */
	void SetNightOnly(bool bOnly) { bNightOnly = bOnly; }

	bool IsNightOnly() const { return bNightOnly; }

	void AllowReindeer(bool bAllow) { bReindeer = bAllow; }

	bool IsReindeerAllowed() const { return bReindeer; }

	/** 1 is the aurora as it was built. */
	float GetAuroraStrength() const { return AuroraStrength; }

	/** How bright clouds are compared to a moonlit night: less once the Moon is down, far more in twilight. */
	float GetCloudBrightness() const;

	/** The clock of the night, in hours from 0 to 24. */
	float GetHour() const;

	/** How high the Moon stands, in degrees: below 0 once it has set. */
	float GetMoonDegreesUp() const;

	/** How far through its month the Moon is: 0 new, 0.5 full. */
	float GetMoonPhase() const;

	virtual void OnWorldBeginPlay(UWorld& World) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(USkyDreamerSky, STATGROUP_Tickables); }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override
	{
		return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
	}

private:
	void MakeBrightStarsStandOut();

	void TickAurora(float DeltaSeconds);

	void TickShootingStar(float DeltaSeconds);

	void TickReindeer(float DeltaSeconds);

	void TickNightOnly();

	UPROPERTY()
	TObjectPtr<ACelestialVaultDaySequenceActor> Sky;

	UPROPERTY()
	TObjectPtr<UDirectionalLightComponent> Sun;

	UPROPERTY()
	TObjectPtr<UDirectionalLightComponent> Moon;

	UPROPERTY()
	TObjectPtr<UMaterialParameterCollection> Settings;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Stars;

	ESkyDreamerClock Clock = ESkyDreamerClock::Slow;
	bool bNightOnly = false;
	/** When the faded screen goes back to the start of the night, or below 0 while no fade is under way. */
	float NightJumpAt = -1.f;
	bool bReindeer = true;
	bool bReindeerOut = false;
	float Reindeer = 0.f;
	/** How long the player has looked at its stars, then how long it has been out or away. */
	float ReindeerSeconds = 0.f;
	float ReindeerRest = 0.f;

	float AuroraStrength = 1.f;
	float AuroraSeconds = 0.f;
	float Seconds = 0.f;
	float NextBurst = 0.f;
	float BurstLength = 0.f;

	float NextShootingStar = 0.f;
	float ShootingStarStart = -10.f;
	float ShootingStarLength = 0.f;
	float ShootingStarBrightness = 0.f;
	FVector ShootingStarFrom = FVector::UpVector;
	FVector ShootingStarTo = FVector::UpVector;
};
