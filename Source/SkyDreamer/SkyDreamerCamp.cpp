#include "SkyDreamerCamp.h"
#include "Components/PointLightComponent.h"
#include "SkyDreamerCharacter.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/AmbientSound.h"
#include "Kismet/GameplayStatics.h"
#include "LandscapeProxy.h"
#include "SkyDreamer.h"

ASkyDreamerCampfire::ASkyDreamerCampfire()
{
	PrimaryActorTick.bCanEverTick = true;
	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	RootComponent = Light;
	Light->SetMobility(EComponentMobility::Movable);
	Light->IntensityUnits = ELightUnits::Lumens;
	Light->Intensity = Brightness;
	Light->bUseTemperature = true;
	Light->Temperature = 1900.f;
	Light->AttenuationRadius = 2200.f;
	Light->SourceRadius = 14.f;
}

void ASkyDreamerCampfire::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Time = GetWorld()->GetTimeSeconds();
	Light->SetIntensity(Burn * Brightness * (1.f + 0.22f * FMath::PerlinNoise1D(Time * 2.3f) + 0.16f * FMath::PerlinNoise1D(Time * 7.1f + 40.f) + 0.45f * Stirred));
	Stirred = FMath::FInterpTo(Stirred, 0.f, DeltaSeconds, 1.5f);
}

ASkyDreamerFireRing::ASkyDreamerFireRing()
{
	PrimaryActorTick.bCanEverTick = true;
	Range = 230.f;
}

void ASkyDreamerFireRing::BeginPlay()
{
	Super::BeginPlay();
	for (AActor* Piece : Pieces)
	{
		if (UStaticMeshComponent* Mesh = Piece ? Piece->FindComponentByClass<UStaticMeshComponent>() : nullptr)
		{
			Materials.Add(Mesh->CreateDynamicMaterialInstance(0));
		}
	}
	if (Crackle)
	{
		Volume = Crackle->GetAudioComponent()->VolumeMultiplier;
	}
}

void ASkyDreamerFireRing::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Fuel = FMath::Max(0.f, Fuel - DeltaSeconds);
	// Catches slowly, and in its last two minutes sinks to embers and goes out.
	const float Wanted = Fuel > 0.f ? FMath::Clamp(Fuel / 120.f, 0.2f, 1.f) : 0.f;
	Burn = FMath::FInterpConstantTo(Burn, Wanted, DeltaSeconds, Wanted > Burn ? 1.f / 15.f : 1.f / 40.f);
	if (Light)
	{
		Light->SetBurn(Burn);
	}
	for (UMaterialInstanceDynamic* Material : Materials)
	{
		if (Material)
		{
			Material->SetScalarParameterValue(TEXT("Burn"), Burn);
		}
	}
	if (Crackle)
	{
		Crackle->GetAudioComponent()->SetVolumeMultiplier(FMath::Max(0.001f, Volume * Burn));
	}
	Prompt = Burn < 0.1f ? NSLOCTEXT("SkyDreamer", "Light", "Light the fire") : NSLOCTEXT("SkyDreamer", "AddWood", "Put wood on the fire");
}

bool ASkyDreamerFireRing::IsAvailable(const ASkyDreamerCharacter* Player) const
{
	return Player->IsCarryingWood();
}

void ASkyDreamerFireRing::Interact(ASkyDreamerCharacter* Player)
{
	if (Player->GiveWood())
	{
		Fuel = FMath::Min(Fuel + ArmfulSeconds, MostSeconds);
		if (Light)
		{
			Light->Stir(0.6f);
		}
		UE_LOG(LogSkyDreamer, Display, TEXT("Wood on the fire: %.0f s of burning"), Fuel);
	}
}

