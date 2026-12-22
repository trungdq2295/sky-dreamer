#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SkyDreamerInteractable.h"
#include "SkyDreamerCamp.generated.h"

class UPointLightComponent;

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
