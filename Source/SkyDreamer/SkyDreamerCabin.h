#pragma once

#include "CoreMinimal.h"
#include "SkyDreamerInteractable.h"
#include "SkyDreamerCabin.generated.h"

class UBoxComponent;
class USoundBase;
class UStaticMeshComponent;

/** The cabin door: swings open into the room with E, and knows the room behind it. */
UCLASS()
class ASkyDreamerDoor : public ASkyDreamerInteractable
{
	GENERATED_BODY()

public:
	ASkyDreamerDoor();

	virtual void Tick(float DeltaSeconds) override;

	virtual void Interact(ASkyDreamerCharacter* Player) override;

	/** Whether a place is inside the room of any door. */
	static bool IsIndoors(const UWorld* World, const FVector& Location);

protected:
	UPROPERTY(VisibleAnywhere, Category="Door")
	TObjectPtr<USceneComponent> Hinge;

	UPROPERTY(VisibleAnywhere, Category="Door")
	TObjectPtr<UStaticMeshComponent> Panel;

	/** The room this door opens into. */
	UPROPERTY(VisibleAnywhere, Category="Door")
	TObjectPtr<UBoxComponent> Room;

	UPROPERTY(EditAnywhere, Category="Door")
	TObjectPtr<USoundBase> OpenSound;

	UPROPERTY(EditAnywhere, Category="Door")
	TObjectPtr<USoundBase> CloseSound;

	/** How far the door swings into the room, in degrees. */
	UPROPERTY(EditAnywhere, Category="Door")
	float OpenAngle = 100.f;

	bool bOpen = false;

	float Angle = 0.f;
};
