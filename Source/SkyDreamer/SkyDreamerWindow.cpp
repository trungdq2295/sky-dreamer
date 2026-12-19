#include "CoreMinimal.h"

#if PLATFORM_MAC && !WITH_EDITOR

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GenericPlatform/GenericWindow.h"
#include "Mac/CocoaThread.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Widgets/SWindow.h"

// Unreal's borderless mode on a Mac is a separate full screen space, which makes switching apps slow.
// This opens an ordinary window instead and lets it cover the whole screen.
static bool WantsWindow()
{
	return !FParse::Param(FCommandLine::Get(), TEXT("RenderOffscreen")) && !FParse::Param(FCommandLine::Get(), TEXT("FullScreen"));
}

static FDelayedAutoRegisterHelper GStartWindowed(EDelayedRegisterRunPhase::TaskGraphSystemReady, []()
{
	if (WantsWindow())
	{
		FCommandLine::Append(TEXT(" -Windowed"));
	}
});

static FDelayedAutoRegisterHelper GCoverScreen(EDelayedRegisterRunPhase::EndOfEngineInit, []()
{
	const TSharedPtr<SWindow> Window = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetWindow() : nullptr;
	if (!WantsWindow() || !Window || !Window->GetNativeWindow())
	{
		return;
	}
	NSWindow* Native = (NSWindow*)Window->GetNativeWindow()->GetOSWindowHandle();
	MainThreadCall(^{
		// Unreal refuses keyboard input to a window with no style at all.
		[Native setStyleMask:NSWindowStyleMaskMiniaturizable];
		[Native setHasShadow:NO];
		[Native setMovable:NO];
		[NSApp setPresentationOptions:NSApplicationPresentationAutoHideDock | NSApplicationPresentationAutoHideMenuBar];
		[Native setFrame:[[Native screen] frame] display:YES];
		[NSApp activateIgnoringOtherApps:YES];
		[Native makeKeyAndOrderFront:nil];
	}, true);
});

#endif
