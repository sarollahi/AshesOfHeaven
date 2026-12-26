#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Gameplay/Chapter/AHCampaignLevels.h"
#include "Gameplay/Story/AHEndScenePainter.h"
#include "Misc/AutomationTest.h"

namespace AHEndSceneTest
{
	FString Read(const FAHStoryFrame& Frame)
	{
		FString Said;
		for (const FAHStoryText& Text : Frame.Texts) Said += Text.Value + TEXT("\n");
		return Said;
	}

	FAHEndView MakeView(int32 Level)
	{
		const FAHEndScene& Scene = AHEndScenes::GetLevelScenes()[Level];
		FAHEndView View;
		View.Picture = Scene.Picture;
		View.Level = Level;
		View.Length = Scene.Length;
		View.FinishedSeconds = 252.0f;
		View.CountdownSeconds = 187.0f;
		View.Hint = TEXT("SPACE   CONTINUE");
		return View;
	}

	/** How black the last thing drawn is, when it covers the whole picture. */
	float GetCover(const FAHStoryFrame& Frame)
	{
		return Frame.Vertices.Num() == 4 ? Frame.Vertices[0].Color.A : 0.0f;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAHEndSceneGoalsTest, "AshesOfHeaven.Story.EndingOfEveryLevel", EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)
bool FAHEndSceneGoalsTest::RunTest(const FString& Parameters)
{
	using S = EAHChapterStage;
	const TConstArrayView<FAHCampaignLevel> Levels = AHCampaignLevels::GetLevels();
	const TConstArrayView<FAHEndScene> Scenes = AHEndScenes::GetLevelScenes();
	TestEqual(TEXT("Every level has its ending"), Scenes.Num(), Levels.Num());
	TSet<FString> Lines;
	FAHStoryFrame Frame;
	Frame.Size = FVector2f(1920.0f, 1080.0f);
	for (int32 Level = 0; Level < FMath::Min(Scenes.Num(), Levels.Num()); ++Level)
	{
		const FAHEndScene& Scene = Scenes[Level];
		const FString Line(Scene.Line);
		const FString Fallen(AHEndScenes::GetFallenLine(Level));
		TestTrue(TEXT("The words appear in the second second and can be read at leisure"), Scene.Length > 2.0f + static_cast<float>(Line.Len()) / 17.0f + 0.6f);
		TestTrue(TEXT("It is a moment, not a film"), Scene.Length < 8.0f);
		TestTrue(TEXT("What is loud is heard while it is seen"), Scene.LoudAt >= 0.0f && Scene.LoudAt < Scene.Length - 1.0f);
		TestFalse(FString::Printf(TEXT("Dying in level %d says what stays undone"), Level + 1), Fallen.IsEmpty());
		TestTrue(TEXT("There is time to read that as well"), AHEndScenes::FallenSeconds > 2.4f + static_cast<float>(Fallen.Len()) / 24.0f);
		Lines.Add(Line);
		Lines.Add(Fallen);

		FAHEndView View = AHEndSceneTest::MakeView(Level);
		View.Time = 4.4f;
		AHEndScenePainter::Paint(Frame, View);
		const FString Said = AHEndSceneTest::Read(Frame);
		TestTrue(TEXT("It names the level and what was reached"), Said.Contains(FString::Printf(TEXT("LEVEL %d COMPLETE"), Level + 1)) && Said.Contains(Levels[Level].Name) && Said.Contains(Line));
		TestTrue(TEXT("It says how long that took"), Said.Contains(TEXT("4:12")));
		View.FinishedSeconds = -1.0f;
		AHEndScenePainter::Paint(Frame, View);
		TestFalse(TEXT("No time is claimed for a level that was not played whole"), AHEndSceneTest::Read(Frame).Contains(TEXT("TIME")));

		// Only the way into the next level ends a level; the last one ends when its player is safe.
		const EAHChapterStage Next = Level + 1 < Levels.Num() ? Levels[Level + 1].First : Levels[Level].Last;
		const EAHChapterStage Final = Level + 1 < Levels.Num() ? Levels[Level].Last : S::Escape;
		TestEqual(FString::Printf(TEXT("Reaching the goal ends level %d"), Level + 1), AHCampaignLevels::FindEnded(Final, Next), Level);
		TestEqual(TEXT("Going back ends nothing"), AHCampaignLevels::FindEnded(Next, Final), static_cast<int32>(INDEX_NONE));
	}
	TestEqual(TEXT("No two endings use the same words"), Lines.Num(), Scenes.Num() * 2);
	const int32 None = INDEX_NONE;
	TestEqual(TEXT("A step inside a level ends nothing"), AHCampaignLevels::FindEnded(S::TransitStation, S::VeilRevelation), None);
	TestEqual(TEXT("A jump over a level ends nothing"), AHCampaignLevels::FindEnded(S::OpeningBattle, S::OpenBattlefield), None);
	TestEqual(TEXT("Standing still ends nothing"), AHCampaignLevels::FindEnded(S::ErebusDestruction, S::ErebusDestruction), None);
	TestEqual(TEXT("The last level does not end twice"), AHCampaignLevels::FindEnded(S::ErebusDestruction, S::ChapterComplete), None);

	FAHEndView Armed = AHEndSceneTest::MakeView(4);
	Armed.Time = 5.4f;
	AHEndScenePainter::Paint(Frame, Armed);
	TestTrue(TEXT("The countdown stands where the player stopped it"), AHEndSceneTest::Read(Frame).Contains(TEXT("03:07")));
	Armed.Time = AHEndScenes::GetLevelScenes()[4].LoudAt - 0.1f;
	AHEndScenePainter::Paint(Frame, Armed);
	for (const FAHStoryText& Text : Frame.Texts)
	{
		TestFalse(TEXT("Nothing says the countdown has stopped while it runs"), Text.Color.A > 0.01f && Text.Value.Contains(TEXT("stopped")));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAHEndScenePicturesTest, "AshesOfHeaven.Story.EndingPictures", EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)
bool FAHEndScenePicturesTest::RunTest(const FString& Parameters)
{
	const int32 Levels = AHEndScenes::GetLevelScenes().Num();
	FAHStoryFrame Frame;
	for (const FVector2f& Size : {FVector2f(1920.0f, 1080.0f), FVector2f(1440.0f, 1080.0f), FVector2f(2520.0f, 1080.0f)})
	{
		Frame.Size = Size;
		// The six levels, dying in each of them, and the two pictures behind the HUD.
		for (int32 Case = 0; Case < Levels * 2 + 2; ++Case)
		{
			FAHEndView View = AHEndSceneTest::MakeView(Case % Levels);
			if (Case >= Levels)
			{
				View.Picture = Case < Levels * 2 ? EAHEndPicture::Fallen : Case == Levels * 2 ? EAHEndPicture::LastLight : EAHEndPicture::Transmission;
				View.Length = View.Picture == EAHEndPicture::Fallen ? AHEndScenes::FallenSeconds : 40.0f;
			}
			const bool bBackdrop = AHEndScenes::IsBackdrop(View.Picture);
			if (bBackdrop) View.Hint.Reset();
			for (int32 Step = 0; Step <= 24; ++Step)
			{
				View.Time = View.Length * static_cast<float>(Step) / 24.001f;
				AHEndScenePainter::Paint(Frame, View);
				const FString Where = FString::Printf(TEXT("ending %d at %.1f s, %.0f wide"), Case, View.Time, Size.X);
				// Phones address the vertices of one draw with sixteen bits.
				bool bSound = (Frame.Indices.Num() > 0 || Frame.Layers.Num() > 0) && Frame.Indices.Num() % 3 == 0 && Frame.Vertices.Num() < 65535;
				for (const uint32 Index : Frame.Indices) bSound &= Index < static_cast<uint32>(Frame.Vertices.Num());
				for (const FAHStoryVertex& Vertex : Frame.Vertices)
				{
					bSound &= FMath::IsFinite(Vertex.At.X) && FMath::IsFinite(Vertex.At.Y) && FMath::IsFinite(Vertex.Color.A);
				}
				for (const FAHStoryLayer& Sheet : Frame.Layers)
				{
					bSound &= Sheet.Indices.Num() > 0 && Sheet.Indices.Num() % 3 == 0 && Sheet.Vertices.Num() < 65535;
					for (const uint32 Index : Sheet.Indices) bSound &= Index < static_cast<uint32>(Sheet.Vertices.Num());
					for (const FAHStoryVertex& Vertex : Sheet.Vertices) bSound &= FMath::IsFinite(Vertex.At.X) && FMath::IsFinite(Vertex.At.Y) && FMath::IsFinite(Vertex.Color.A);
				}
				TestTrue(FString::Printf(TEXT("The picture can be drawn in %s"), *Where), bSound);
				TestEqual(FString::Printf(TEXT("Only the pictures from orbit are rendered ones in %s"), *Where), Frame.Layers.Num() > 0, bBackdrop);
				bool bInside = true;
				for (const FAHStoryText& Text : Frame.Texts)
				{
					bInside &= Text.At.X > 0.0f && Text.At.X <= Size.X && Text.At.Y > 0.0f && Text.At.Y < Size.Y;
				}
				TestTrue(FString::Printf(TEXT("All words start on the screen in %s"), *Where), bInside);
				TestTrue(FString::Printf(TEXT("The way on is shown where there is one in %s"), *Where), AHEndSceneTest::Read(Frame).Contains(TEXT("CONTINUE")) != bBackdrop);
			}
			if (Case < Levels)
			{
				View.Time = -AHEndScenes::LeadSeconds;
				AHEndScenePainter::Paint(Frame, View);
				TestTrue(TEXT("The game is still seen when it begins to fade"), AHEndSceneTest::GetCover(Frame) < 0.01f);
				View.Time = -0.01f;
				AHEndScenePainter::Paint(Frame, View);
				TestTrue(TEXT("It is black before the picture comes"), AHEndSceneTest::GetCover(Frame) > 0.99f);
				View.Time = View.Length;
				AHEndScenePainter::Paint(Frame, View);
				TestTrue(TEXT("It is black after the picture"), AHEndSceneTest::GetCover(Frame) > 0.99f);
				View.Time = View.Length + AHEndScenes::LeaveSeconds;
				AHEndScenePainter::Paint(Frame, View);
				TestTrue(TEXT("Then the game is back"), AHEndSceneTest::GetCover(Frame) < 0.01f);
			}
		}
	}

	// The fire runs around the planet in a few seconds, with most points where its edge is.
	FAHEndView Planet;
	Planet.Picture = EAHEndPicture::LastLight;
	Planet.Length = 40.0f;
	int32 Most = 0;
	int32 Before = 0;
	for (int32 Step = 0; Step <= 60; ++Step)
	{
		Planet.Time = 0.2f * static_cast<float>(Step);
		AHEndScenePainter::Paint(Frame, Planet);
		int32 Burning = 0;
		for (const FAHStoryLayer& Sheet : Frame.Layers)
		{
			Most = FMath::Max(Most, Sheet.Vertices.Num());
			if (Sheet.Image == EAHStoryImage::ErebusFire) Burning = Sheet.Indices.Num();
		}
		if (Planet.Time < 0.7f) TestEqual(TEXT("Nothing burns before the failsafe"), Burning, 0);
		if (Step == 10) Before = Burning;
		if (Step == 16) TestTrue(TEXT("The fire spreads"), Burning > Before && Before > 0);
	}
	TestTrue(FString::Printf(TEXT("A phone can draw the edge of the fire (%d points)"), Most), Most < 65535);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAHEndSceneFallTest, "AshesOfHeaven.Story.DyingFallsToTheGround", EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)
bool FAHEndSceneFallTest::RunTest(const FString& Parameters)
{
	for (const float Side : {-1.0f, 1.0f})
	{
		for (const float Drop : {0.0f, 70.0f, 145.0f})
		{
			FVector Offset = FVector::ZeroVector;
			FRotator Turn = FRotator::ZeroRotator;
			AHEndScenes::GetFall(0.0f, Side, Drop, Offset, Turn);
			TestTrue(TEXT("The fall begins where the player stood"), Offset.Size() < 2.0 && FMath::Abs(Turn.Roll) < 2.0 && FMath::Abs(Turn.Pitch) < 4.0);
			double Lowest = 0.0;
			double Fastest = 0.0;
			FVector Before = Offset;
			for (int32 Step = 1; Step <= 312; ++Step)
			{
				AHEndScenes::GetFall(static_cast<float>(Step) / 60.0f, Side, Drop, Offset, Turn);
				Lowest = FMath::Min(Lowest, Offset.Z);
				Fastest = FMath::Max(Fastest, FVector::Dist(Before, Offset));
				Before = Offset;
				TestFalse(TEXT("The camera is somewhere"), Offset.ContainsNaN() || Turn.ContainsNaN());
			}
			TestTrue(TEXT("The head never goes into the ground"), Lowest > -static_cast<double>(Drop) - 2.0);
			TestTrue(TEXT("It ends on the ground"), FMath::Abs(Offset.Z + static_cast<double>(Drop)) < 2.0);
			TestTrue(TEXT("It ends on the side it fell to"), Turn.Roll * static_cast<double>(Side) > 60.0 && Offset.Y * static_cast<double>(Side) > 20.0);
			TestTrue(TEXT("It falls and does not jump"), Fastest < 14.0);
		}
	}
	return true;
}

#endif
