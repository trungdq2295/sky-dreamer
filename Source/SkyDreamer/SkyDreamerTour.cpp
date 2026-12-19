#include "SkyDreamer.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

#if !UE_BUILD_SHIPPING

// Launch with -Tour=<name> to photograph the game from several places into Screenshots/<name>, then quit.
// The packaged app can break in ways the editor does not.
static const struct FTourStop { const TCHAR* Name; FVector Location; FRotator View; } GTourStops[] = {
	{ TEXT("0_start"), FVector::ZeroVector, FRotator::ZeroRotator },
	{ TEXT("1_cabin_north"), FVector(-38500, 400, 480), FRotator(8, 0, 0) },
	{ TEXT("2_cabin_east"), FVector(-38500, 400, 480), FRotator(20, 90, 0) },
	{ TEXT("3_cabin_south"), FVector(-38500, 400, 480), FRotator(25, 200, 0) },
	{ TEXT("4_cabin_west"), FVector(-38500, 400, 480), FRotator(20, 270, 0) },
	{ TEXT("5_pier_north"), FVector(-24600, 0, 220), FRotator(6, 0, 0) },
	{ TEXT("6_pier_up"), FVector(-24600, 0, 220), FRotator(60, 0, 0) },
	{ TEXT("7_pier_back"), FVector(-24600, 0, 220), FRotator(4, 180, 0) },
};

static bool TickTour(float)
{
	static int32 Step = 0;
	static double Next = 0;
	static FString Folder;

	if (Folder.IsEmpty() && !FParse::Value(FCommandLine::Get(), TEXT("-Tour="), Folder))
	{
		return false;
	}
	UWorld* World = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetWorld() : nullptr;
	APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
	if (!Player || !Player->GetPawn())
	{
		return true;
	}
	const double Now = FPlatformTime::Seconds();
	if (Next == 0)
	{
		Next = Now + 10;
	}
	if (Now < Next)
	{
		return true;
	}

	const int32 Stop = Step / 2;
	if (Stop >= UE_ARRAY_COUNT(GTourStops))
	{
		UE_LOG(LogSkyDreamer, Display, TEXT("Tour finished"));
		FPlatformMisc::RequestExit(false);
		return false;
	}
	if (Step % 2 == 0)
	{
		if (Stop > 0)
		{
			Player->GetPawn()->TeleportTo(GTourStops[Stop].Location, FRotator::ZeroRotator);
			Player->SetControlRotation(GTourStops[Stop].View);
		}
		Next = Now + 4;
	}
	else
	{
		UE_LOG(LogSkyDreamer, Display, TEXT("Tour %s view %s"), GTourStops[Stop].Name, *Player->GetControlRotation().ToString());
		FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ScreenShotDir(), Folder, FString(GTourStops[Stop].Name) + TEXT(".png")), false, false);
		Next = Now + 1.5;
	}
	++Step;
	return true;
}

static FDelayedAutoRegisterHelper GStartTour(EDelayedRegisterRunPhase::EndOfEngineInit, []()
{
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&TickTour));
});

#endif
