#include "SkyDreamer.h"
#include "SkyDreamerAnimal.h"
#include "SkyDreamerCamp.h"
#include "EngineUtils.h"
#include "AudioMixerBlueprintLibrary.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerInput.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

#if !UE_BUILD_SHIPPING

// Launch with -Tour=<name> to photograph the game from several places and record its sound while walking
// into Screenshots/<name>, then quit.
// Add -Only=<text> to visit just the stops with that text in their name.
// A stop named ride gets on the reindeer nearest to it, its view turned with the reindeer. A moving stop holds the key HeldKey
// gives, and Shift too when named run; one named jump leaps for the photo, and one named 3rd looks from behind. One named raise is taken early, while the axe is up.
// The packaged app can break in ways the editor does not.
static const struct FTourStop { const TCHAR* Name; FVector Location; FRotator View; bool bSit = false; int32 Scroll = 0; bool bPaddle = false; } GTourStops[] = {
	{ TEXT("0_start"), FVector::ZeroVector, FRotator::ZeroRotator },
	{ TEXT("1_cabin_north"), FVector(-38500, 400, 480), FRotator(8, 0, 0) },
	{ TEXT("2_cabin_east"), FVector(-38500, 400, 480), FRotator(20, 90, 0) },
	{ TEXT("3_cabin_south"), FVector(-38500, 400, 480), FRotator(25, 200, 0) },
	{ TEXT("4_cabin_west"), FVector(-38500, 400, 480), FRotator(20, 270, 0) },
	{ TEXT("5_pier_north"), FVector(-24600, 0, 220), FRotator(6, 0, 0) },
	{ TEXT("6_pier_up"), FVector(-24600, 0, 220), FRotator(60, 0, 0) },
	{ TEXT("6_big_dipper"), FVector(-24600, 0, 220), FRotator(36, 26, 0) },
	{ TEXT("6_reindeer"), FVector(-24600, 0, 220), FRotator(66, 180, 0) },
	{ TEXT("6_reindeer_10s"), FVector(-24600, 0, 220), FRotator(66, 180, 0) },
	{ TEXT("6_reindeer_15s"), FVector(-24600, 0, 220), FRotator(66, 180, 0) },
	{ TEXT("7_pier_back"), FVector(-24600, 0, 220), FRotator(4, 180, 0) },
	{ TEXT("7_tree"), FVector(-45366, 2660, 655), FRotator(12, 0, 0) },
	{ TEXT("7_forest"), FVector(-52000, 3000, 700), FRotator(16, 20, 0) },
	{ TEXT("9_camp"), FVector(-37600, 200, 520), FRotator(-3, 142, 0) },
	{ TEXT("9_log"), FVector(-38650, 1000, 520), FRotator(6, 0, 0), true },
	{ TEXT("9_log_front"), FVector(-38650, 1000, 520), FRotator(-8, 165, 0), true },
	{ TEXT("9_log_side"), FVector(-38650, 1000, 520), FRotator(-6, 80, 0), true },
	{ TEXT("9_log_up"), FVector(-38650, 1000, 520), FRotator(32, 10, 0), true },
	{ TEXT("9_hint"), FVector(-38550, 850, 520), FRotator(-14, 120, 0) },
	{ TEXT("9_hint_away"), FVector(-37600, 200, 520), FRotator(-3, 142, 0) },
	{ TEXT("9_far"), FVector(-38650, 1000, 520), FRotator(-8, 165, 0), true, -6 },
	{ TEXT("9_near"), FVector(-38650, 1000, 520), FRotator(-8, 165, 0), true, 5 },
	{ TEXT("9_far_up"), FVector(-38650, 1000, 520), FRotator(30, 10, 0), true, -6 },
	{ TEXT("12_cabin_outside"), FVector(-39900, 500, 520), FRotator(-4, 48, 0) },
	{ TEXT("12_cabin_north"), FVector(-38600, 1200, 520), FRotator(-3, 180, 0) },
	{ TEXT("12_cabin_door"), FVector(-39500, 830, 530), FRotator(-5, 90, 0), true },
	{ TEXT("12_cabin_desk"), FVector(-39350, 1080, 535), FRotator(-12, 100, 0) },
	{ TEXT("12_cabin_screen"), FVector(-39420, 1230, 535), FRotator(-22, 98, 0) },
	{ TEXT("12_cabin_pc"), FVector(-39540, 1270, 535), FRotator(-8, 90, 0), true, 4 },
	{ TEXT("12_cabin_pc_close"), FVector(-39540, 1270, 535), FRotator(-14, 62, 0), true, 6 },
	{ TEXT("12_cabin_stove"), FVector(-39300, 1150, 535), FRotator(-10, 151, 0) },
	{ TEXT("12_cabin_window"), FVector(-39290, 1300, 530), FRotator(5, 0, 0), true },
	{ TEXT("12_cabin_window_back"), FVector(-39290, 1300, 530), FRotator(-15, 200, 0), true },
	{ TEXT("12_cabin_window_side"), FVector(-39290, 1300, 530), FRotator(-20, 105, 0), true },
	{ TEXT("13_summit_trail"), FVector(-65243, 82224, 62560), FRotator(-10, 200, 0) },
	{ TEXT("13_summit_high"), FVector(-62973, 100522, 93224), FRotator(10, 0, 0) },
	{ TEXT("13_summit"), FVector(-64180, 100560, 94492), FRotator(-10, 0, 0), true },
	{ TEXT("13_summit_back"), FVector(-64180, 100560, 94492), FRotator(-20, 180, 0), true },
	{ TEXT("14_smoke"), FVector(-41000, -300, 520), FRotator(14, 53, 0) },
	{ TEXT("14_smoke_near"), FVector(-40500, 300, 520), FRotator(22, 55, 0) },
	{ TEXT("18_walk_3rd"), FVector(-38000, -1500, 480), FRotator(-10, 200, 0), false, 0, true },
	{ TEXT("18_walk_3rd_strafe"), FVector(-38000, -1500, 480), FRotator(-8, 200, 0), false, 0, true },
	{ TEXT("18_run_3rd_strafe"), FVector(-38000, -1500, 480), FRotator(-8, 200, 0), false, 0, true },
	{ TEXT("18_stand_3rd"), FVector(-38000, -1500, 480), FRotator(-10, 200, 0) },
	{ TEXT("18_stand_3rd_side"), FVector(-38000, -1500, 480), FRotator(-5, 110, 0) },
	{ TEXT("18_stand_3rd_front"), FVector(-38000, -1500, 480), FRotator(-5, 160, 0) },
	{ TEXT("19_cold"), FVector(-38250, 1000, 520), FRotator(-20, 180, 0) },
	{ TEXT("19_chop_raise"), FVector(-38640, 420, 520), FRotator(-25, 160, 0), true },
	{ TEXT("19_carry"), FVector(-38250, 1000, 520), FRotator(-80, 0, 0) },
	{ TEXT("19_fire_light"), FVector(-38250, 1000, 520), FRotator(-20, 180, 0), true },
	{ TEXT("19_chop_3rd_split"), FVector(-38640, 420, 520), FRotator(-12, 70, 0), true },
	{ TEXT("19_carry_3rd"), FVector(-38250, 760, 520), FRotator(-15, 135, 0) },
	{ TEXT("19_fire_stand_lit"), FVector(-38150, 1000, 520), FRotator(-15, 180, 0) },
	{ TEXT("20_fell_3rd_raise"), FVector(-43300, 2990, 580), FRotator(-15, 180, 0), true },
	{ TEXT("20_fall_late"), FVector(-43400, 3800, 600), FRotator(5, 262, 0) },
	{ TEXT("20_fallen"), FVector(-42900, 3500, 600), FRotator(-15, 220, 0) },
	{ TEXT("20_cut_3rd_raise"), FVector(-43460, 2800, 580), FRotator(-15, 45, 0), true },
	{ TEXT("20_carry_log_3rd"), FVector(-43460, 2800, 580), FRotator(-15, 0, 0) },
	{ TEXT("20_stack"), FVector(-38880, 150, 560), FRotator(-35, 80, 0), true },
	{ TEXT("20_pile"), FVector(-38700, 520, 560), FRotator(-25, 230, 0) },
	{ TEXT("21_ice"), FVector(-31800, -9000, 300), FRotator(-12, 0, 0) },
	{ TEXT("21_drill_3rd"), FVector(-28650, -9000, 110), FRotator(-15, 20, 0), true },
	{ TEXT("21_bite_hint_late"), FVector(-28500, -9000, 96), FRotator(-15, 0, 0) },
	{ TEXT("21_hold_keep_hint"), FVector(-28500, -9000, 96), FRotator(-10, 30, 0), true },
	{ TEXT("21_bucket"), FVector(-28500, -9000, 96), FRotator(-40, 60, 0) },
	{ TEXT("21_release"), FVector(-28500, -9000, 96), FRotator(-10, -30, 0), true },
	{ TEXT("21_sky"), FVector(-28500, -9000, 96), FRotator(45, 0, 0) },
	{ TEXT("17_ride_on"), FVector(-34800, 200, 600), FRotator(-12, 0, 0), true },
	{ TEXT("17_ride_walk"), FVector(-34800, 200, 600), FRotator(-10, 35, 0), true, 0, true },
	{ TEXT("17_ride_back"), FVector(-34800, 200, 600), FRotator(-8, 60, 0), true, 0, true },
	{ TEXT("17_ride_jump"), FVector(-34800, 200, 600), FRotator(-6, 90, 0), true, 0, true },
	{ TEXT("17_ride_side"), FVector(-34800, 200, 600), FRotator(-6, 90, 0), true },
	{ TEXT("16_valley"), FVector(-75600, 60000, 49000), FRotator(-22, -100, 0) },
	{ TEXT("16_valley_end"), FVector(-60000, -5000, 1200), FRotator(2, 180, 0) },
	{ TEXT("15_from_cabin"), FVector(-38500, 400, 520), FRotator(-4, 205, 0) },
	{ TEXT("15_reindeer"), FVector(-44500, -1200, 700), FRotator(-8, -90, 0) },
	{ TEXT("15_reindeer_side"), FVector(-42000, -3500, 700), FRotator(-8, 180, 0) },
	{ TEXT("15_reindeer_close"), FVector(-43699, -2977, 700), FRotator(-12, -90, 0) },
	{ TEXT("15_husky_close"), FVector(-37500, -2000, 600), FRotator(-15, -60, 0) },
	{ TEXT("15_huskies"), FVector(-38500, 400, 520), FRotator(-6, -20, 0) },
	{ TEXT("11_hint_kayak_a"), FVector(-24150, 120, 220), FRotator(-30, 160, 0) },
	{ TEXT("11_hint_kayak_b"), FVector(-24250, 100, 220), FRotator(-30, 120, 0) },
	{ TEXT("11_kayak"), FVector(-24300, 150, 230), FRotator(-6, 20, 0), true },
	{ TEXT("11_kayak_out"), FVector(-24300, 150, 230), FRotator(-10, 160, 0), true, -2, true },
	{ TEXT("10_trail_start"), FVector(-42000, 3000, 600), FRotator(8, 80, 0) },
	{ TEXT("10_trail_third"), FVector(-72219, 42769, 19933), FRotator(-12, -60, 0) },
	{ TEXT("10_trail_high"), FVector(-43567, 59208, 34994), FRotator(-16, -84, 0) },
	{ TEXT("10_lookout"), FVector(-75203, 63555, 47308), FRotator(-6, -34, 0) },
	{ TEXT("10_lookout_sit"), FVector(-75203, 63555, 47308), FRotator(-4, -34, 0), true },
	{ TEXT("10_lookout_sky"), FVector(-75203, 63555, 47308), FRotator(28, -20, 0), true },
	{ TEXT("9_chair"), FVector(-38600, 1300, 520), FRotator(-4, 250, 0), true },
	{ TEXT("9_pier"), FVector(-24120, 0, 220), FRotator(14, 0, 0), true },
};

