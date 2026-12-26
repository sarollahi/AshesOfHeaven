#pragma once

#include "CoreMinimal.h"
#include "Gameplay/Story/AHEndScenes.h"
#include "Gameplay/Story/AHStoryPainter.h"

/** One moment of a scene that closes a level or an attempt. */
struct FAHEndView
{
	EAHEndPicture Picture = EAHEndPicture::Line;
	/** Counted from 0; the pictures of the chapter itself have none. */
	int32 Level = INDEX_NONE;
	float Time = 0.0f;
	float Length = 6.0f;
	/** How long the level took, or negative when that is not known. */
	float FinishedSeconds = -1.0f;
	/** What the failsafe countdown showed when it was stopped, or negative. */
	float CountdownSeconds = -1.0f;
	/** The key that ends the scene, as the player has it. */
	FString Hint;
};

namespace AHEndScenePainter
{
	/**
	 * Draws one moment. Before 0 and after Length only the fade is left. The backdrops LastLight and
	 * Transmission carry no words: the subtitles and the headline of the HUD lie on them.
	 */
	void Paint(FAHStoryFrame& Frame, const FAHEndView& View);
}
