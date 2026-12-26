#include "SkyDreamerAnimal.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Landscape.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SkyDreamer.h"
#include "SkyDreamerCabin.h"
#include "SkyDreamerInteractable.h"
#include "Sound/SoundAttenuation.h"

namespace
{
// Joints as make_animals.py lists them, for the legs on one side; the other side mirrors them.
struct FBuild
{
	FVector Neck, Tail, FrontHip, FrontKnee, HindHip, HindKnee;
	float Walk, Trot, Run;
	/** Ground covered in one cycle of the legs at each gait, in cm. */
	float WalkStride, TrotStride, RunStride;
	float Leg;
	float Reach;
	float Roam;
	/** How far the body sinks when lying down. */
	float Drop;
	/** How far down the neck turns to bring the mouth to the snow. */
	float Graze;
	float Wary;
	float Fright;
	float Loud;
};

const FBuild GReindeer{ { 52, 0, 94 }, { -66, 0, 100 }, { 44, 12, 92 }, { 46, 12, 50 }, { -50, 12, 92 }, { -58, 12, 46 },
	110.f, 330.f, 850.f, 130.f, 230.f, 420.f, 92.f, 55.f, 6000.f, 58.f, 82.f, 1200.f, 500.f, 0.45f };
const FBuild GHusky{ { 26, 0, 44 }, { -33, 0, 50 }, { 20, 7, 46 }, { 21, 7, 24 }, { -22, 7, 46 }, { -27, 7, 20 },
	120.f, 300.f, 750.f, 70.f, 115.f, 200.f, 46.f, 25.f, 2500.f, 26.f, 72.f, 300.f, 0.f, 0.25f };

// Where in the cycle each leg (front left, front right, hind left, hind right) touches down, and the share of the cycle it stays down.
struct FGait
{
	float Offsets[4];
	float Duty;
	float Knee;
	float Bob;
};
const FGait GWalk{ { 0.25f, 0.75f, 0.f, 0.5f }, 0.62f, 35.f, 1.2f };
const FGait GTrot{ { 0.f, 0.5f, 0.5f, 0.f }, 0.45f, 55.f, 2.5f };
const FGait GGallop{ { 0.5f, 0.62f, 0.f, 0.12f }, 0.35f, 70.f, 6.f };

float Trotting(const FBuild& Build, float Speed) { return FMath::SmoothStep(Build.Walk * 1.3f, Build.Walk * 1.9f, Speed); }
float Running(const FBuild& Build, float Speed) { return FMath::SmoothStep(Build.Trot * 1.15f, Build.Trot * 1.6f, Speed); }
float StrideAt(const FBuild& Build, float Speed)
{
	return FMath::Lerp(FMath::Lerp(Build.WalkStride, Build.TrotStride, Trotting(Build, Speed)), Build.RunStride, Running(Build, Speed));
}

const float GLeapTime = 0.7f;

FTransform Turn(const FVector& Joint, const FRotator& Rotation)
{
	return FTransform(-Joint) * FTransform(Rotation, Joint);
}

// The swing of the leg at the hip and the bend at the knee, in degrees, at one point of the cycle.
FVector2D Swing(float Cycle, const FGait& Gait, float Reach)
{
	if (Cycle < Gait.Duty)
	{
		return FVector2D(Reach * (1.f - 2.f * Cycle / Gait.Duty), 0.f);
	}
	const float Up = (Cycle - Gait.Duty) / (1.f - Gait.Duty);
	return FVector2D(Reach * (-1.f + 2.f * FMath::SmoothStep(0.f, 1.f, Up)), Gait.Knee * FMath::Sin(Up * UE_PI));
}
}

ASkyDreamerAnimal::ASkyDreamerAnimal()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	static const TCHAR* Names[] = { TEXT("Body"), TEXT("Head"), TEXT("Tail"), TEXT("FrontLeftUpper"), TEXT("FrontLeftLower"), TEXT("FrontRightUpper"),
		TEXT("FrontRightLower"), TEXT("HindLeftUpper"), TEXT("HindLeftLower"), TEXT("HindRightUpper"), TEXT("HindRightLower") };
	for (const TCHAR* Name : Names)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(GetRootComponent());
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Parts.Add(Part);
	}
}

