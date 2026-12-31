#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SkyDreamerInteractable.h"
#include "SkyDreamerCamp.generated.h"

class AAmbientSound;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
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

	/** How big the fire burns, from 0 out to 1 in full flame. */
	void SetBurn(float Now) { Burn = Now; }

	float GetBurn() const { return Burn; }

protected:
	UPROPERTY(VisibleAnywhere, Category="Fire")
	TObjectPtr<UPointLightComponent> Light;

	UPROPERTY(EditAnywhere, Category="Fire", meta=(ForceUnits="lm"))
	float Brightness = 28.f;

	float Stirred = 0.f;

	float Burn = 1.f;
};

/** The ring of stones where the campfire burns, once wood is laid in it and lit; it burns down unless more is added. */
UCLASS()
class ASkyDreamerFireRing : public ASkyDreamerInteractable
{
	GENERATED_BODY()

public:
	ASkyDreamerFireRing();

	virtual void BeginPlay() override;

	virtual void Tick(float DeltaSeconds) override;

	virtual void Interact(ASkyDreamerCharacter* Player) override;

	virtual bool IsAvailable(const ASkyDreamerCharacter* Player) const override;

	/** Seconds of burning left. */
	float GetFuel() const { return Fuel; }

	/** Lights the fire at once, for the tour's photos. */
	void Kindle(float Seconds) { Fuel = Seconds; Burn = 1.f; }

protected:
	UPROPERTY(EditAnywhere, Category="Fire")
	TObjectPtr<ASkyDreamerCampfire> Light;

	UPROPERTY(EditAnywhere, Category="Fire")
	TObjectPtr<AAmbientSound> Crackle;

	/** The flames, the ash and the sparks, whose materials take the burn. */
	UPROPERTY(EditAnywhere, Category="Fire")
	TArray<TObjectPtr<AActor>> Pieces;

	/** How long one armful of wood burns. */
	UPROPERTY(EditAnywhere, Category="Fire", meta=(ForceUnits="s"))
	float ArmfulSeconds = 600.f;

	UPROPERTY(EditAnywhere, Category="Fire", meta=(ForceUnits="s"))
	float MostSeconds = 1500.f;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Materials;

	float Fuel = 0.f;

	float Burn = 0.f;

	float Volume = 0.55f;
};

/** Logs stacked by the chopping block, one for each armful of firewood: it runs out, and a felled tree stacks more. */
UCLASS()
class ASkyDreamerWoodpile : public ASkyDreamerInteractable
{
	GENERATED_BODY()

public:
	ASkyDreamerWoodpile();

	virtual void BeginPlay() override;

	virtual void Interact(ASkyDreamerCharacter* Player) override;

	virtual bool IsAvailable(const ASkyDreamerCharacter* Player) const override;

	int32 GetStock() const { return Stock; }

	/** Takes one log off the top, if any is left. */
	bool TakeOne();

protected:
	UPROPERTY(VisibleAnywhere, Category="Wood")
	TObjectPtr<UInstancedStaticMeshComponent> Logs;

	UPROPERTY(EditAnywhere, Category="Wood")
	int32 Stock = 2;

	UPROPERTY(EditAnywhere, Category="Wood")
	int32 Most = 12;

	/** How many logs one felled tree is cut into. */
	UPROPERTY(EditAnywhere, Category="Wood")
	int32 LogsPerTree = 4;

	void Stack();
};

/** A stump with an axe in it, by a pile of logs: E splits a log into an armful of firewood. */
UCLASS()
class ASkyDreamerChoppingBlock : public ASkyDreamerInteractable
{
	GENERATED_BODY()

public:
	ASkyDreamerChoppingBlock();

	virtual void Tick(float DeltaSeconds) override;

	virtual void Interact(ASkyDreamerCharacter* Player) override;

	virtual bool IsAvailable(const ASkyDreamerCharacter* Player) const override;

	/** Hides the axe in the stump while it is out felling a tree. */
	void LendAxe(bool bLent);

protected:
	UPROPERTY(VisibleAnywhere, Category="Chopping")
	TObjectPtr<UStaticMeshComponent> Stump;

	/** Pivots at the end of its handle, held over the stump. */
	UPROPERTY(VisibleAnywhere, Category="Chopping")
	TObjectPtr<UStaticMeshComponent> Axe;

	UPROPERTY(VisibleAnywhere, Category="Chopping")
	TObjectPtr<UStaticMeshComponent> HalfLeft;

	UPROPERTY(VisibleAnywhere, Category="Chopping")
	TObjectPtr<UStaticMeshComponent> HalfRight;

	UPROPERTY(EditAnywhere, Category="Chopping")
	TArray<TObjectPtr<USoundBase>> Blows;

	UPROPERTY(EditAnywhere, Category="Chopping")
	TObjectPtr<ASkyDreamerWoodpile> Pile;

	/** Seconds into the three blows, or below 0 while the axe rests. */
	float Chopping = -1.f;

	UPROPERTY()
	TObjectPtr<ASkyDreamerCharacter> Chopper;

	void Pose();
};

/** A spruce near the cabin that can be felled with the axe, then cut into a log to carry to the woodpile. */
UCLASS()
class ASkyDreamerTree : public ASkyDreamerInteractable
{
	GENERATED_BODY()

public:
	ASkyDreamerTree();

