#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Gameplay/Audio/AHAudioPaletteData.h"
#include "Gameplay/Chapter/AHDialogueSubsystem.h"
#include "Gameplay/Chapter/AHLevelOneNarrative.h"
#include "Gameplay/Story/AHOpeningStory.h"
#include "Gameplay/Story/AHStoryPainter.h"
#include "Misc/AutomationTest.h"
#include "Sound/SoundWave.h"
#include "TimerManager.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAHOpeningStoryScriptTest, "AshesOfHeaven.Story.OpeningScript", EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)
bool FAHOpeningStoryScriptTest::RunTest(const FString& Parameters)
{
	const TConstArrayView<FAHStoryScene> Scenes = AHOpeningStory::GetScenes();
	TestTrue(TEXT("The opening has scenes"), Scenes.Num() > 4);
	TestTrue(TEXT("It takes about a minute, not five"), AHOpeningStory::GetLength() > 45.0f && AHOpeningStory::GetLength() < 90.0f);

	const UAHAudioPaletteData* Palette = LoadObject<UAHAudioPaletteData>(nullptr, TEXT("/Game/Ashes/Audio/DA_AudioPalette_Default.DA_AudioPalette_Default"));
	TestNotNull(TEXT("Audio palette loads"), Palette);

	FString Told;
	for (int32 Index = 0; Index < Scenes.Num(); ++Index)
	{
		const FAHStoryScene& Scene = Scenes[Index];
		const FString First(Scene.First);
		const FString Second(Scene.Second);
		Told += FString(Scene.Heading) + TEXT(" ") + First + TEXT(" ") + Second + TEXT(" ");
		TestFalse(FString::Printf(TEXT("Scene %d says something"), Index), First.IsEmpty());

		// Subtitles are read at up to seventeen characters a second.
		const float Reading = static_cast<float>(First.Len() + Second.Len()) / 17.0f;
		TestTrue(FString::Printf(TEXT("Scene %d leaves time to read it"), Index), Scene.Length > Reading + 1.6f);
		if (!Second.IsEmpty())
		{
			TestTrue(FString::Printf(TEXT("Scene %d leaves time for its second line"), Index),
				Scene.Length - Scene.SecondAt > static_cast<float>(Second.Len()) / 22.0f + 1.2f);
		}
		const FString Ambience(Scene.Ambience);
		if (Palette && !Ambience.IsEmpty())
		{
			TestTrue(FString::Printf(TEXT("Scene %d has its sound: %s"), Index, *Ambience), Palette->Environments.Contains(FName(*Ambience)));
			// A bed lasts longer than its scene. "Environment.PresentDay" is a gunshot of 1.7 seconds that repeats.
			const TSoftObjectPtr<USoundBase>* const Entry = Palette->Environments.Find(FName(*Ambience));
			const USoundWave* const Bed = Entry ? Cast<USoundWave>(Entry->LoadSynchronous()) : nullptr;
			TestTrue(FString::Printf(TEXT("Scene %d has a bed, not a short effect"), Index), Bed && Bed->Duration > Scene.Length);
		}

		int32 Found = INDEX_NONE;
		float Local = -1.0f;
		// "Next" jumps to exactly this moment, so no rounding may leave it in the scene before.
		TestTrue(TEXT("A scene has begun at its start"), AHOpeningStory::FindScene(AHOpeningStory::GetSceneStart(Index), Found, Local));
		TestEqual(TEXT("The scene at its start"), Found, Index);
		TestEqual(TEXT("The time at its start"), Local, 0.0f);
		TestTrue(TEXT("A scene starts where the one before it ends"), AHOpeningStory::FindScene(AHOpeningStory::GetSceneStart(Index) + 0.01f, Found, Local));
		TestEqual(TEXT("The scene at its own start"), Found, Index);
	}
	int32 After = 0;
	float Rest = 0.0f;
	TestFalse(TEXT("Skipping ends the story"), AHOpeningStory::FindScene(AHOpeningStory::GetLength(), After, Rest));
	TestFalse(TEXT("The story ends"), AHOpeningStory::FindScene(AHOpeningStory::GetLength() + 0.01f, After, Rest));

	for (const TCHAR* Known : {TEXT("Erebus"), TEXT("human colony"), TEXT("Veil"), TEXT("District Nine"), TEXT("LUCIAN VALE"), TEXT("MOURNER ACTUAL"), TEXT("MAYA SERRIN"), TEXT("SAEL VAREK"), TEXT("IVO REN")})
	{
		TestTrue(FString::Printf(TEXT("A new player learns of %s"), Known), Told.Contains(Known));
	}
	// Revealed by the chapter itself, at its own time.
	for (const TCHAR* Later : {TEXT("convert"), TEXT("remember"), TEXT("signal"), TEXT("failsafe"), TEXT("Cathedral"), TEXT("Nysa"), TEXT("407"), TEXT("million"), TEXT("Other Lucian")})
	{
		TestFalse(FString::Printf(TEXT("The opening keeps quiet about '%s'"), Later), Told.Contains(Later));
	}
	// Maya answers this in the first conversation.
	TestFalse(TEXT("How long Lucian was gone stays Maya's line"), Told.Contains(TEXT("Seventeen")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAHOpeningStoryNarratorTest, "AshesOfHeaven.Story.OpeningNarrator", EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)
bool FAHOpeningStoryNarratorTest::RunTest(const FString& Parameters)
{
	const TConstArrayView<FAHStoryScene> Scenes = AHOpeningStory::GetScenes();
	for (int32 Index = 0; Index < Scenes.Num(); ++Index)
	{
		const FAHStoryScene& Scene = Scenes[Index];
		const bool bTwo = Scene.Second[0] != 0;
		for (int32 Line = 0; Line < (bTwo ? 2 : 1); ++Line)
		{
			const TCHAR* const Words = Line == 0 ? Scene.First : Scene.Second;
			const USoundWave* Voice = Cast<USoundWave>(AHLevelOneNarrative::FindRecording(TEXT("NARRATOR"), Words));
			if (!TestNotNull(FString::Printf(TEXT("The narrator reads '%s'"), Words), Voice))
			{
				continue;
			}
			// She finishes before the next words appear, and before the picture is gone.
			const float Begins = Line == 0 ? AHOpeningStory::GetFirstAt(Scene.Picture) : Scene.SecondAt;
			const float Until = Line == 0 && bTwo ? Scene.SecondAt - 0.15f : Scene.Length - 0.5f;
			TestTrue(FString::Printf(TEXT("There is time for '%s': %.2f s from %.2f to %.2f"), Words, Voice->GetDuration(), Begins, Until), Begins + Voice->GetDuration() <= Until);
			TestFalse(FString::Printf(TEXT("'%s' is said once"), Words), Voice->bLooping);
			TestNotNull(FString::Printf(TEXT("'%s' is on the dialogue bus"), Words), Voice->GetSoundSubmix());
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAHOpeningStoryPicturesTest, "AshesOfHeaven.Story.OpeningPictures", EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)
bool FAHOpeningStoryPicturesTest::RunTest(const FString& Parameters)
{
	FAHStoryFrame Frame;
	const TConstArrayView<FAHStoryScene> Scenes = AHOpeningStory::GetScenes();
	for (const FVector2f& Size : {FVector2f(1920.0f, 1080.0f), FVector2f(1440.0f, 1080.0f), FVector2f(2520.0f, 1080.0f)})
	{
		Frame.Size = Size;
		for (int32 Scene = 0; Scene < Scenes.Num(); ++Scene)
		{
			for (int32 Step = 0; Step <= 12; ++Step)
			{
				const float Local = Scenes[Scene].Length * static_cast<float>(Step) / 12.001f;
				AHStoryPainter::Paint(Frame, Scene, Local, TEXT("SPACE   NEXT"), TEXT("ESC   SKIP STORY"));
				const FString Where = FString::Printf(TEXT("scene %d at %.1f s, %.0f wide"), Scene, Local, Size.X);
				// Phones address the vertices of one draw with sixteen bits.
				TestTrue(FString::Printf(TEXT("Not too many vertices in %s"), *Where), Frame.Vertices.Num() < 65535);
				TestEqual(FString::Printf(TEXT("Whole triangles in %s"), *Where), Frame.Indices.Num() % 3, 0);
				bool bIndices = true;
				for (const uint32 Index : Frame.Indices) bIndices &= Index < static_cast<uint32>(Frame.Vertices.Num());
				TestTrue(FString::Printf(TEXT("Every corner exists in %s"), *Where), bIndices);
				bool bFinite = true;
				for (const FAHStoryVertex& Vertex : Frame.Vertices)
				{
					bFinite &= FMath::IsFinite(Vertex.At.X) && FMath::IsFinite(Vertex.At.Y) && FMath::IsFinite(Vertex.Color.A);
				}
				for (const FAHStoryLayer& Sheet : Frame.Layers)
				{
					bFinite &= Sheet.Indices.Num() > 0 && Sheet.Indices.Num() % 3 == 0 && Sheet.Vertices.Num() < 65535;
					for (const uint32 Index : Sheet.Indices) bFinite &= Index < static_cast<uint32>(Sheet.Vertices.Num());
					for (const FAHStoryVertex& Vertex : Sheet.Vertices) bFinite &= FMath::IsFinite(Vertex.At.X) && FMath::IsFinite(Vertex.At.Y) && FMath::IsFinite(Vertex.Color.A);
				}
				TestTrue(FString::Printf(TEXT("Every corner is a place in %s"), *Where), bFinite);
				const bool bRendered = Scenes[Scene].Picture == EAHStoryPicture::Colony || Scenes[Scene].Picture == EAHStoryPicture::Network;
				bool bCovered = Frame.Layers.Num() > 0 && Frame.Layers[0].Vertices.Num() == 4;
				if (bCovered)
				{
					const FVector2f Corner = Frame.Layers[0].Vertices[0].At;
					const FVector2f Opposite = Frame.Layers[0].Vertices[2].At;
					bCovered = Corner.X <= 0.5f && Corner.Y <= 0.5f && Opposite.X >= Size.X - 0.5f && Opposite.Y >= Size.Y - 0.5f;
				}
				TestEqual(FString::Printf(TEXT("A rendered picture fills the screen where there is one in %s"), *Where), bCovered, bRendered);

				bool bSkip = false;
				bool bInside = true;
				bool bHints = true;
				for (const FAHStoryText& Text : Frame.Texts)
				{
					bSkip |= Text.Value.Contains(TEXT("SKIP")) && Text.Color.A > 0.5f;
					// Both hints end at their position, so a click just left of it is a click on them.
					const FVector2f OnIt(Text.At.X - 8.0f, Text.At.Y + 8.0f);
					if (Text.Value.Contains(TEXT("SKIP"))) bHints &= AHStoryPainter::IsOnSkip(Size, OnIt);
					if (Text.Value.Contains(TEXT("NEXT"))) bHints &= !AHStoryPainter::IsOnSkip(Size, OnIt);
					bInside &= Text.At.X > 0.0f && Text.At.X <= Size.X && Text.At.Y > 0.0f && Text.At.Y < Size.Y;
				}
				TestTrue(FString::Printf(TEXT("The way out is always shown in %s"), *Where), bSkip);
				TestTrue(FString::Printf(TEXT("A click on a hint does what it says in %s"), *Where), bHints);
				TestTrue(FString::Printf(TEXT("All words start on the screen in %s"), *Where), bInside);
			}
			// The people have scenes of their own, AHStoryShotTests.cpp looks at those.
			if (AHOpeningStory::IsFilmed(Scenes[Scene].Picture) && FString(AHOpeningStory::GetShot(Scenes[Scene].Picture)).IsEmpty())
			{
				for (int32 Step = 0; Step <= 20; ++Step)
				{
					FVector Location = FVector::ZeroVector;
					FRotator Rotation = FRotator::ZeroRotator;
					AHOpeningStory::GetCamera(Scenes[Scene].Picture, Scenes[Scene].Length * static_cast<float>(Step) / 20.0f, Scenes[Scene].Length, Location, Rotation);
					TestFalse(TEXT("The camera is somewhere"), Location.ContainsNaN() || Rotation.ContainsNaN());
					// Street level is fifty centimetres below zero.
					TestTrue(TEXT("The camera stays above the street and inside District Nine"),
						Location.Z > -30.0 && Location.Z < 600.0 && Location.X > -2400.0 && Location.X < 1500.0 && FMath::Abs(Location.Y) < 600.0);
				}
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAHOpeningStoryHoldsDialogueTest, "AshesOfHeaven.Story.OpeningHoldsDialogue", EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)
bool FAHOpeningStoryHoldsDialogueTest::RunTest(const FString& Parameters)
{
	UGameInstance* GameInstance = NewObject<UGameInstance>(GEngine);
	GameInstance->InitializeStandalone();
	UWorld* World = GameInstance->GetWorld();
	UAHDialogueSubsystem* Dialogue = World ? World->GetSubsystem<UAHDialogueSubsystem>() : nullptr;
	TestNotNull(TEXT("Dialogue subsystem exists"), Dialogue);
	if (Dialogue)
	{
		// The timer manager runs once a frame, and a new timer only counts from the second one.
		const auto Pass = [World](float Seconds)
		{
			for (int32 Step = 0; Step < 4; ++Step)
			{
				++GFrameCounter;
				World->GetTimerManager().Tick(Seconds * 0.25f);
			}
		};
		TArray<FAHDialogueLine> Lines;
		Lines.SetNum(2);
		Lines[0].Subtitle = FText::FromString(TEXT("First line"));
		Lines[0].Duration = 2.0f;
		Lines[1].Subtitle = FText::FromString(TEXT("Second line"));
		Lines[1].Duration = 2.0f;
		Dialogue->StartSequence(TEXT("Test_Held"), Lines, false);
		Dialogue->SetHeld(true);
		Pass(60.0f);
		TestTrue(TEXT("A held sequence does not run out"), Dialogue->HasActiveDialogue());
		TestEqual(TEXT("It has not moved on"), Dialogue->GetCurrentSubtitle().ToString(), FString(TEXT("First line")));
		Dialogue->SetHeld(false);
		TestEqual(TEXT("The line that was cut off is spoken again"), Dialogue->GetCurrentSubtitle().ToString(), FString(TEXT("First line")));
		Pass(4.0f);
		TestEqual(TEXT("Then the sequence goes on"), Dialogue->GetCurrentSubtitle().ToString(), FString(TEXT("Second line")));
		Dialogue->SkipCurrentSequence();

		// The level can start its dialogue while the story is already on the screen.
		Dialogue->SetHeld(true);
		Dialogue->StartSequence(TEXT("Test_HeldFromTheStart"), Lines, false);
		TestTrue(TEXT("The sequence owns the channel"), Dialogue->HasActiveDialogue());
		TestTrue(TEXT("Nothing is said yet"), Dialogue->GetCurrentSubtitle().IsEmpty());
		Dialogue->SetHeld(false);
		TestEqual(TEXT("Its first line comes once it may"), Dialogue->GetCurrentSubtitle().ToString(), FString(TEXT("First line")));
		Dialogue->SkipCurrentSequence();
		TestFalse(TEXT("Skipping leaves nothing waiting"), Dialogue->HasActiveDialogue());
	}
	if (World)
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
	}
	GameInstance->Shutdown();
	return true;
}

#endif
