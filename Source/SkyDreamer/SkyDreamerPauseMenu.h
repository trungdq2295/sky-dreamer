#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class SSkyDreamerPauseMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SSkyDreamerPauseMenu) {}
		SLATE_EVENT(FSimpleDelegate, OnResume)
		SLATE_EVENT(FSimpleDelegate, OnQuit)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	TSharedRef<SWidget> MakeButton(const FText& Label, FSimpleDelegate Action);

	FSimpleDelegate OnResume;
};
