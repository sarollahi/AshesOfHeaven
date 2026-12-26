#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Gameplay/Chapter/AHCampaignLevels.h"
#include "Gameplay/Level/AHSceneryCollision.h"
#include "Gameplay/UI/AHLevelPainter.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAHCampaignLevelsPlanTest, "AshesOfHeaven.Levels.StartGoalAndEnd", EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)
bool FAHCampaignLevelsPlanTest::RunTest(const FString& Parameters)
{
	const TConstArrayView<FAHCampaignLevel> Levels = AHCampaignLevels::GetLevels();
	TestEqual(TEXT("The chapter has six levels"), Levels.Num(), 6);
	TestEqual(TEXT("The first level starts with the game"), Levels[0].First, EAHChapterStage::OpeningBlack);
	TestEqual(TEXT("The last level ends with the fall of Erebus"), Levels.Last().Last, EAHChapterStage::ErebusDestruction);
	// The retired epilogue and the finished chapter.
	for (int32 Value = static_cast<int32>(Levels.Last().Last) + 1; Value <= static_cast<int32>(EAHChapterStage::ChapterComplete); ++Value)
	{
		TestEqual(TEXT("What comes after it is in no level"), AHCampaignLevels::FindLevel(static_cast<EAHChapterStage>(Value)), static_cast<int32>(INDEX_NONE));
	}

	TMap<FName, int32> Owners;
	const TConstArrayView<FVector> Route = AHSceneryCollision::GetRoute();
	for (int32 Index = 0; Index < Levels.Num(); ++Index)
	{
		const FAHCampaignLevel& Level = Levels[Index];
		TestFalse(FString::Printf(TEXT("Level %d has a name"), Index + 1), FString(Level.Name).IsEmpty());
		TestFalse(FString::Printf(TEXT("Level %d has a goal"), Index + 1), FString(Level.Goal).IsEmpty());
		TestFalse(FString::Printf(TEXT("Level %d says where it ends"), Index + 1), FString(Level.End).IsEmpty());
		if (Index > 0)
		{
			TestEqual(FString::Printf(TEXT("Level %d follows the one before it"), Index + 1), static_cast<int32>(Level.First), static_cast<int32>(Levels[Index - 1].Last) + 1);
			TestTrue(TEXT("It starts where the one before it ended"), AHCampaignLevels::GetStart(Index).Equals(AHCampaignLevels::GetEnd(Index - 1)));
		}
		const double Way = FVector::Dist2D(AHCampaignLevels::GetStart(Index), AHCampaignLevels::GetEnd(Index));
		TestTrue(FString::Printf(TEXT("Level %d leads somewhere (%.0f cm)"), Index + 1, Way), Way > 1500.0);

		double Nearest = TNumericLimits<double>::Max();
		for (int32 Part = 1; Part < Route.Num(); ++Part)
		{
			const FVector End = AHCampaignLevels::GetEnd(Index);
			Nearest = FMath::Min(Nearest, FVector::Dist2D(End, FMath::ClosestPointOnSegment(FVector(End.X, End.Y, 0.0), FVector(Route[Part - 1].X, Route[Part - 1].Y, 0.0), FVector(Route[Part].X, Route[Part].Y, 0.0))));
		}
		TestTrue(FString::Printf(TEXT("The end of level %d can be walked to"), Index + 1), Nearest < 400.0);
		TestNotNull(FString::Printf(TEXT("Level %d can be started again from a checkpoint"), Index + 1),
			AHChapterSpatial::FindCheckpointDefinition(AHChapterSpatial::GetStageDefinition(Level.First).CheckpointId));

		int32 Before = 0;
		bool bEnds = false;
		for (int32 Value = static_cast<int32>(Level.First); Value <= static_cast<int32>(Level.Last); ++Value)
		{
			const EAHChapterStage Stage = static_cast<EAHChapterStage>(Value);
			TestEqual(TEXT("Every stage finds its level"), AHCampaignLevels::FindLevel(Stage), Index);
			int32 Step = 0;
			int32 Count = 0;
			AHCampaignLevels::GetStep(Stage, Step, Count);
			TestTrue(TEXT("Steps only go forward and stay in range"), Step >= FMath::Max(1, Before) && Step <= Count);
			Before = Step;
			bEnds |= AHCampaignLevels::IsHeadingForEnd(Stage);
			if (const FName Objective = AHChapterSpatial::GetStageDefinition(Stage).ObjectiveId; !Objective.IsNone())
			{
				const int32* Owner = Owners.Find(Objective);
				TestTrue(FString::Printf(TEXT("%s belongs to one level"), *Objective.ToString()), !Owner || *Owner == Index);
				Owners.Add(Objective, Index);
			}
		}
		TestTrue(FString::Printf(TEXT("An objective of level %d leads to its end"), Index + 1), bEnds);
	}
	TestEqual(TEXT("All objectives are part of a level"), Owners.Num(), AHChapterStateConstants::ObjectiveCount);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAHCampaignLevelsCardsTest, "AshesOfHeaven.Levels.CardsFollowTheGame", EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)
