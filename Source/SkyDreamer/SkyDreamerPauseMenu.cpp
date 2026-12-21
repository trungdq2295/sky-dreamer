#include "SkyDreamerPauseMenu.h"
#include "SkyDreamerWeather.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "SkyDreamer"

void SSkyDreamerPauseMenu::Construct(const FArguments& Args)
{
	OnResume = Args._OnResume;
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
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(8)
			[
				MakeWeatherRow(Args._Weather)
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

TSharedRef<SWidget> SSkyDreamerPauseMenu::MakeWeatherRow(TWeakObjectPtr<USkyDreamerWeather> Weather)
{
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	for (const TPair<ESkyDreamerWeather, FText>& Option : {
		TPair<ESkyDreamerWeather, FText>(ESkyDreamerWeather::Auto, LOCTEXT("Auto", "Auto")),
		TPair<ESkyDreamerWeather, FText>(ESkyDreamerWeather::Clear, LOCTEXT("Clear", "Clear")),
		TPair<ESkyDreamerWeather, FText>(ESkyDreamerWeather::LightSnow, LOCTEXT("LightSnow", "Light snow")),
		TPair<ESkyDreamerWeather, FText>(ESkyDreamerWeather::HeavySnow, LOCTEXT("HeavySnow", "Heavy snow")) })
	{
		const ESkyDreamerWeather Kind = Option.Key;
		Row->AddSlot().AutoWidth()
		[
			MakeButton(Option.Value,
				FSimpleDelegate::CreateLambda([Weather, Kind]() { if (Weather.IsValid()) { Weather->Choose(Kind); } }),
				[Weather, Kind]() { return Weather.IsValid() && Weather->GetChoice() == Kind; })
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