void ASkyDreamerAnimal::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	for (int32 i = 0; i < Parts.Num() && i < PartMeshes.Num(); ++i)
	{
		Parts[i]->SetStaticMesh(PartMeshes[i]);
	}
}

void ASkyDreamerAnimal::BeginPlay()
{
	Super::BeginPlay();
	for (int32 i = 0; i < Parts.Num() && i < PartMeshes.Num(); ++i)
	{
		Parts[i]->SetStaticMesh(PartMeshes[i]);
	}
	Origin = Home = Target = GetActorLocation();
	Yaw = GetActorRotation().Yaw;
	Seed = FMath::FRandRange(0.f, 100.f);
	// Most reindeer let you walk among them; only a few shy ones move off.
	bShy = FMath::FRand() < 0.3f;
	Phase = FMath::FRand();
	ModeLeft = FMath::FRandRange(1.f, 6.f);
	NextCall = FMath::FRandRange(10.f, 40.f);
	for (TActorIterator<ASkyDreamerInteractable> It(GetWorld()); It; ++It)
	{
		if (!It->IsA<ASkyDreamerSaddle>())
		{
			Busy.Add(It->GetActorLocation());
		}
	}
	// Calves are too small to carry anyone.
	if (Kind == ESkyDreamerAnimalKind::Reindeer && GetActorScale3D().X > 0.85f && Parts.Num())
	{
		FActorSpawnParameters Spawn;
		Spawn.Owner = this;
		Saddle = GetWorld()->SpawnActor<ASkyDreamerSaddle>(GetActorLocation(), GetActorRotation(), Spawn);
		Saddle->AttachToComponent(Parts[0], FAttachmentTransformRules::KeepRelativeTransform);
		Saddle->SetActorRelativeTransform(FTransform(FVector(12.f, 0.f, 69.f)));
	}
	Hearing = NewObject<USoundAttenuation>(this);
	Hearing->Attenuation.bAttenuate = true;
	Hearing->Attenuation.bSpatialize = true;
	Hearing->Attenuation.AttenuationShapeExtents = FVector(300.f, 0.f, 0.f);
	Hearing->Attenuation.FalloffDistance = Kind == ESkyDreamerAnimalKind::Husky ? 6000.f : 3500.f;
	// Some lie resting when the night starts.
	if (FMath::FRand() < 0.3f)
	{
		Mode = EMode::Rest;
		Lie = 1.f;
		ModeLeft = FMath::FRandRange(10.f, 50.f);
	}
#if !UE_BUILD_SHIPPING
	// Launch with -AnimalMode=Walk, Trot, Run, Graze, Dig or Rest to photograph every animal doing that on the spot, or -NoAnimals to measure without them.
	if (FParse::Param(FCommandLine::Get(), TEXT("NoAnimals")))
	{
		Destroy();
		return;
	}
	FString Forced;
	if (FParse::Value(FCommandLine::Get(), TEXT("-AnimalMode="), Forced))
	{
		const FBuild& Build = Kind == ESkyDreamerAnimalKind::Reindeer ? GReindeer : GHusky;
		bTreadmill = true;
		Lie = Forced == TEXT("Rest") ? 1.f : 0.f;
		Mode = Forced == TEXT("Rest") ? EMode::Rest : Forced == TEXT("Graze") ? EMode::Graze : Forced == TEXT("Dig") ? EMode::Dig : EMode::Walk;
		Speed = WantedSpeed = Forced == TEXT("Walk") ? Build.Walk : Forced == TEXT("Trot") ? Build.Trot : Forced == TEXT("Run") ? Build.Run : 0.f;
	}
#endif
	Move(0.f);
	Pose();
}