	virtual void BeginPlay() override;

	virtual void Tick(float DeltaSeconds) override;

	virtual void Interact(ASkyDreamerCharacter* Player) override;

	virtual bool IsAvailable(const ASkyDreamerCharacter* Player) const override;

protected:
	/** Pivots at the foot of the trunk and tips over away from the feller. */
	UPROPERTY(VisibleAnywhere, Category="Tree")
	TObjectPtr<USceneComponent> Hinge;

	UPROPERTY(VisibleAnywhere, Category="Tree")
	TObjectPtr<UStaticMeshComponent> Crown;

	UPROPERTY(VisibleAnywhere, Category="Tree")
	TObjectPtr<UStaticMeshComponent> Stump;

	UPROPERTY(VisibleAnywhere, Category="Tree")
	TObjectPtr<UStaticMeshComponent> Axe;

	UPROPERTY(EditAnywhere, Category="Tree", meta=(ForceUnits="cm"))
	float TrunkRadius = 12.f;

	UPROPERTY(EditAnywhere, Category="Tree")
	TArray<TObjectPtr<USoundBase>> Blows;

	UPROPERTY(EditAnywhere, Category="Tree")
	TObjectPtr<USoundBase> Crash;

	enum class EState : uint8 { Standing, Felling, Falling, Fallen, Cutting, Gone };

	EState State = EState::Standing;

	float Clock = 0.f;

	float FallYaw = 0.f;

	/** Where the feller stands, facing along X. */
	FTransform Feller;

	UPROPERTY()
	TObjectPtr<ASkyDreamerCharacter> Chopper;

	UPROPERTY()
	TObjectPtr<ASkyDreamerChoppingBlock> Block;

	void BeginChopping(ASkyDreamerCharacter* Player, const FVector& Feet, float Yaw, EState Next);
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

/** A fishing kit on the ice: E drills a hole and sits on the stool; now and then a fish bites, to pull up and let go or keep. */
UCLASS()
class ASkyDreamerIceHole : public ASkyDreamerSeat
{
	GENERATED_BODY()

public:
	ASkyDreamerIceHole();

	virtual void BeginPlay() override;

	virtual void Tick(float DeltaSeconds) override;

	virtual void Interact(ASkyDreamerCharacter* Player) override;

	virtual bool IsAvailable(const ASkyDreamerCharacter* Player) const override;

	/** E, or F to keep the fish, while sitting here: false when there is nothing to do but stand up. */
	bool Use(bool bKeep);

	/** What E and F do right now while sitting here, if anything. */
	bool GetCall(FText& Out) const;

	/** How far the hands are raised with the rod, in degrees. */
	float GetArmLift() const { return 25.f * Lift; }

protected:
	UPROPERTY(VisibleAnywhere, Category="Fishing")
	TObjectPtr<UStaticMeshComponent> Stool;

	UPROPERTY(VisibleAnywhere, Category="Fishing")
	TObjectPtr<UStaticMeshComponent> Hole;

	/** Pivots at the tip of its blade. */
	UPROPERTY(VisibleAnywhere, Category="Fishing")
	TObjectPtr<UStaticMeshComponent> Auger;

	UPROPERTY(VisibleAnywhere, Category="Fishing")
	TObjectPtr<UStaticMeshComponent> Bucket;

	/** Pivots at the end of its handle, pointing along X. */
	UPROPERTY(VisibleAnywhere, Category="Fishing")
	TObjectPtr<UStaticMeshComponent> Rod;

	/** One metre long, hanging down from its top. */
	UPROPERTY(VisibleAnywhere, Category="Fishing")
	TObjectPtr<UStaticMeshComponent> Line;

	/** Hangs down from its mouth. */
	UPROPERTY(VisibleAnywhere, Category="Fishing")
	TObjectPtr<UStaticMeshComponent> Fish;

	UPROPERTY(VisibleAnywhere, Category="Fishing")
	TObjectPtr<UInstancedStaticMeshComponent> Kept;

	UPROPERTY(EditAnywhere, Category="Fishing")
	TObjectPtr<USoundBase> DrillSound;

	UPROPERTY(EditAnywhere, Category="Fishing")
	TObjectPtr<USoundBase> Plop;

	UPROPERTY(EditAnywhere, Category="Fishing")
	TObjectPtr<USoundBase> Splash;

	UPROPERTY(EditAnywhere, Category="Fishing", meta=(ForceUnits="s"))
	float ShortestWait = 30.f;

	UPROPERTY(EditAnywhere, Category="Fishing", meta=(ForceUnits="s"))
	float LongestWait = 120.f;

	enum class EState : uint8 { Kit, Drilling, Ready, Waiting, Bite, Reeling, Holding, Dropping };

	EState State = EState::Kit;

	float Clock = 0.f;

	float Lift = 0.f;

	int32 Caught = 0;

	/** How high the fish hung when let go. */
	float DropFrom = 0.f;

	UPROPERTY()
	TObjectPtr<ASkyDreamerCharacter> Fisher;

	void Wait();

	void PoseRod(float Pitch, float Hanging);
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
