#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class USkyDreamerWeather;

class SSkyDreamerPauseMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SSkyDreamerPauseMenu) {}
		SLATE_ARGUMENT(TWeakObjectPtr<USkyDreamerWeather>, Weather)
		SLATE_EVENT(FSimpleDelegate, OnResume)
		SLATE_EVENT(FSimpleDelegate, OnQuit)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	TSharedRef<SWidget> MakeButton(const FText& Label, FSimpleDelegate Action, TFunction<bool()> IsChosen = nullptr);
	TSharedRef<SWidget> MakeWeatherRow(TWeakObjectPtr<USkyDreamerWeather> Weather);

	FSimpleDelegate OnResume;
};