void ASkyDreamerAnimal::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	const FVector Seen = Player ? Player->GetActorLocation() : GetActorLocation();
	// Far away the animal rests unseen, and takes up its life again as the player comes near.
	const bool bFar = FVector::Dist2D(Seen, GetActorLocation()) > 45000.f;
	if (bFar != bHidden)
	{
		bHidden = bFar;
		SetActorHiddenInGame(bFar);
		SetActorTickInterval(bFar ? 0.5f : 0.f);
	}
	if (bFar)
	{
		return;
	}
	Time += DeltaSeconds;
	if (bTreadmill)
	{
		Phase += DeltaSeconds * Speed / (StrideAt(Kind == ESkyDreamerAnimalKind::Reindeer ? GReindeer : GHusky, Speed) * GetActorScale3D().X);
		HeadDown = Mode == EMode::Graze ? 1.f : Mode == EMode::Dig ? 0.55f : 0.f;
		Paw = Mode == EMode::Dig ? 1.f : 0.f;
		Pose();
		return;
	}
	if (bRidden)
	{
		const FBuild& Build = GReindeer;
		RideAge += DeltaSeconds;
		if (RideAge > 0.15f)
		{
			RideForward = RideTurn = 0.f;
		}
		Yaw += RideTurn * FMath::Lerp(70.f, 40.f, FMath::Clamp(Speed / Build.Run, 0.f, 1.f)) * DeltaSeconds;
		// S backs it up slowly, without turning round.
		const float Pace = RideForward > 0.f ? (bRideFast ? Build.Run * 0.85f : Build.Walk * 1.4f) : RideForward < 0.f ? -Build.Walk * 0.6f : 0.f;
		Go(Pace != 0.f ? EMode::Walk : EMode::Stand, GetActorLocation() + FRotator(0.f, Yaw, 0.f).Vector() * 1000.f, Pace, 1.f);
	}
	else
	{
		Behave(DeltaSeconds, Seen);
	}
	Move(DeltaSeconds);
	Pose();
}

void ASkyDreamerAnimal::Ride(float Forward, float Turn, bool bFast)
{
	RideForward = Forward;
	RideTurn = Turn;
	bRideFast = bFast;
	RideAge = 0.f;
}

void ASkyDreamerAnimal::Leap()
{
	if (Hop < 0.f && Lie < 0.05f)
	{
		Hop = 0.f;
	}
}

void ASkyDreamerAnimal::SetRidden(bool bNow)
{
	bRidden = bNow;
	RideForward = RideTurn = 0.f;
	Playmate = nullptr;
	if (!bNow)
	{
		Home = GetActorLocation();
		Go(EMode::Stand, GetActorLocation(), 0.f, FMath::FRandRange(3.f, 6.f));
	}
}

ASkyDreamerSaddle::ASkyDreamerSaddle()
{
	Prompt = NSLOCTEXT("SkyDreamer", "Ride", "Ride the reindeer");
	Range = 170.f;
}

void ASkyDreamerSaddle::Interact(ASkyDreamerCharacter* Player)
{
	Super::Interact(Player);
	Mount()->SetRidden(true);
}

ASkyDreamerAnimal* ASkyDreamerSaddle::Mount() const
{
	return Cast<ASkyDreamerAnimal>(GetOwner());
}

ASkyDreamerAnimal* ASkyDreamerAnimal::Partner() const
{
	TArray<ASkyDreamerAnimal*> Others;
	for (TActorIterator<ASkyDreamerAnimal> It(GetWorld()); It; ++It)
	{
		if (*It != this && It->Herd == Herd && It->Kind == Kind && It->Mode != EMode::Rest && !It->Playmate.IsValid())
		{
			Others.Add(*It);
		}
	}
	return Others.Num() ? Others[FMath::RandRange(0, Others.Num() - 1)] : nullptr;
}

bool ASkyDreamerAnimal::CanStand(const FVector& Spot, FVector* Ground) const
{
	TArray<FHitResult> Hits;
	GetWorld()->LineTraceMultiByChannel(Hits, FVector(Spot.X, Spot.Y, Spot.Z + 20000.f), FVector(Spot.X, Spot.Y, Spot.Z - 20000.f), ECC_Visibility);
	for (const FHitResult& Hit : Hits)
	{
		if (Hit.GetActor() && Hit.GetActor()->IsA<ALandscapeProxy>())
		{
			if (Ground)
			{
				*Ground = Hit.ImpactPoint;
			}
			// Dry, gentle ground, away from the cabin, the fire and the pier.
			if (Hit.ImpactPoint.Z < 60.f || Hit.ImpactNormal.Z < 0.9f || ASkyDreamerDoor::IsIndoors(GetWorld(), Hit.ImpactPoint))
			{
				return false;
			}
			// Ridden, it goes wherever the rider steers it, short of walking into something.
			if (bRidden)
			{
				FHitResult Block;
				FCollisionQueryParams Query(NAME_None, false, this);
				Query.AddIgnoredActor(UGameplayStatics::GetPlayerPawn(this, 0));
				Query.AddIgnoredActor(Saddle);
				const FVector Chest = GetActorLocation() + FVector(0.f, 0.f, 100.f);
				const FVector Ahead = Hit.ImpactPoint + (Hit.ImpactPoint - GetActorLocation()).GetSafeNormal2D() * 80.f + FVector(0.f, 0.f, 100.f);
				return !GetWorld()->SweepSingleByChannel(Block, Chest, Ahead, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(35.f), Query);
			}
			for (const FVector& Place : Busy)
			{
				if (FVector::Dist2D(Place, Hit.ImpactPoint) < 900.f)
				{
					return false;
				}
			}
			return true;
		}
	}
	return false;
}

