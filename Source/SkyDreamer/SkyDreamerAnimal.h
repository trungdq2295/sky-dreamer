#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SkyDreamerAnimal.generated.h"

class USoundAttenuation;
class USoundBase;
class UStaticMeshComponent;

UENUM()
enum class ESkyDreamerAnimalKind : uint8 { Reindeer, Husky };

/**
 * A reindeer or a husky living its own life near its home: walking, grazing, pawing the snow, lying down, running.
 * Reindeer move off when the player comes close; huskies chase each other. Built from the parts of make_animals.py.
 */
UCLASS()
class ASkyDreamerAnimal : public AActor
{
	GENERATED_BODY()

public:
	ASkyDreamerAnimal();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, Category="Animal")
	ESkyDreamerAnimalKind Kind = ESkyDreamerAnimalKind::Reindeer;

	/** Animals with the same herd keep together, and huskies of one herd play with each other. */
	UPROPERTY(EditAnywhere, Category="Animal")
	int32 Herd = 0;

	/** Body, head, tail, then the upper and lower front left, front right, hind left and hind right legs. */
	UPROPERTY(EditAnywhere, Category="Animal")
	TArray<TObjectPtr<UStaticMesh>> PartMeshes;

	UPROPERTY(EditAnywhere, Category="Animal")
	TArray<TObjectPtr<USoundBase>> Steps;

	/** Barks and other calls, now and then. */
	UPROPERTY(EditAnywhere, Category="Animal")
	TArray<TObjectPtr<USoundBase>> Calls;

private:
	enum class EMode : uint8 { Stand, Walk, Graze, Dig, Rest, Run, Flee, Chase };

	void Decide();
	void Behave(float DeltaSeconds, const FVector& Player);
	void Move(float DeltaSeconds);
	void Pose();
	bool CanStand(const FVector& Spot, FVector* Ground = nullptr) const;
	bool PickSpot(const FVector& Around, float Radius, FVector& Spot) const;
	ASkyDreamerAnimal* Partner() const;
	void Startle(const FVector& Player);
	void Go(EMode NewMode, const FVector& Spot, float NewSpeed, float Seconds);

	UPROPERTY(VisibleAnywhere, Category="Animal")
	TArray<TObjectPtr<UStaticMeshComponent>> Parts;

	UPROPERTY(Transient)
	TObjectPtr<USoundAttenuation> Hearing;

	/** The husky this one chases, or that chases it. */
	TWeakObjectPtr<ASkyDreamerAnimal> Playmate;

	TArray<FVector> Busy;
	EMode Mode = EMode::Stand;
	FVector Origin = FVector::ZeroVector;
	FVector Home = FVector::ZeroVector;
	FVector Target = FVector::ZeroVector;
	float ModeLeft = 0.f;
	float Speed = 0.f;
	float WantedSpeed = 0.f;
	float Yaw = 0.f;
	float GroundPitch = 0.f;
	/** How far through the step cycle, in cycles. */
	float Phase = 0.f;
	float Lie = 0.f;
	float HeadDown = 0.f;
	float Paw = 0.f;
	float Time = 0.f;
	float NextCall = 0.f;
	float Seed = 0.f;
	float Shuffle = 0.f;
	float Calm = 0.f;
	bool bShy = false;
	float Phases[4] = { 0.f, 0.f, 0.f, 0.f };
	bool bHidden = false;
	bool bTreadmill = false;
};