namespace
{
	// Where the chopper stands, in front of the stump, and how the axe swings: three blows, the last splits the log.
	const FVector GChopperAt(-110.f, 0.f, 0.f);
	constexpr float GBlowSeconds = 1.2f;
	constexpr float GRaised = 170.f;
	constexpr float GStrike = 55.f;
	constexpr float GStrikePitch = -104.5f;
	// Lower, the axe reaches a trunk lying on the ground.
	constexpr float GLowStrike = 30.f;
	constexpr float GLowStrikePitch = -140.f;
	constexpr float GLogBottom = 46.f;
	constexpr float GChopSeconds = 3 * GBlowSeconds + 0.6f;
	constexpr int32 GFellBlows = 6;
	constexpr float GFallSeconds = 4.5f;
	// The boughs keep the fallen trunk a little off the ground.
	constexpr float GLieAngle = 83.f;

	/** How far the arms are raised, Seconds into a run of blows. */
	float SwingArms(float Seconds, int32 Count, float Strike)
	{
		const int32 Blow = FMath::Min(Count - 1, FMath::FloorToInt(Seconds / GBlowSeconds));
		const float U = Seconds - Blow * GBlowSeconds;
		const float From = Blow == 0 ? 30.f : Strike;
		if (U < 0.55f)
		{
			return FMath::Lerp(From, GRaised, FMath::SmoothStep(0.f, 0.55f, U));
		}
		if (U < 0.75f)
		{
			return FMath::Lerp(GRaised, Strike, FMath::Square((U - 0.55f) / 0.2f));
		}
		return Strike;
	}

	/** The axe following the hands, from the chopper's feet facing along X. */
	FTransform AxeInHands(float Arms, float Strike, float StrikePitch)
	{
		const float Radians = FMath::DegreesToRadians(Arms);
		const FVector Hands = FVector(0.f, 0.f, 136.f) + 58.f * FVector(FMath::Sin(Radians), 0.f, -FMath::Cos(Radians));
		return FTransform(FRotator(FMath::Lerp(StrikePitch, 20.f, (Arms - Strike) / (GRaised - Strike)), 0.f, 0.f), Hands);
	}
}

ASkyDreamerWoodpile::ASkyDreamerWoodpile()
{
	Prompt = NSLOCTEXT("SkyDreamer", "Stack", "Stack the log");
	Range = 230.f;
	Logs = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Logs"));
	Logs->SetupAttachment(RootComponent);
	Logs->SetMobility(EComponentMobility::Movable);
}

void ASkyDreamerWoodpile::BeginPlay()
{
	Super::BeginPlay();
	Stack();
}

bool ASkyDreamerWoodpile::IsAvailable(const ASkyDreamerCharacter* Player) const
{
	return Player->IsCarryingLog() && Stock < Most;
}

void ASkyDreamerWoodpile::Interact(ASkyDreamerCharacter* Player)
{
	if (Player->GiveLog())
	{
		Stock = FMath::Min(Most, Stock + LogsPerTree);
		Stack();
		UE_LOG(LogSkyDreamer, Display, TEXT("Woodpile: %d logs"), Stock);
	}
}

bool ASkyDreamerWoodpile::TakeOne()
{
	if (Stock <= 0)
	{
		return false;
	}
	--Stock;
	Stack();
	return true;
}

void ASkyDreamerWoodpile::Stack()
{
	Logs->ClearInstances();
	int32 Placed = 0;
	for (int32 Row = 0; Row < 3; ++Row)
	{
		const int32 Count = 5 - Row;
		for (int32 i = 0; i < Count && Placed < Stock; ++i, ++Placed)
		{
			Logs->AddInstance(FTransform(FRotator(0.f, 3.f * FMath::Sin(Placed * 2.3f), 0.f), FVector(3.f * FMath::Sin(Placed * 3.f + Row), (i - (Count - 1) / 2.f) * 25.f, Row * 21.f)));
		}
	}
}

ASkyDreamerChoppingBlock::ASkyDreamerChoppingBlock()
{
	PrimaryActorTick.bCanEverTick = true;
	Prompt = NSLOCTEXT("SkyDreamer", "Chop", "Chop firewood");
	Range = 190.f;
	Stump = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Stump"));
	Stump->SetupAttachment(RootComponent);
	Axe = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Axe"));
	Axe->SetupAttachment(RootComponent);
	Axe->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HalfLeft = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HalfLeft"));
	HalfLeft->SetupAttachment(RootComponent);
	HalfLeft->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HalfRight = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HalfRight"));
	HalfRight->SetupAttachment(RootComponent);
	HalfRight->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Pose();
}