bool ASkyDreamerAnimal::PickSpot(const FVector& Around, float Radius, FVector& Spot) const
{
	for (int32 Try = 0; Try < 12; ++Try)
	{
		const FVector2D Offset = FVector2D(FMath::VRand()).GetSafeNormal() * FMath::Sqrt(FMath::FRand()) * Radius;
		const FVector Candidate = Around + FVector(Offset, 0.f);
		if (CanStand(Candidate, &Spot))
		{
			return true;
		}
	}
	return false;
}

void ASkyDreamerAnimal::Go(EMode NewMode, const FVector& Spot, float NewSpeed, float Seconds)
{
	Mode = NewMode;
	Target = Spot;
	WantedSpeed = NewSpeed;
	ModeLeft = Seconds;
}

void ASkyDreamerAnimal::Startle(const FVector& Player)
{
	const FBuild& Build = Kind == ESkyDreamerAnimalKind::Reindeer ? GReindeer : GHusky;
	const FVector Away = (GetActorLocation() - Player).GetSafeNormal2D();
	const float Close = FVector::Dist2D(GetActorLocation(), Player);
	const float Pace = Close < Build.Fright ? Build.Run * FMath::FRandRange(0.8f, 1.f) : Build.Trot * FMath::FRandRange(0.9f, 1.1f);
	// Hemmed in, it stands its ground a while before trying again.
	Calm = 3.f;
	for (const float Angle : { 0.f, 35.f, -35.f, 70.f, -70.f, 105.f, -105.f, 140.f, -140.f })
	{
		FVector Spot;
		const FVector Ahead = GetActorLocation() + Away.RotateAngleAxis(Angle + FMath::FRandRange(-15.f, 15.f), FVector::UpVector) * FMath::FRandRange(1500.f, 2500.f);
		if (CanStand(Ahead, &Spot))
		{
			Playmate = nullptr;
			Go(EMode::Flee, Spot, Pace, 20.f);
			UE_LOG(LogSkyDreamer, Display, TEXT("%s moves off from the player, %.0f m away"), *GetName(), Close / 100.f);
			break;
		}
	}
}

