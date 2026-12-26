#include "SkyDreamerCabin.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "SkyDreamerSky.h"
#include "SkyDreamerWeather.h"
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

ASkyDreamerScreen::ASkyDreamerScreen()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 1.f;
	Text = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Text"));
	SetRootComponent(Text);
	Text->SetHorizontalAlignment(EHTA_Left);
	Text->SetVerticalAlignment(EVRTA_TextTop);
	Text->SetWorldSize(3.f);
	Text->SetTextRenderColor(FColor(150, 185, 230));
	Text->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Text->SetCastShadow(false);
}

void ASkyDreamerScreen::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const USkyDreamerSky* Sky = GetWorld()->GetSubsystem<USkyDreamerSky>();
	const USkyDreamerWeather* Weather = GetWorld()->GetSubsystem<USkyDreamerWeather>();
	if (!Sky || !Weather)
	{
		return;
	}
	const float Hour = Sky->GetHour();
	const int32 Minutes = FMath::FloorToInt(Hour * 60.f);
	const float Aurora = Sky->GetAuroraStrength();
	const TCHAR* Lights = Aurora > 1.45f ? TEXT("dancing, look up") : Aurora > 1.f ? TEXT("bright") : Aurora > 0.75f ? TEXT("glowing") : TEXT("quiet");
	const float Phase = Sky->GetMoonPhase();
	static const TCHAR* Phases[] = { TEXT("new"), TEXT("waxing crescent"), TEXT("first quarter"), TEXT("waxing gibbous"), TEXT("full"),
		TEXT("waning gibbous"), TEXT("last quarter"), TEXT("waning crescent") };
	const TCHAR* Moon = Phases[FMath::FloorToInt(Phase * 8.f + 0.5f) % 8];
	const float Snow = Weather->GetSnow();
	const TCHAR* Falling = Snow > 0.6f ? TEXT("heavy snow") : Snow > 0.15f ? TEXT("light snow") : TEXT("clear");
	// Empty lines come out far taller than written ones, so the time shares the title's line.
	const TCHAR* Bar[] = { TEXT("."), TEXT(".."), TEXT("..."), TEXT("...."), TEXT(".....") };
	const int32 Level = FMath::Clamp(FMath::FloorToInt((Aurora - 0.6f) / 1.1f * 5.f), 0, 4);
	Text->SetText(FText::FromString(FString::Printf(
		TEXT("TONIGHT IN THE FJORD   %02d:%02d<br>aurora   %s %s<br>moon     %s, %s<br>sky      %s"),
		(Minutes / 60) % 24, Minutes % 60, Lights, Bar[Level], Moon, Sky->GetMoonDegreesUp() > 0.f ? TEXT("up") : TEXT("down"), Falling)));
}