bool ASkyDreamerChoppingBlock::IsAvailable(const ASkyDreamerCharacter* Player) const
{
	return Chopping < 0.f && !Player->IsCarryingWood() && !Player->IsCarryingLog();
}

void ASkyDreamerChoppingBlock::LendAxe(bool bLent)
{
	Axe->SetVisibility(!bLent);
}

void ASkyDreamerChoppingBlock::Interact(ASkyDreamerCharacter* Player)
{
	if (Pile && !Pile->TakeOne())
	{
		return;
	}
	Chopper = Player;
	Chopping = 0.f;
	const FVector At = GetActorTransform().TransformPosition(GChopperAt);
	Player->StartChopping(At, GetActorRotation().Yaw);
}

void ASkyDreamerChoppingBlock::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Chopping < 0.f)
	{
		Prompt = Pile && Pile->GetStock() == 0 ? NSLOCTEXT("SkyDreamer", "NoWood", "No wood left, fell a tree") : NSLOCTEXT("SkyDreamer", "Chop", "Chop firewood");
		Pose();
		return;
	}
	const float Before = Chopping;
	Chopping += DeltaSeconds;
	for (int32 Blow = 0; Blow < 3; ++Blow)
	{
		const float Strike = Blow * GBlowSeconds + 0.75f;
		if (Before < Strike && Chopping >= Strike && Blows.Num() > 0)
		{
			UGameplayStatics::PlaySoundAtLocation(this, Blows[FMath::RandRange(0, Blows.Num() - 1)], GetActorLocation() + FVector(0.f, 0.f, 80.f), 1.f, FMath::RandRange(0.95f, 1.05f));
		}
	}
	if (Chopping >= GChopSeconds)
	{
		Chopping = -1.f;
		if (Chopper)
		{
			Chopper->StopChopping();
			Chopper->TakeWood();
			Chopper = nullptr;
		}
	}
	Pose();
}

void ASkyDreamerChoppingBlock::Pose()
{
	// The arms swing from the shoulders, and the axe follows the hands: up over the head, then down onto the log.
	float Split = 0.f;
	if (Chopping >= 0.f)
	{
		const float Arms = SwingArms(Chopping, 3, GStrike);
		Split = FMath::Clamp((Chopping - (2 * GBlowSeconds + 0.75f)) / 0.35f, 0.f, 1.f);
		if (Chopper)
		{
			Chopper->SetChopArms(Arms);
		}
		const FTransform Held = AxeInHands(Arms, GStrike, GStrikePitch);
		Axe->SetRelativeLocationAndRotation(Held.GetLocation() + GChopperAt, Held.Rotator());
	}
	else
	{
		// Resting, the axe stands stuck in the top of the stump.
		Axe->SetRelativeLocationAndRotation(FVector(-46.f, 12.f, 103.f), FRotator(-140.f, 0.f, 0.f));
	}
	// The halves of the log stand together on the stump, and once split tip over outwards from their bottom edges.
	const float Tip = FMath::DegreesToRadians(90.f * FMath::Square(Split));
	const FVector Offset(13.f * FMath::Cos(Tip) - 19.f * FMath::Sin(Tip), 0.f, 13.f * FMath::Sin(Tip) + 19.f * FMath::Cos(Tip));
	HalfLeft->SetRelativeLocationAndRotation(FVector(-13.f + Offset.X, 0.f, GLogBottom + Offset.Z), FRotator(90.f + FMath::RadiansToDegrees(Tip), 0.f, 0.f));
	HalfRight->SetRelativeLocationAndRotation(FVector(13.f - Offset.X, 0.f, GLogBottom + Offset.Z), FRotator(90.f + FMath::RadiansToDegrees(Tip), 180.f, 0.f));
	const bool bLog = Chopping >= 0.f ? Chopping < GChopSeconds - 0.15f : !Pile || Pile->GetStock() > 0;
	HalfLeft->SetVisibility(bLog);
	HalfRight->SetVisibility(bLog);
}