void ASkyDreamerAnimal::Decide()
{
	const bool bReindeer = Kind == ESkyDreamerAnimalKind::Reindeer;
	const FBuild& Build = bReindeer ? GReindeer : GHusky;
	if (Playmate.IsValid())
	{
		Playmate->Playmate = nullptr;
		Playmate->Go(EMode::Stand, Playmate->GetActorLocation(), 0.f, FMath::FRandRange(3.f, 8.f));
		Playmate = nullptr;
	}
	// The herd keeps together: each one roams round the middle of the herd as much as round its home.
	FVector Middle = FVector::ZeroVector;
	int32 Count = 0;
	for (TActorIterator<ASkyDreamerAnimal> It(GetWorld()); It; ++It)
	{
		if (It->Herd == Herd && It->Kind == Kind)
		{
			Middle += It->GetActorLocation();
			++Count;
		}
	}
	const FVector Around = FMath::Lerp(Home, Middle / FMath::Max(1, Count), 0.6f);
	const float Roll = FMath::FRand();
	FVector Spot;
	if (bReindeer)
	{
		if (Roll < 0.15f && PickSpot(Origin, Build.Roam, Spot))
		{
			// The herd moves on together to fresh ground, each at its own pace, never far from where it lives.
			for (TActorIterator<ASkyDreamerAnimal> It(GetWorld()); It; ++It)
			{
				FVector Near;
				if (It->Herd == Herd && It->Kind == Kind && It->Mode != EMode::Flee && It->PickSpot(Spot, 800.f, Near))
				{
					It->Home = Spot;
					It->Go(EMode::Walk, Near, FMath::FRand() < 0.35f ? Build.Trot * FMath::FRandRange(0.6f, 0.8f) : Build.Walk * FMath::FRandRange(0.9f, 1.2f), 90.f);
				}
			}
		}
		else if (Roll < 0.22f)
		{
			Go(EMode::Stand, GetActorLocation(), 0.f, FMath::FRandRange(3.f, 7.f));
		}
		else if (Roll < 0.6f && PickSpot(Around, Build.Roam * 0.5f, Spot))
		{
			Go(EMode::Walk, Spot, Build.Walk * FMath::FRandRange(0.8f, 1.2f), 60.f);
		}
		else if (Roll < 0.8f)
		{
			Go(EMode::Graze, GetActorLocation(), 0.f, FMath::FRandRange(6.f, 15.f));
		}
		else if (Roll < 0.89f)
		{
			Go(EMode::Dig, GetActorLocation(), 0.f, FMath::FRandRange(4.f, 7.f));
		}
		else if (Roll < 0.93f)
		{
			Go(EMode::Rest, GetActorLocation(), 0.f, FMath::FRandRange(25.f, 60.f));
		}
		else if (PickSpot(Around, Build.Roam * 0.8f, Spot))
		{
			Go(EMode::Run, Spot, Build.Run * FMath::FRandRange(0.45f, 0.75f), 20.f);
		}
		else
		{
			Go(EMode::Stand, GetActorLocation(), 0.f, 3.f);
		}
		return;
	}
	if (Roll < 0.3f)
	{
		if (ASkyDreamerAnimal* Other = Partner())
		{
			// One runs off and the other gives chase; when it catches up they swap.
			if (PickSpot(Around, Build.Roam, Spot))
			{
				const float Seconds = FMath::FRandRange(8.f, 16.f);
				Go(EMode::Run, Spot, Build.Run * FMath::FRandRange(0.7f, 0.95f), Seconds);
				Other->Go(EMode::Chase, GetActorLocation(), Build.Run, Seconds);
				Playmate = Other;
				Other->Playmate = this;
				NextCall = FMath::Min(NextCall, FMath::FRandRange(0.5f, 3.f));
				return;
			}
		}
	}
	if (Roll < 0.45f)
	{
		Go(EMode::Stand, GetActorLocation(), 0.f, FMath::FRandRange(3.f, 8.f));
	}
	else if (Roll < 0.7f && PickSpot(Around, Build.Roam * 0.6f, Spot))
	{
		Go(Roll < 0.6f ? EMode::Walk : EMode::Run, Spot, Roll < 0.6f ? Build.Walk : Build.Trot, 40.f);
	}
	else if (Roll < 0.85f)
	{
		Go(EMode::Graze, GetActorLocation(), 0.f, FMath::FRandRange(3.f, 8.f));
	}
	else
	{
		Go(EMode::Rest, GetActorLocation(), 0.f, FMath::FRandRange(20.f, 60.f));
	}
}

