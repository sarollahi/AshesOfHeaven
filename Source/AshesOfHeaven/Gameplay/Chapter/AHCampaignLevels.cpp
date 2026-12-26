#include "Gameplay/Chapter/AHCampaignLevels.h"

namespace
{
	const FAHCampaignLevel LevelTable[] = {
		{EAHChapterStage::OpeningBlack, EAHChapterStage::OpeningBattle, EAHChapterStage::OpeningBattle, TEXT("DISTRICT NINE"),
			TEXT("Hold the defensive line so the survivors can get out."), TEXT("THE LINE, ONCE THE ATTACK IS BEATEN")},
		{EAHChapterStage::TransitStation, EAHChapterStage::VeilRevelation, EAHChapterStage::VeilRevelation, TEXT("TRANSIT STATION"),
			TEXT("Go through the station and find out what the survivor has seen."), TEXT("PLATFORM 02")},
		{EAHChapterStage::OpenBattlefield, EAHChapterStage::ManticoreSection, EAHChapterStage::ManticoreSection, TEXT("OPEN BATTLEFIELD"),
			TEXT("Cross the battlefield and board Ivo's Manticore."), TEXT("THE MANTICORE")},
		{EAHChapterStage::CathedralApproach, EAHChapterStage::FailsafeOrder, EAHChapterStage::FailsafeOrder, TEXT("CATHEDRAL APPROACH"),
			TEXT("Reach the Cathedral and get inside."), TEXT("THE CATHEDRAL DOORS")},
		{EAHChapterStage::CathedralInterior, EAHChapterStage::FailsafeTerminal, EAHChapterStage::FailsafeTerminal, TEXT("THE CATHEDRAL"),
			TEXT("Reach the failsafe terminal and authorize it before the countdown ends."), TEXT("THE FAILSAFE TERMINAL")},
		{EAHChapterStage::Escape, EAHChapterStage::ErebusDestruction, EAHChapterStage::Escape, TEXT("ESCAPE ROUTE"),
			TEXT("Get out with Maya before the Cathedral comes down."), TEXT("THE SHELTER")}};
}

namespace AHCampaignLevels
{
	TConstArrayView<FAHCampaignLevel> GetLevels()
	{
		return MakeArrayView(LevelTable);
	}

	int32 FindLevel(EAHChapterStage Stage)
	{
		const TConstArrayView<FAHCampaignLevel> Levels = GetLevels();
		for (int32 Index = 0; Index < Levels.Num(); ++Index)
		{
			if (Stage >= Levels[Index].First && Stage <= Levels[Index].Last)
			{
				return Index;
			}
		}
		return INDEX_NONE;
	}

	int32 FindEnded(EAHChapterStage Before, EAHChapterStage Now)
	{
		const int32 Level = FindLevel(Before);
		if (Level == INDEX_NONE || Before == Now)
		{
			return INDEX_NONE;
		}
		const bool bLast = Level == GetLevels().Num() - 1;
		return (bLast ? Now == GetLevels()[Level].Last : FindLevel(Now) == Level + 1) ? Level : INDEX_NONE;
	}

	FVector GetStart(int32 Level)
	{
		return Level > 0 ? GetEnd(Level - 1) : AHChapterSpatial::GetStageDefinition(EAHChapterStage::OpeningBlack).SafePlayerLocation;
	}

	FVector GetEnd(int32 Level)
	{
		const TConstArrayView<FAHCampaignLevel> Levels = GetLevels();
		return Levels.IsValidIndex(Level) ? AHChapterSpatial::GetStageDefinition(Levels[Level].EndStage).ObjectiveTargetLocation : FVector::ZeroVector;
	}

	bool IsHeadingForEnd(EAHChapterStage Stage)
	{
		const int32 Level = FindLevel(Stage);
		return Level != INDEX_NONE && AHChapterSpatial::GetStageDefinition(Stage).ObjectiveId
			== AHChapterSpatial::GetStageDefinition(GetLevels()[Level].EndStage).ObjectiveId;
	}

	void GetStep(EAHChapterStage Stage, int32& OutStep, int32& OutCount)
	{
		OutStep = 1;
		OutCount = 1;
		const int32 Level = FindLevel(Stage);
		if (Level == INDEX_NONE)
		{
			return;
		}
		// Several stages can share one objective, and the black screen before the first has none.
		FName Before = NAME_None;
		int32 Count = 0;
		for (uint8 Value = static_cast<uint8>(GetLevels()[Level].First); Value <= static_cast<uint8>(GetLevels()[Level].Last); ++Value)
		{
			const EAHChapterStage Inside = static_cast<EAHChapterStage>(Value);
			const FName Objective = AHChapterSpatial::GetStageDefinition(Inside).ObjectiveId;
			if (!Objective.IsNone() && Objective != Before)
			{
				Before = Objective;
				++Count;
			}
			if (Inside == Stage)
			{
				OutStep = FMath::Max(1, Count);
			}
		}
		OutCount = FMath::Max(1, Count);
	}
}

void FAHLevelBanner::Update(float Seconds, EAHChapterStage Stage, bool bFree)
{
	const int32 Now = AHCampaignLevels::FindLevel(Stage);
	const bool bChapterOver = Stage == EAHChapterStage::ChapterComplete;
	if (!bStarted)
	{
		if (Now == INDEX_NONE)
		{
			return;
		}
		bStarted = true;
		Level = Now;
		bPlayedWhole = Stage == EAHChapterStage::OpeningBlack;
		bBeginWaiting = true;
	}
	else if (Now != Level)
	{
		// Forward by one is a level finished. Anything else is a jump: a checkpoint or a test.
		const bool bFinished = Level != INDEX_NONE && (Now == Level + 1 || (bChapterOver && Level == AHCampaignLevels::GetLevels().Num() - 1));
		Card = bFinished ? EAHLevelCard::Complete : EAHLevelCard::None;
		CardLevel = Level;
		CardTime = 0.0f;
		FinishedSeconds = bFinished && bPlayedWhole ? LevelSeconds : -1.0f;
		bPlayedWhole = bFinished;
		LevelSeconds = 0.0f;
		Level = Now;
		bBeginWaiting = Now != INDEX_NONE;
	}

	// The title of the finished chapter leaves room for the last card.
	if (!bFree && !bChapterOver)
	{
		return;
	}
	LevelSeconds += Seconds;
	if (Card != EAHLevelCard::None)
	{
		CardTime += Seconds;
		if (CardTime >= GetLength(Card))
		{
			Card = EAHLevelCard::None;
		}
	}
	if (Card == EAHLevelCard::None && bBeginWaiting)
	{
		bBeginWaiting = false;
		Card = EAHLevelCard::Begin;
		CardLevel = Level;
		CardTime = 0.0f;
	}
}
