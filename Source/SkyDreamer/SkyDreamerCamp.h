#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SkyDreamerInteractable.h"
#include "SkyDreamerCamp.generated.h"

class UPointLightComponent;
class UStaticMeshComponent;

/** The restless light of a campfire. */
UCLASS()
class ASkyDreamerCampfire : public AActor
{
	GENERATED_BODY()

public:
	ASkyDreamerCampfire();

	virtual void Tick(float DeltaSeconds) override;

	/** Flares up for a moment, 0 to 1. */
	void Stir(float Strength) { Stirred = FMath::Max(Stirred, Strength); }

protected:
	UPROPERTY(VisibleAnywhere, Category="Fire")
	TObjectPtr<UPointLightComponent> Light;

	UPROPERTY(EditAnywhere, Category="Fire", meta=(ForceUnits="lm"))
	float Brightness = 28.f;

	float Stirred = 0.f;
};

/** A place to sit: on the ground under the hips, facing the way the sitter looks. */
UCLASS()
class ASkyDreamerSeat : public ASkyDreamerInteractable
{
	GENERATED_BODY()

public:
	ASkyDreamerSeat();

	virtual void Interact(ASkyDreamerCharacter* Player) override;
};

/** A kayak on the fjord: a seat that floats and is paddled. */
UCLASS()
class ASkyDreamerKayak : public ASkyDreamerSeat
{
	GENERATED_BODY()

public:
	ASkyDreamerKayak();

	virtual void Tick(float DeltaSeconds) override;

	/** Paddling while held: forward and back from -1 to 1, turning from -1 to 1. */
	void Paddle(float Forward, float Turn);

	/** Where the paddler can step out onto land or the pier, if anywhere is close. */
	bool FindLanding(FVector& Spot) const;

	/** How far the stroke has come, in turns of the paddle. */
	float Stroke = 0.f;

	/** How hard the paddle works right now, 0 to 1. */
	float Effort = 0.f;

protected:
	UPROPERTY(VisibleAnywhere, Category="Kayak")
	TObjectPtr<UStaticMeshComponent> Hull;

	UPROPERTY(EditAnywhere, Category="Kayak")
	TArray<TObjectPtr<USoundBase>> Strokes;

	UPROPERTY(EditAnywhere, Category="Kayak", meta=(ForceUnits="cm/s"))
	float TopSpeed = 260.f;

	float Speed = 0.f;

	float TurnSpeed = 0.f;

	float WantForward = 0.f;

	float WantTurn = 0.f;

	float Rocking = 0.f;

	bool Blocked(const FVector& From, const FVector& To) const;
};
