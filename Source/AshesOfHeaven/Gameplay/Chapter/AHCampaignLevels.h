#pragma once

#include "CoreMinimal.h"
#include "Gameplay/Chapter/AHChapterTypes.h"

/**
 * One level of the chapter as the player sees it: a place to start, one goal, and a place where it
 * ends. The stages and objectives inside it stay what they are; saves and checkpoints know nothing
 * of levels, so an old save simply continues in the level its stage belongs to.
 */
struct FAHCampaignLevel
{
	EAHChapterStage First;
	EAHChapterStage Last;
	/** The stage whose target is the end point. */
	EAHChapterStage EndStage;
	const TCHAR* Name;
	/** What has to be achieved, in one sentence. */
	const TCHAR* Goal;
	/** Where or when that is done. */
	const TCHAR* End;
};

namespace AHCampaignLevels
{
	TConstArrayView<FAHCampaignLevel> GetLevels();
	/** INDEX_NONE for stages that belong to no level: the finished chapter and the retired epilogue. */
	int32 FindLevel(EAHChapterStage Stage);
	/**
	 * The level whose goal was reached by going from one stage to the other, or INDEX_NONE. The last
	 * one is over when its player is safe and only the closing words are left. A jump over a level,
	 * or back, finishes none.
	 */
	int32 FindEnded(EAHChapterStage Before, EAHChapterStage Now);
	/** Where the level begins: the first one where the player wakes up, any other where the one before it ended. */
	FVector GetStart(int32 Level);
	FVector GetEnd(int32 Level);
	/** Whether the current objective is the one that leads to the end point. */
	bool IsHeadingForEnd(EAHChapterStage Stage);
	/** Which objective of its level this is, counted from 1. */
	void GetStep(EAHChapterStage Stage, int32& OutStep, int32& OutCount);
}

enum class EAHLevelCard : uint8
{
	None,
	Begin,
	Complete
};

/** Decides when a level is announced and when it is reported finished. Plain data, so it can be tested. */
struct ASHESOFHEAVEN_API FAHLevelBanner
{
	static constexpr float BeginSeconds = 7.0f;
	static constexpr float CompleteSeconds = 4.4f;

	/** bFree is false while a menu, a film or a title has the screen; cards wait for it. */
	void Update(float Seconds, EAHChapterStage Stage, bool bFree);
	static float GetLength(EAHLevelCard Which) { return Which == EAHLevelCard::Complete ? CompleteSeconds : BeginSeconds; }

	EAHLevelCard Card = EAHLevelCard::None;
	int32 CardLevel = INDEX_NONE;
	float CardTime = 0.0f;
	/** How long the finished level took, or negative when only a part of it was played since the game was started. */
	float FinishedSeconds = -1.0f;
	int32 GetLevel() const { return Level; }
	/** Seconds played in the current level since it began or since the game was started. */
	float GetLevelSeconds() const { return LevelSeconds; }
	/** The same, or negative unless the level was played from its start. */
	float GetWholeSeconds() const { return bPlayedWhole ? LevelSeconds : -1.0f; }
	/** A film has already said it. */
	void DropCard() { Card = EAHLevelCard::None; }

private:
	int32 Level = INDEX_NONE;
	float LevelSeconds = 0.0f;
	bool bStarted = false;
	bool bPlayedWhole = false;
	bool bBeginWaiting = false;
};