void ASkyDreamerAnimal::Behave(float DeltaSeconds, const FVector& Player)
{
	const bool bReindeer = Kind == ESkyDreamerAnimalKind::Reindeer;
	const FBuild& Build = bReindeer ? GReindeer : GHusky;
	const float Close = FVector::Dist2D(Player, GetActorLocation());
	Calm -= DeltaSeconds;
	if (bReindeer && bShy && Close < Build.Wary && Mode != EMode::Flee && Calm <= 0.f)
	{
		Startle(Player);
	}
	else if (!bReindeer && Close < Build.Wary && Mode != EMode::Walk && Mode != EMode::Rest)
	{
		Playmate = nullptr;
		Go(EMode::Walk, GetActorLocation() + (GetActorLocation() - Player).GetSafeNormal2D() * 500.f, Build.Walk, 4.f);
	}
	if (Mode == EMode::Chase)
	{
		if (!Playmate.IsValid())
		{
			Go(EMode::Stand, GetActorLocation(), 0.f, 3.f);
		}
		else
		{
			Target = Playmate->GetActorLocation();
			if (FVector::Dist2D(Target, GetActorLocation()) < 130.f)
			{
				// Caught: now the other one gives chase.
				FVector Spot;
				ASkyDreamerAnimal* Other = Playmate.Get();
				if (PickSpot(Home, Build.Roam, Spot))
				{
					Go(EMode::Run, Spot, Build.Run * FMath::FRandRange(0.7f, 0.95f), ModeLeft);
					Other->Go(EMode::Chase, GetActorLocation(), Build.Run, ModeLeft);
				}
			}
		}
	}
	if (Mode == EMode::Run && Playmate.IsValid() && FVector::Dist2D(Target, GetActorLocation()) < 300.f)
	{
		FVector Spot;
		if (PickSpot(Home, Build.Roam, Spot))
		{
			Target = Spot;
		}
	}
	if (Mode == EMode::Graze)
	{
		// Now and then a slow step on to fresh snow.
		Shuffle -= DeltaSeconds;
		if (Shuffle < -1.5f)
		{
			Shuffle = FMath::FRandRange(2.f, 5.f);
		}
		WantedSpeed = Shuffle < 0.f ? 45.f : 0.f;
		Target = GetActorLocation() + GetActorForwardVector() * 200.f;
	}
	ModeLeft -= DeltaSeconds;
	const bool bMoving = Mode == EMode::Walk || Mode == EMode::Run || Mode == EMode::Flee;
	const bool bArrived = bMoving && FVector::Dist2D(Target, GetActorLocation()) < (WantedSpeed > Build.Trot ? 250.f : 100.f) && !Playmate.IsValid();
	if (bArrived && Mode == EMode::Flee)
	{
		// Out of reach: stop, and keep an eye on the player.
		Go(EMode::Stand, GetActorLocation(), 0.f, FMath::FRandRange(6.f, 12.f));
	}
	else if (ModeLeft <= 0.f || bArrived)
	{
		const bool bDug = Mode == EMode::Dig;
		Decide();
		if (bDug)
		{
			Go(EMode::Graze, GetActorLocation(), 0.f, FMath::FRandRange(8.f, 18.f));
		}
	}
	NextCall -= DeltaSeconds;
	if (NextCall <= 0.f)
	{
		NextCall = FMath::FRandRange(Mode == EMode::Run || Mode == EMode::Chase ? 4.f : 20.f, 60.f);
		if (Calls.Num() && Mode != EMode::Rest && Close < 15000.f)
		{
			UGameplayStatics::PlaySoundAtLocation(this, Calls[FMath::RandRange(0, Calls.Num() - 1)], GetActorLocation() + FVector(0, 0, 50),
				FMath::FRandRange(0.5f, 0.8f), FMath::FRandRange(0.92f, 1.08f), 0.f, Hearing);
		}
	}
}

