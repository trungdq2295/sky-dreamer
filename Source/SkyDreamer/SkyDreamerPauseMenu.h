#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class USkyDreamerSky;
class USkyDreamerWeather;

class SSkyDreamerPauseMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SSkyDreamerPauseMenu) {}
		SLATE_ARGUMENT(TWeakObjectPtr<USkyDreamerWeather>, Weather)
		SLATE_ARGUMENT(TWeakObjectPtr<USkyDreamerSky>, Sky)
		SLATE_EVENT(FSimpleDelegate, OnResume)
		SLATE_EVENT(FSimpleDelegate, OnQuit)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	TSharedRef<SWidget> MakeButton(const FText& Label, FSimpleDelegate Action, TFunction<bool()> IsChosen = nullptr);

	struct FOption
	{
		FText Label;
		TFunction<void()> Choose;
		TFunction<bool()> IsChosen;
	};
	TSharedRef<SWidget> MakeRow(const FText& Label, const TArray<FOption>& Options);

	FSimpleDelegate OnResume;
};
