#include "SkyDreamerPauseMenu.h"
#include "SkyDreamerSky.h"
#include "SkyDreamerWeather.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "SkyDreamer"

void SSkyDreamerPauseMenu::Construct(const FArguments& Args)
{
	OnResume = Args._OnResume;
	const auto WeatherOption = [Weather = Args._Weather](const FText& Label, ESkyDreamerWeather Kind)
	{
		return FOption{ Label, [Weather, Kind]() { if (Weather.IsValid()) { Weather->Choose(Kind); } },
			[Weather, Kind]() { return Weather.IsValid() && Weather->GetChoice() == Kind; } };
	};
	const auto ClockOption = [Sky = Args._Sky](const FText& Label, ESkyDreamerClock Speed)
	{
		return FOption{ Label, [Sky, Speed]() { if (Sky.IsValid()) { Sky->SetClock(Speed); } },
			[Sky, Speed]() { return Sky.IsValid() && Sky->GetClock() == Speed; } };
	};
	const auto NightOption = [Sky = Args._Sky](const FText& Label, bool bOnly)
	{
		return FOption{ Label, [Sky, bOnly]() { if (Sky.IsValid()) { Sky->SetNightOnly(bOnly); } },
			[Sky, bOnly]() { return Sky.IsValid() && Sky->IsNightOnly() == bOnly; } };
	};
	const auto ReindeerOption = [Sky = Args._Sky](const FText& Label, bool bShow)
	{
		return FOption{ Label, [Sky, bShow]() { if (Sky.IsValid()) { Sky->AllowReindeer(bShow); } },
			[Sky, bShow]() { return Sky.IsValid() && Sky->IsReindeerAllowed() == bShow; } };
	};
	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
		.BorderBackgroundColor(FLinearColor(0.f, 0.003f, 0.012f, 0.6f))
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 48)
			[
				SNew(STextBlock)
				.Text(LOCTEXT("Title", "Sky Dreamer"))
				.Font(FCoreStyle::GetDefaultFontStyle("Light", 44))
				.ColorAndOpacity(FLinearColor(0.85f, 0.92f, 1.f))
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(8)
			[
				MakeButton(LOCTEXT("Resume", "Continue"), Args._OnResume)
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(8, 24, 8, 0)
			[
				MakeRow(LOCTEXT("Weather", "Weather"), {
					WeatherOption(LOCTEXT("Auto", "Auto"), ESkyDreamerWeather::Auto),
					WeatherOption(LOCTEXT("Clear", "Clear"), ESkyDreamerWeather::Clear),
					WeatherOption(LOCTEXT("LightSnow", "Light snow"), ESkyDreamerWeather::LightSnow),
					WeatherOption(LOCTEXT("HeavySnow", "Heavy snow"), ESkyDreamerWeather::HeavySnow) })
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(8, 0)
			[
				MakeRow(LOCTEXT("Clock", "Time"), {
					ClockOption(LOCTEXT("Real", "Real"), ESkyDreamerClock::Real),
					ClockOption(LOCTEXT("Slow", "Slow"), ESkyDreamerClock::Slow),
					ClockOption(LOCTEXT("Fast", "Fast"), ESkyDreamerClock::Fast) })
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(8, 0)
			[
				MakeRow(LOCTEXT("Sky", "Sky"), {
					NightOption(LOCTEXT("DayAndNight", "Day and night"), false),
					NightOption(LOCTEXT("NightOnly", "Night only"), true) })
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(8, 0, 8, 24)
			[
				MakeRow(LOCTEXT("Reindeer", "Star reindeer"), {
					ReindeerOption(LOCTEXT("On", "On"), true),
					ReindeerOption(LOCTEXT("Off", "Off"), false) })
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(8)
			[
				MakeButton(LOCTEXT("Quit", "Quit"), Args._OnQuit)
			]
		]
	];
}

TSharedRef<SWidget> SSkyDreamerPauseMenu::MakeButton(const FText& Label, FSimpleDelegate Action, TFunction<bool()> IsChosen)
{
	TSharedRef<SButton> Button = SNew(SButton)
		.ButtonStyle(FCoreStyle::Get(), "NoBorder")
		.ContentPadding(FMargin(32, 10))
		.OnClicked_Lambda([Action]() { Action.ExecuteIfBound(); return FReply::Handled(); });
	const TWeakPtr<SButton> WeakButton = Button;
	Button->SetContent(
		SNew(STextBlock)
		.Text(Label)
		.Font(FCoreStyle::GetDefaultFontStyle("Regular", 20))
		.ColorAndOpacity_Lambda([WeakButton, IsChosen]()
		{
			const TSharedPtr<SButton> Pinned = WeakButton.Pin();
			return FSlateColor((Pinned && Pinned->IsHovered()) || (IsChosen && IsChosen()) ? FLinearColor(0.35f, 1.f, 0.65f) : FLinearColor(0.6f, 0.68f, 0.78f));
		}));
	return Button;
}

TSharedRef<SWidget> SSkyDreamerPauseMenu::MakeRow(const FText& Label, const TArray<FOption>& Options)
{
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(170)
			[
				SNew(STextBlock)
				.Text(Label)
				.Font(FCoreStyle::GetDefaultFontStyle("Light", 16))
				.ColorAndOpacity(FLinearColor(0.35f, 0.42f, 0.52f))
			]
		];
	for (const FOption& Option : Options)
	{
		Row->AddSlot().AutoWidth()
		[
			MakeButton(Option.Label, FSimpleDelegate::CreateLambda([Choose = Option.Choose]() { Choose(); }), Option.IsChosen)
		];
	}
	return Row;
}

FReply SSkyDreamerPauseMenu::OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.GetKey() == EKeys::Escape)
	{
		OnResume.ExecuteIfBound();
		return FReply::Handled();
	}
	return SCompoundWidget::OnKeyDown(Geometry, Event);
}

#undef LOCTEXT_NAMESPACE
