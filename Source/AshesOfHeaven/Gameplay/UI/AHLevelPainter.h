#pragma once

#include "CoreMinimal.h"
#include "Gameplay/Chapter/AHCampaignLevels.h"
#include "Gameplay/Story/AHStoryPainter.h"

/** What the screen says about the level at one moment. */
struct FAHLevelView
{
	EAHLevelCard Card = EAHLevelCard::None;
	int32 CardLevel = INDEX_NONE;
	float CardTime = 0.0f;
	float FinishedSeconds = -1.0f;

	/** The line that stays under the objective. INDEX_NONE leaves it away. */
	int32 Level = INDEX_NONE;
	int32 Step = 1;
	int32 StepCount = 1;
	/** Every level is done; the summary stays under the title of the finished chapter. */
	bool bChapterOver = false;
};

namespace AHLevelPainter
{
	/** Adds the level line and the current card to the frame. Coordinates are units of a screen 1080 high. */
	void Paint(FAHStoryFrame& Frame, const FAHLevelView& View);
}
