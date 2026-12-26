// The window the game's screen is laid out in.
#pragma once
#include "CoreMinimal.h"
#include "Slate.h"

struct FStageWindow
{
	int32 W = 1920, H = 1170;
	TSharedPtr<SWindow> Window;
	TSharedPtr<SViewport> View;
	TSharedPtr<SOverlay> Laid; // what the game lays over its picture (AddViewportWidgetContent)
};
extern FStageWindow StageWindow;