static const struct FTourWalk { const TCHAR* Name; FVector Location; bool bRun; float Yaw = 0; } GTourWalks[] = {
	{ TEXT("walk_snow"), FVector(-38500, 400, 480), false },
	{ TEXT("walk_pier"), FVector(-30500, 0, 220), false },
	{ TEXT("run_pier"), FVector(-31500, 0, 220), true },
	{ TEXT("into_tree"), FVector(-45366, 2660, 655), false },
	{ TEXT("into_sea"), FVector(-30800, 3000, 150), true },
	{ TEXT("out_of_sea"), FVector(-28700, 3000, -50), true, 180 },
	{ TEXT("off_pier"), FVector(-24800, 0, 220), true },
};

// The key a moving stop holds down: S for one named back, D for one named strafe, W otherwise.
static FKey HeldKey(const TCHAR* Name)
{
	const FString Stop(Name);
	return Stop.Contains(TEXT("back")) ? EKeys::S : Stop.Contains(TEXT("strafe")) ? EKeys::D : EKeys::W;
}

static bool TickTour(float)
{
	static int32 Step = 0;
	static double Next = 0;
	static FString Folder;
	static bool bStandUp = false;
	static float RideYaw = 0.f;
	static bool bBehind = false;
	static double Jump = 0;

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
	const int32 Walk = Step / 2 - int32(UE_ARRAY_COUNT(GTourStops)) - 1;
	const double Now = FPlatformTime::Seconds();
	if (Next == 0)
	{
		Next = Now + 10;
		// The fire burns for the photos, unless they are of making it.
		FString Only;
		if (!FParse::Value(FCommandLine::Get(), TEXT("-Only="), Only) || !Only.Contains(TEXT("19_")) && !Only.Contains(TEXT("20_")))
		{
			for (TActorIterator<ASkyDreamerFireRing> It(World); It; ++It)
			{
				It->Kindle(1500.f);
			}
		}
	}
	if (Jump > 0 && Now > Jump)
	{
		Jump = 0;
		Player->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::SpaceBar, IE_Pressed, 1.f));
		Player->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::SpaceBar, IE_Released, 0.f));
	}
	const auto Behind = [&](const TCHAR* Name)
	{
		const bool bWanted = FString(Name).Contains(TEXT("3rd"));
		if (bWanted != bBehind)
		{
			bBehind = bWanted;
			Player->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::V, IE_Pressed, 1.f));
			Player->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::V, IE_Released, 0.f));
		}
	};
	if (Now < Next)
	{
		// Sitting down turns the view to the seat's own.
		if (Step % 2 == 1 && Step / 2 < int32(UE_ARRAY_COUNT(GTourStops)) && GTourStops[Step / 2].bSit && Now > Next - 3)
		{
			Player->SetControlRotation(GTourStops[Step / 2].View + FRotator(0.f, RideYaw, 0.f));
		}
		if (bStandUp && Now > Next - 0.7)
		{
			bStandUp = false;
			// One named keep keeps the fish with F instead.
			const FKey Key = FString(GTourStops[Step / 2 - 1].Name).Contains(TEXT("keep")) ? EKeys::F : EKeys::E;
			Player->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.f));
			Player->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Released, 0.f));
		}
		return true;
	}

	const int32 Stop = Step / 2;
	static FString Only;
	FParse::Value(FCommandLine::Get(), TEXT("-Only="), Only);
	if (Walk < -1 && !FString(GTourStops[Stop].Name).Contains(Only))
	{
		Step += 2;
		return true;
	}
	if (Walk >= -1 && !Only.IsEmpty())
	{
		UE_LOG(LogSkyDreamer, Display, TEXT("Tour finished"));
		FPlatformMisc::RequestExit(false);
		return false;
	}
	if (Walk >= int32(UE_ARRAY_COUNT(GTourWalks)))
	{
		UE_LOG(LogSkyDreamer, Display, TEXT("Tour finished"));
		FPlatformMisc::RequestExit(false);
		return false;
	}
	if (Walk >= -1)
	{
		const FString Output = FPaths::Combine(FPaths::ScreenShotDir(), Folder);
		const bool bBegin = Step % 2 == 0;
		if (Walk == -1)
		{
			if (bBegin)
			{
				Player->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::Escape, IE_Pressed, 1.f));
			}
			else
			{
				FScreenshotRequest::RequestScreenshot(FPaths::Combine(Output, TEXT("8_pause.png")), true, false);
				UE_LOG(LogSkyDreamer, Display, TEXT("Tour paused=%d"), World->IsPaused());
			}
			Next = Now + 2;
		}
		else if (bBegin)
		{
			if (Walk == 0)
			{
				FSlateApplication::Get().ProcessKeyDownEvent(FKeyEvent(EKeys::Escape, FModifierKeysState(), 0, false, 0, 0));
				UE_LOG(LogSkyDreamer, Display, TEXT("Tour paused=%d"), World->IsPaused());
			}
			Player->GetPawn()->TeleportTo(GTourWalks[Walk].Location, FRotator::ZeroRotator);
			Behind(GTourWalks[Walk].Name);
			Player->SetControlRotation(FRotator(0, GTourWalks[Walk].Yaw, 0));
			if (GTourWalks[Walk].bRun)
			{
				Player->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::LeftShift, IE_Pressed, 1.f));
			}
			Player->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::W, IE_Pressed, 1.f));
			UAudioMixerBlueprintLibrary::StartRecordingOutput(World, 10.f);
			Next = Now + 10;
		}
		else
		{
			UAudioMixerBlueprintLibrary::StopRecordingOutput(World, EAudioRecordingExportType::WavFile, GTourWalks[Walk].Name, Folder);
			UE_LOG(LogSkyDreamer, Display, TEXT("Tour %s speed %.0f reached %s"), GTourWalks[Walk].Name, Player->GetPawn()->GetVelocity().Size2D(), *Player->GetPawn()->GetActorLocation().ToString());
			FScreenshotRequest::RequestScreenshot(FPaths::Combine(Output, FString(GTourWalks[Walk].Name) + TEXT(".png")), false, false);
			Player->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::W, IE_Released, 0.f));
			Player->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::LeftShift, IE_Released, 0.f));
			Next = Now + 2;
		}
		++Step;
		return true;
	}
	if (Step % 2 == 0)
	{
		if (Stop > 0)
		{
			// A seated walker teleported would fall, so one already in place stays.
			if (FVector::Dist(Player->GetPawn()->GetActorLocation(), GTourStops[Stop].Location) > 50.f)
			{
				Player->GetPawn()->TeleportTo(GTourStops[Stop].Location, FRotator::ZeroRotator);
			}
			Behind(GTourStops[Stop].Name);
			RideYaw = 0.f;
			if (FString(GTourStops[Stop].Name).Contains(TEXT("ride")))
			{
				ASkyDreamerSaddle* Nearest = nullptr;
				for (TActorIterator<ASkyDreamerSaddle> It(World); It; ++It)
				{
					if (!Nearest || FVector::Dist2D(It->GetActorLocation(), GTourStops[Stop].Location) < FVector::Dist2D(Nearest->GetActorLocation(), GTourStops[Stop].Location))
					{
						Nearest = *It;
					}
				}
				if (Nearest)
				{
					RideYaw = Nearest->GetActorRotation().Yaw;
					Player->GetPawn()->TeleportTo(Nearest->GetActorLocation() + Nearest->GetActorRightVector() * 90.f + FVector(0.f, 0.f, 40.f), FRotator::ZeroRotator);
				}
			}
			if (GTourStops[Stop].bSit)
			{
				Player->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::E, IE_Pressed, 1.f));
				Player->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::E, IE_Released, 0.f));
				for (int32 i = 0; i < FMath::Abs(GTourStops[Stop].Scroll); ++i)
				{
					const FKey Wheel = GTourStops[Stop].Scroll > 0 ? EKeys::MouseScrollUp : EKeys::MouseScrollDown;
					Player->InputKey(FInputKeyEventArgs::CreateSimulated(Wheel, IE_Pressed, 1.f));
					Player->InputKey(FInputKeyEventArgs::CreateSimulated(Wheel, IE_Released, 0.f));
				}
			}
			Player->SetControlRotation(GTourStops[Stop].View);
			if (GTourStops[Stop].bPaddle)
			{
				Player->InputKey(FInputKeyEventArgs::CreateSimulated(HeldKey(GTourStops[Stop].Name), IE_Pressed, 1.f));
				if (FString(GTourStops[Stop].Name).Contains(TEXT("run")))
				{
					Player->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::LeftShift, IE_Pressed, 1.f));
				}
			}
		}
		// Standing a while, the walker looks up to the sky.
		Next = Now + (FString(GTourStops[Stop].Name).Contains(TEXT("stand")) ? 12 : FString(GTourStops[Stop].Name).Contains(TEXT("late")) ? 6 : FString(GTourStops[Stop].Name).Contains(TEXT("raise")) ? 2.9 : 4);
		if (FString(GTourStops[Stop].Name).Contains(TEXT("jump")))
		{
			// Leaps just before the photo, to catch it in the air.
			Jump = Now + 3.75;
		}
	}
	else
	{
		UE_LOG(LogSkyDreamer, Display, TEXT("Tour %s view %s at %s camera %s"), GTourStops[Stop].Name, *Player->GetControlRotation().ToString(), *Player->GetPawn()->GetActorLocation().ToString(), *Player->PlayerCameraManager->GetCameraLocation().ToString());
		FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ScreenShotDir(), Folder, FString(GTourStops[Stop].Name) + TEXT(".png")), FString(GTourStops[Stop].Name).Contains(TEXT("hint")), false);
		bStandUp = GTourStops[Stop].bSit;
		if (GTourStops[Stop].bPaddle)
		{
			Player->InputKey(FInputKeyEventArgs::CreateSimulated(HeldKey(GTourStops[Stop].Name), IE_Released, 0.f));
			Player->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::LeftShift, IE_Released, 0.f));
		}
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