ASkyDreamerTree::ASkyDreamerTree()
{
	PrimaryActorTick.bCanEverTick = true;
	Prompt = NSLOCTEXT("SkyDreamer", "Fell", "Fell the tree");
	Range = 230.f;
	Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
	Hinge->SetupAttachment(RootComponent);
	Crown = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Crown"));
	Crown->SetupAttachment(Hinge);
	Stump = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Stump"));
	Stump->SetupAttachment(RootComponent);
	Stump->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Stump->SetVisibility(false);
	Axe = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Axe"));
	Axe->SetupAttachment(RootComponent);
	Axe->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Axe->SetVisibility(false);
}

void ASkyDreamerTree::BeginPlay()
{
	Super::BeginPlay();
	for (TActorIterator<ASkyDreamerChoppingBlock> It(GetWorld()); It; ++It)
	{
		Block = *It;
	}
}

bool ASkyDreamerTree::IsAvailable(const ASkyDreamerCharacter* Player) const
{
	return (State == EState::Standing || State == EState::Fallen) && !Player->IsCarryingWood() && !Player->IsCarryingLog();
}

void ASkyDreamerTree::Interact(ASkyDreamerCharacter* Player)
{
	const FVector Base = GetActorLocation();
	if (State == EState::Standing)
	{
		FVector Away = (Base - Player->GetActorLocation()).GetSafeNormal2D();
		if (Away.IsNearlyZero())
		{
			Away = Player->GetActorForwardVector();
		}
		FallYaw = Away.Rotation().Yaw;
		// The hinge turns to the fall, and the crown turns back so the tree looks the same until it tips.
		const float Turn = FallYaw - GetActorRotation().Yaw;
		Hinge->SetRelativeRotation(FRotator(0.f, Turn, 0.f));
		Crown->SetRelativeRotation(FRotator(0.f, -Turn, 0.f));
		// The axe head lands 117 cm in front of the feet, on the near side of the trunk.
		BeginChopping(Player, Base - Away * (117.f + TrunkRadius), FallYaw, EState::Felling);
	}
	else if (State == EState::Fallen)
	{
		const FVector Side = FRotator(0.f, FallYaw + 90.f, 0.f).Vector();
		const FVector Spot = Base + FRotator(0.f, FallYaw, 0.f).Vector() * 220.f;
		const float Near = FVector::DotProduct(Player->GetActorLocation() - Spot, Side) >= 0.f ? 1.f : -1.f;
		BeginChopping(Player, Spot + Side * Near * 75.f, (-Side * Near).Rotation().Yaw, EState::Cutting);
	}
}

void ASkyDreamerTree::BeginChopping(ASkyDreamerCharacter* Player, const FVector& Feet, float Yaw, EState Next)
{
	FVector Ground = Feet;
	FHitResult Hit;
	FCollisionQueryParams Query(NAME_None, false, this);
	Query.AddIgnoredActor(Player);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Feet + FVector(0.f, 0.f, 300.f), Feet - FVector(0.f, 0.f, 300.f), ECC_Visibility, Query))
	{
		Ground = Hit.ImpactPoint;
	}
	Chopper = Player;
	State = Next;
	Clock = 0.f;
	Feller = FTransform(FRotator(0.f, Yaw, 0.f), Ground);
	Player->StartChopping(Ground, Yaw);
	Axe->SetVisibility(true);
	if (Block)
	{
		Block->LendAxe(true);
	}
}