void ASkyDreamerAnimal::Move(float DeltaSeconds)
{
	const bool bReindeer = Kind == ESkyDreamerAnimalKind::Reindeer;
	const FBuild& Build = bReindeer ? GReindeer : GHusky;
	const bool bMoving = Mode == EMode::Walk || Mode == EMode::Run || Mode == EMode::Flee || Mode == EMode::Chase || (Mode == EMode::Graze && WantedSpeed > 0.f);
	Lie = FMath::FInterpConstantTo(Lie, Mode == EMode::Rest ? 1.f : 0.f, DeltaSeconds, 0.45f);
	HeadDown = FMath::FInterpTo(HeadDown, Mode == EMode::Graze ? 1.f : Mode == EMode::Dig ? 0.55f : 0.f, DeltaSeconds, 2.f);
	Paw = FMath::FInterpTo(Paw, Mode == EMode::Dig ? 1.f : 0.f, DeltaSeconds, 3.f);

	FVector Location = GetActorLocation();
	Location.Z -= Lift;
	float Wanted = bMoving && Lie < 0.05f ? WantedSpeed : 0.f;
	if (bMoving)
	{
		const float Heading = (Target - Location).GetSafeNormal2D().Rotation().Yaw;
		const float Off = FMath::FindDeltaAngleDegrees(Yaw, Heading);
		const float Rate = FMath::Lerp(110.f, 260.f, FMath::Clamp(Speed / Build.Run, 0.f, 1.f));
		Yaw += FMath::Clamp(Off, -Rate * DeltaSeconds, Rate * DeltaSeconds);
		// Slow down to turn, as an animal does.
		Wanted *= FMath::Clamp(FMath::Cos(FMath::DegreesToRadians(Off)), 0.25f, 1.f);
	}
	Speed = FMath::FInterpConstantTo(Speed, Wanted, DeltaSeconds, Wanted > Speed ? 300.f + Wanted * 0.6f : 450.f);
	const FVector Forward = FRotator(0.f, Yaw, 0.f).Vector();
	FVector Next = Location + Forward * Speed * DeltaSeconds;
	FVector Ground;
	if (FMath::Abs(Speed) > 1.f && !CanStand(Next, &Ground))
	{
		Speed = 0.f;
		if (!bRidden)
		{
			Go(EMode::Stand, Location, 0.f, FMath::FRandRange(1.f, 3.f));
		}
		Next = Location;
	}
	if (FMath::Abs(Speed) > 1.f || DeltaSeconds == 0.f)
	{
		FVector Front, Back;
		const float Reach = Build.Reach * GetActorScale3D().X;
		CanStand(Next + Forward * Reach, &Front);
		CanStand(Next - Forward * Reach, &Back);
		CanStand(Next, &Ground);
		GroundPitch = FMath::RadiansToDegrees(FMath::Atan2(Front.Z - Back.Z, 2.f * Reach));
		Next.Z = Ground.Z;
	}
	if (Hop >= 0.f)
	{
		Hop += DeltaSeconds;
		if (Hop >= GLeapTime)
		{
			Hop = -1.f;
			if (Steps.Num())
			{
				UGameplayStatics::PlaySoundAtLocation(this, Steps[FMath::RandRange(0, Steps.Num() - 1)], Next, Build.Loud * 1.6f, 0.8f, 0.f, Hearing);
			}
		}
	}
	Lift = Hop >= 0.f ? 4.f * 75.f * GetActorScale3D().X * (Hop / GLeapTime) * (1.f - Hop / GLeapTime) : 0.f;
	Next.Z += Lift;
	SetActorLocationAndRotation(Next, FRotator(0.f, Yaw, 0.f));
	// Calves take shorter, quicker steps.
	Phase += DeltaSeconds * Speed / (StrideAt(Build, FMath::Abs(Speed)) * GetActorScale3D().X);
}

