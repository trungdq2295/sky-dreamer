#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SkyDreamerInteractable.generated.h"

class ASkyDreamerCharacter;

/** Something the player can use with E when close to it. */
UCLASS(Abstract)
class ASkyDreamerInteractable : public AActor
{
	GENERATED_BODY()

public:
	ASkyDreamerInteractable();

	/** What E does here, shown at the bottom of the screen. */
	UPROPERTY(EditAnywhere, Category="Interaction")
	FText Prompt;

	/** How near the player must be, in cm. */
	UPROPERTY(EditAnywhere, Category="Interaction")
	float Range = 200.f;

	virtual void Interact(ASkyDreamerCharacter* Player) PURE_VIRTUAL(ASkyDreamerInteractable::Interact, );

	/** Whether E does anything here for this player right now. */
	virtual bool IsAvailable(const ASkyDreamerCharacter* Player) const { return true; }
};