void ASkyDreamerTree::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (State == EState::Standing || State == EState::Fallen || State == EState::Gone)
	{
		return;
	}
	const float Before = Clock;
	Clock += DeltaSeconds;
	const float Turn = FallYaw - GetActorRotation().Yaw;
	if (State == EState::Falling)
	{
		// Slow to start, then faster and faster, and a small bounce on the boughs.
		const float T = Clock / GFallSeconds;
		const float After = Clock - GFallSeconds;
		const float Angle = T < 1.f ? GLieAngle * FMath::Pow(T, 2.6f) : GLieAngle - 3.f * FMath::Exp(-5.f * After) * FMath::Abs(FMath::Sin(After * 10.f));
		Hinge->SetRelativeRotation(FRotator(-Angle, Turn, 0.f));
		if (After > 1.2f)
		{
			State = EState::Fallen;
			Prompt = NSLOCTEXT("SkyDreamer", "CutLog", "Cut into a log");
			Range = 330.f;
		}
		return;
	}

	const bool bFelling = State == EState::Felling;
	const int32 Count = bFelling ? GFellBlows : 3;
	const float Strike = bFelling ? GStrike : GLowStrike;
	const float StrikePitch = bFelling ? GStrikePitch : GLowStrikePitch;
	const FTransform Head = AxeInHands(Strike, Strike, StrikePitch);
	for (int32 Blow = 0; Blow < Count; ++Blow)
	{
		const float At = Blow * GBlowSeconds + 0.75f;
		if (Before < At && Clock >= At && Blows.Num() > 0)
		{
			UGameplayStatics::PlaySoundAtLocation(this, Blows[FMath::RandRange(0, Blows.Num() - 1)], (Head * Feller).GetLocation(), 1.f, FMath::RandRange(0.9f, 1.0f));
		}
	}
	const float Arms = SwingArms(Clock, Count, Strike);
	if (Chopper)
	{
		Chopper->SetChopArms(Arms);
	}
	const FTransform Held = AxeInHands(Arms, Strike, StrikePitch) * Feller;
	Axe->SetWorldLocationAndRotation(Held.GetLocation(), Held.Rotator());
	if (bFelling && Clock > 0.75f)
	{
		// Each blow shakes the crown.
		const float Since = FMath::Fmod(Clock - 0.75f, GBlowSeconds);
		Hinge->SetRelativeRotation(FRotator(-0.7f * FMath::Exp(-3.f * Since) * FMath::Sin(Since * 18.f), Turn, 0.f));
	}

	const float Done = bFelling ? Count * GBlowSeconds - 0.15f : Count * GBlowSeconds + 0.6f;
	if (Clock < Done)
	{
		return;
	}
	Axe->SetVisibility(false);
	if (Block)
	{
		Block->LendAxe(false);
	}
	if (Chopper)
	{
		Chopper->StopChopping();
	}
	Clock = 0.f;
	if (bFelling)
	{
		State = EState::Falling;
		Crown->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Stump->SetVisibility(true);
		if (Crash)
		{
			UGameplayStatics::PlaySoundAtLocation(this, Crash, GetActorLocation() + FVector(0.f, 0.f, 300.f));
		}
	}
	else
	{
		State = EState::Gone;
		Crown->SetVisibility(false);
		if (Chopper)
		{
			Chopper->TakeLog();
		}
	}
	Chopper = nullptr;
}

ASkyDreamerSeat::ASkyDreamerSeat()
{
	Prompt = NSLOCTEXT("SkyDreamer", "Sit", "Sit down");
}

void ASkyDreamerSeat::Interact(ASkyDreamerCharacter* Player)
{
	Player->SitOn(this);
}

ASkyDreamerKayak::ASkyDreamerKayak()
{
	PrimaryActorTick.bCanEverTick = true;
	Prompt = NSLOCTEXT("SkyDreamer", "Kayak", "Get in the kayak");
	// The kayak floats below the pier, so it is reached from higher up.
	Range = 260.f;
	Hull = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Hull"));
	Hull->SetupAttachment(RootComponent);
	Hull->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Hull->SetMobility(EComponentMobility::Movable);
}

void ASkyDreamerKayak::Paddle(float Forward, float Turn)
{
	WantForward = Forward;
	WantTurn = Turn;
}

bool ASkyDreamerKayak::Blocked(const FVector& From, const FVector& To) const
{
	FHitResult Hit;
	FCollisionQueryParams Query(NAME_None, false, this);
	Query.AddIgnoredActor(UGameplayStatics::GetPlayerPawn(this, 0));
	if (GetWorld()->SweepSingleByChannel(Hit, From + FVector(0.f, 0.f, 12.f), To + FVector(0.f, 0.f, 12.f), FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(28.f), Query))
	{
		return true;
	}
	// The shore rises under the bow before it stands out of the water.
	return GetWorld()->LineTraceSingleByChannel(Hit, To + FVector(0.f, 0.f, 50.f), To - FVector(0.f, 0.f, 22.f), ECC_Visibility, Query);
}

