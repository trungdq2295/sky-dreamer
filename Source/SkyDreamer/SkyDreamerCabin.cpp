#include "SkyDreamerCabin.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"

ASkyDreamerDoor::ASkyDreamerDoor()
{
	PrimaryActorTick.bCanEverTick = true;
	Prompt = NSLOCTEXT("SkyDreamer", "OpenDoor", "Open the door");
	Range = 170.f;
	Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
	Hinge->SetupAttachment(RootComponent);
	Hinge->SetMobility(EComponentMobility::Movable);
	Panel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Panel"));
	Panel->SetupAttachment(Hinge);
	Panel->SetMobility(EComponentMobility::Movable);
	Panel->SetCollisionProfileName(TEXT("BlockAll"));
	Room = CreateDefaultSubobject<UBoxComponent>(TEXT("Room"));
	Room->SetupAttachment(RootComponent);
	Room->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ASkyDreamerDoor::Interact(ASkyDreamerCharacter* Player)
{
	bOpen = !bOpen;
	Prompt = bOpen ? NSLOCTEXT("SkyDreamer", "CloseDoor", "Close the door") : NSLOCTEXT("SkyDreamer", "OpenDoor", "Open the door");
	if (USoundBase* Sound = bOpen ? OpenSound : CloseSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Panel->GetComponentLocation(), FMath::FRandRange(0.85f, 1.f), FMath::FRandRange(0.95f, 1.05f));
	}
}

void ASkyDreamerDoor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// Slow at first and at the end, like a heavy door on old hinges.
	const float Target = bOpen ? OpenAngle : 0.f;
	Angle = FMath::FInterpTo(Angle, Target, DeltaSeconds, 1.8f);
	Hinge->SetRelativeRotation(FRotator(0.f, Angle, 0.f));
}

bool ASkyDreamerDoor::IsIndoors(const UWorld* World, const FVector& Location)
{
	for (TActorIterator<ASkyDreamerDoor> It(World); It; ++It)
	{
		const FTransform Box = It->Room->GetComponentTransform();
		const FVector Local = Box.InverseTransformPosition(Location);
		const FVector Extent = It->Room->GetUnscaledBoxExtent();
		if (FMath::Abs(Local.X) < Extent.X && FMath::Abs(Local.Y) < Extent.Y && FMath::Abs(Local.Z) < Extent.Z)
		{
			return true;
		}
	}
	return false;
}