void ASkyDreamerAnimal::Pose()
{
	const bool bReindeer = Kind == ESkyDreamerAnimalKind::Reindeer;
	const FBuild& Build = bReindeer ? GReindeer : GHusky;
	const float Pace = FMath::Abs(Speed);
	const float Trot = Trotting(Build, Pace);
	const float Run = Running(Build, Pace);
	const float Moving = FMath::Clamp(Pace / (Build.Walk * 0.6f), 0.f, 1.f);
	const FGait* Gaits[] = { &GWalk, &GTrot, &GGallop };
	const float Weights[] = { (1.f - Trot) * (1.f - Run), Trot * (1.f - Run), Run };
	const float Stride = StrideAt(Build, Pace);
	const float Cycle = FMath::Frac(Phase);
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	const float Heard = Player ? FVector::Dist(Player->GetActorLocation(), GetActorLocation()) : 1e9f;

	float Bob = 0.f;
	for (int32 g = 0; g < 3; ++g)
	{
		Bob += Weights[g] * Gaits[g]->Bob * (g == 2 ? FMath::Sin(Cycle * UE_TWO_PI) : FMath::Cos(Cycle * UE_TWO_PI * 2.f));
	}
	const float Rock = Run * 5.f * FMath::Sin(Cycle * UE_TWO_PI + 1.f);
	const float Look = FMath::PerlinNoise1D(Time * 0.15f + Seed) * 40.f * (1.f - HeadDown) * (1.f - Moving * 0.7f);
	const FTransform Body = Turn(FVector(0.f, 0.f, Build.Leg), FRotator(GroundPitch * 0.8f + Rock - 6.f * HeadDown, 0.f, 0.f))
		* FTransform(FVector(0.f, 0.f, Bob * Moving - Lie * Build.Drop));
	const FTransform Head = Turn(Build.Neck, FRotator(-Build.Graze * HeadDown + 4.f * Moving * (1.f - Run) * FMath::Sin(Cycle * UE_TWO_PI * 2.f)
		+ FMath::PerlinNoise1D(Time * 0.4f + Seed * 2.f) * 6.f * HeadDown + 8.f * Lie, Look + 25.f * Lie * FMath::Sin(Seed), 0.f));
	const float Wag = bReindeer ? 12.f * FMath::PerlinNoise1D(Time * 0.8f + Seed) : (Mode == EMode::Rest ? 0.f : 22.f * FMath::Sin(Time * (Mode == EMode::Chase || Mode == EMode::Run ? 14.f : 7.f)));
	const FTransform Tail = Turn(Build.Tail, FRotator(0.f, Wag, 0.f));
	Parts[0]->SetRelativeTransform(Body);
	Parts[1]->SetRelativeTransform(Head * Body);
	Parts[2]->SetRelativeTransform(Tail * Body);

	for (int32 Leg = 0; Leg < 4; ++Leg)
	{
		const bool bFront = Leg < 2;
		UStaticMeshComponent* Upper = Parts[3 + Leg * 2];
		UStaticMeshComponent* Lower = Parts[4 + Leg * 2];
		// Which side the leg is on comes from its mesh, so it does not matter which way the import mirrored it.
		const float Side = Upper->GetStaticMesh() && Upper->GetStaticMesh()->GetBounds().Origin.Y < 0.f ? -1.f : 1.f;
		FVector Hip = bFront ? Build.FrontHip : Build.HindHip;
		FVector Knee = bFront ? Build.FrontKnee : Build.HindKnee;
		Hip.Y *= Side;
		Knee.Y *= Side;
		FVector2D Angles = FVector2D::ZeroVector;
		const int32 Main = Weights[2] > 0.5f ? 2 : Weights[1] > Weights[0] ? 1 : 0;
		const float Down = FMath::Frac(Cycle + Gaits[Main]->Offsets[Leg]);
		for (int32 g = 0; g < 3; ++g)
		{
			const float Reach = FMath::RadiansToDegrees(FMath::Atan(Stride * Gaits[g]->Duty * 0.5f / Build.Leg));
			Angles += Weights[g] * Swing(FMath::Frac(Cycle + Gaits[g]->Offsets[Leg]), *Gaits[g], Reach);
		}
		Angles *= Moving;
		// The step lands as the leg comes down at the front of its swing.
		if (Moving > 0.3f && Down < Phases[Leg] - 0.5f && bFront && Steps.Num() && Heard < 3500.f)
		{
			UGameplayStatics::PlaySoundAtLocation(this, Steps[FMath::RandRange(0, Steps.Num() - 1)], Lower->GetComponentLocation(),
				Build.Loud * FMath::Lerp(0.6f, 1.2f, Run), FMath::FRandRange(0.9f, 1.1f) * (bReindeer ? 0.85f : 1.25f), 0.f, Hearing);
		}
		Phases[Leg] = Down;
		if (bFront && Leg == 0)
		{
			// Pawing the snow to get at the lichen underneath.
			const float Scrape = FMath::Sin(Time * 6.f);
			Angles = FMath::Lerp(Angles, FVector2D(12.f + 22.f * Scrape, 45.f * (0.5f + 0.5f * FMath::Sin(Time * 6.f + 1.2f))), Paw);
		}
		// In the air the legs tuck up, front ones forward and hind ones back.
		if (Hop >= 0.f)
		{
			const float Tuck = FMath::Sin(UE_PI * FMath::Clamp(Hop / GLeapTime, 0.f, 1.f));
			Angles = FMath::Lerp(Angles, bFront ? FVector2D(35.f, 90.f) : FVector2D(-35.f, -70.f), Tuck);
		}
		// Lying down, the legs fold under the body; a husky stretches its front legs out ahead instead, paws on the snow.
		const FVector2D Folded = bFront ? (bReindeer ? FVector2D(-95.f, 165.f) : FVector2D(64.f, 0.f)) : (bReindeer ? FVector2D(80.f, -150.f) : FVector2D(100.f, -230.f));
		Angles = FMath::Lerp(Angles, Folded, FMath::SmoothStep(0.f, 1.f, Lie));
		const float Bend = bFront ? -Angles.Y : Angles.Y * 0.7f;
		const FTransform UpperPose = Turn(Hip, FRotator(Angles.X, 0.f, 0.f)) * Body;
		Upper->SetRelativeTransform(UpperPose);
		Lower->SetRelativeTransform(Turn(Knee, FRotator(Bend, 0.f, 0.f)) * UpperPose);
	}
}