void ASkyDreamerKayak::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Time = GetWorld()->GetTimeSeconds();
	const float Pull = FMath::Abs(WantForward) + 0.6f * FMath::Abs(WantTurn);
	Effort = FMath::FInterpTo(Effort, FMath::Min(1.f, Pull), DeltaSeconds, 3.f);
	const float Before = Stroke;
	Stroke += DeltaSeconds * Effort * 0.55f * (WantForward < 0.f ? -1.f : 1.f);
	if (FMath::FloorToInt(Before * 2.f) != FMath::FloorToInt(Stroke * 2.f) && Strokes.Num() > 0 && Effort > 0.3f)
	{
		const FVector Blade = GetActorLocation() + GetActorRightVector() * (FMath::Frac(Stroke) < 0.5f ? 110.f : -110.f);
		UGameplayStatics::PlaySoundAtLocation(this, Strokes[FMath::RandRange(0, Strokes.Num() - 1)], Blade, FMath::RandRange(0.7f, 1.f), FMath::RandRange(0.9f, 1.1f));
	}

	// The boat speeds up with each pull of the paddle and glides on long after.
	Speed += WantForward * 150.f * DeltaSeconds * (0.6f + 0.4f * FMath::Abs(FMath::Sin(Stroke * UE_PI * 2.f)));
	Speed -= Speed * (FMath::Abs(Speed) > 40.f ? 0.22f : 0.6f) * DeltaSeconds;
	Speed = FMath::Clamp(Speed, -TopSpeed * 0.4f, TopSpeed);
	TurnSpeed = FMath::FInterpTo(TurnSpeed, WantTurn * 34.f, DeltaSeconds, 1.6f);

	FRotator Heading(0.f, GetActorRotation().Yaw + TurnSpeed * DeltaSeconds, 0.f);
	const FVector Here = GetActorLocation();
	FVector Next = Here + Heading.Vector() * Speed * DeltaSeconds;
	const FVector Bow = Heading.Vector() * (Speed >= 0.f ? 200.f : -200.f);
	if (Blocked(Here + Bow, Next + Bow))
	{
		Speed *= -0.15f;
		Next = Here;
	}
	SetActorLocationAndRotation(FVector(Next.X, Next.Y, Here.Z), Heading);

	// Small waves rock the hull, more when it runs fast.
	Rocking = FMath::FInterpTo(Rocking, FMath::Abs(Speed) / TopSpeed, DeltaSeconds, 1.f);
	Hull->SetRelativeRotation(FRotator(1.2f * FMath::Sin(Time * 0.9f) + 1.5f * Rocking, 0.f, 2.f * FMath::Sin(Time * 0.7f + 1.f) + 0.08f * TurnSpeed));
	Hull->SetRelativeLocation(FVector(0.f, 0.f, 1.5f * FMath::Sin(Time * 1.1f)));
	WantForward = WantTurn = 0.f;
}

bool ASkyDreamerKayak::FindLanding(FVector& Spot) const
{
	FCollisionQueryParams Query(NAME_None, false, this);
	Query.AddIgnoredActor(UGameplayStatics::GetPlayerPawn(this, 0));
	for (float Reach : { 120.f, 200.f, 300.f })
	{
		for (int32 i = 0; i < 12; ++i)
		{
			const FVector Try = GetActorLocation() + GetActorRotation().RotateVector(FRotator(0.f, i * 30.f + 90.f, 0.f).Vector() * Reach);
			FHitResult Hit;
			if (GetWorld()->LineTraceSingleByChannel(Hit, Try + FVector(0.f, 0.f, 300.f), Try - FVector(0.f, 0.f, 100.f), ECC_Visibility, Query)
				&& Hit.ImpactPoint.Z > GetActorLocation().Z + 15.f && Hit.ImpactNormal.Z > 0.75f)
			{
				Spot = Hit.ImpactPoint;
				return true;
			}
		}
	}
	return false;
}