bool FAHCampaignLevelsCardsTest::RunTest(const FString& Parameters)
{
	{
		FAHLevelBanner Banner;
		Banner.Update(10.0f, EAHChapterStage::OpeningBlack, false);
		Banner.Update(3.0f, EAHChapterStage::ErebusOpening, false);
		TestEqual(TEXT("Nothing is announced over the film and the title"), Banner.Card, EAHLevelCard::None);
		Banner.Update(0.1f, EAHChapterStage::ErebusOpening, true);
		TestEqual(TEXT("Then the first level is announced"), Banner.Card, EAHLevelCard::Begin);
		TestEqual(TEXT("It is level one"), Banner.CardLevel, 0);
		const float Shown = Banner.CardTime;
		Banner.Update(5.0f, EAHChapterStage::ErebusOpening, false);
		TestEqual(TEXT("The card waits behind a menu"), Banner.CardTime, Shown);
		Banner.Update(FAHLevelBanner::BeginSeconds, EAHChapterStage::ErebusOpening, true);
		TestEqual(TEXT("It leaves by itself"), Banner.Card, EAHLevelCard::None);
		Banner.Update(60.0f, EAHChapterStage::OpeningBattle, true);
		TestEqual(TEXT("A new stage inside the level is no new level"), Banner.Card, EAHLevelCard::None);

		Banner.Update(0.1f, EAHChapterStage::TransitStation, true);
		TestEqual(TEXT("Reaching the end point finishes the level"), Banner.Card, EAHLevelCard::Complete);
		TestEqual(TEXT("The finished level is the one that was left"), Banner.CardLevel, 0);
		TestTrue(TEXT("Its time is the time that was played"), FMath::IsNearlyEqual(Banner.FinishedSeconds, 60.0f + FAHLevelBanner::BeginSeconds + 0.1f, 0.01f));
		Banner.Update(FAHLevelBanner::CompleteSeconds, EAHChapterStage::TransitStation, true);
		TestEqual(TEXT("The next level is announced after it"), Banner.Card, EAHLevelCard::Begin);
		TestEqual(TEXT("It is level two"), Banner.CardLevel, 1);

		Banner.Update(0.1f, EAHChapterStage::ErebusOpening, true);
		TestEqual(TEXT("Going back finishes nothing"), Banner.Card, EAHLevelCard::Begin);
		TestEqual(TEXT("It announces the level gone back to"), Banner.CardLevel, 0);
	}
	{
		FAHLevelBanner Banner;
		Banner.Update(0.1f, EAHChapterStage::CathedralInterior, true);
		TestEqual(TEXT("A saved game says which level it continues"), Banner.Card, EAHLevelCard::Begin);
		TestEqual(TEXT("That is level five"), Banner.CardLevel, 4);
		Banner.Update(30.0f, EAHChapterStage::FailsafeTerminal, true);
		Banner.Update(0.1f, EAHChapterStage::Escape, true);
		TestEqual(TEXT("It can still be finished"), Banner.Card, EAHLevelCard::Complete);
		TestTrue(TEXT("But no time is claimed for a level that was not played whole"), Banner.FinishedSeconds < 0.0f);
		Banner.Update(FAHLevelBanner::CompleteSeconds, EAHChapterStage::Escape, true);
		Banner.Update(20.0f, EAHChapterStage::ErebusDestruction, true);
		Banner.Update(0.1f, EAHChapterStage::ChapterComplete, false);
		TestEqual(TEXT("The end of the chapter finishes the last level"), Banner.Card, EAHLevelCard::Complete);
		TestEqual(TEXT("Which is level six"), Banner.CardLevel, 5);
		TestTrue(TEXT("That one was played whole"), Banner.FinishedSeconds > 0.0f);
		Banner.Update(FAHLevelBanner::CompleteSeconds, EAHChapterStage::ChapterComplete, false);
		TestEqual(TEXT("Nothing follows it"), Banner.Card, EAHLevelCard::None);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAHCampaignLevelsPicturesTest, "AshesOfHeaven.Levels.CardPictures", EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)
bool FAHCampaignLevelsPicturesTest::RunTest(const FString& Parameters)
{
	const TConstArrayView<FAHCampaignLevel> Levels = AHCampaignLevels::GetLevels();
	for (const FVector2f& Size : {FVector2f(1920.0f, 1080.0f), FVector2f(1440.0f, 1080.0f), FVector2f(2520.0f, 1080.0f)})
	{
		for (int32 Level = 0; Level < Levels.Num(); ++Level)
		{
			for (const EAHLevelCard Card : {EAHLevelCard::None, EAHLevelCard::Begin, EAHLevelCard::Complete})
			{
				FAHStoryFrame Frame;
				Frame.Size = Size;
				FAHLevelView View;
				View.Card = Card;
				View.CardLevel = Level;
				View.CardTime = 2.5f;
				View.FinishedSeconds = 252.0f;
				View.Level = Level;
				View.StepCount = 2;
				AHLevelPainter::Paint(Frame, View);

				bool bSound = Frame.Indices.Num() % 3 == 0 && Frame.Vertices.Num() < 65535;
				for (const uint32 Index : Frame.Indices) bSound &= Index < static_cast<uint32>(Frame.Vertices.Num());
				for (const FAHStoryVertex& Vertex : Frame.Vertices) bSound &= FMath::IsFinite(Vertex.At.X) && FMath::IsFinite(Vertex.At.Y) && FMath::IsFinite(Vertex.Color.A);
				TestTrue(TEXT("The picture can be drawn"), bSound);

				FString Said;
				for (const FAHStoryText& Text : Frame.Texts)
				{
					Said += Text.Value + TEXT("\n");
					TestTrue(TEXT("All words are on the screen"), Text.At.X > 0.0f && Text.At.X < Size.X && Text.At.Y > 0.0f && Text.At.Y < Size.Y * 0.4f);
				}
				TestTrue(TEXT("The level is always named"), Said.Contains(FString::Printf(TEXT("LEVEL %d OF 6"), Level + 1)) && Said.Contains(Levels[Level].Name));
				if (Card == EAHLevelCard::Begin)
				{
					TestTrue(TEXT("The first card gives the goal and the end point"), Said.Contains(Levels[Level].Goal) && Said.Contains(Levels[Level].End));
				}
				if (Card == EAHLevelCard::Complete)
				{
					TestTrue(TEXT("The last card says that it is done, and how long it took"), Said.Contains(TEXT("COMPLETE")) && Said.Contains(TEXT("4:12")));
				}
			}
		}
	}
	return true;
}

#endif
