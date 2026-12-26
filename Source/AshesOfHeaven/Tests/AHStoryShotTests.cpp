#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Gameplay/Level/AHChapterOneDirector.h"
#include "Gameplay/Story/AHEndScenes.h"
#include "Gameplay/Story/AHOpeningStory.h"
#include "Gameplay/Story/AHStoryShots.h"
#include "Gameplay/Story/AHStoryStage.h"
#include "Misc/AutomationTest.h"

namespace AHStoryShotTest
{
	/** Every filmed scene the game shows, and for how long. */
	TMap<FString, float> GetShown()
	{
		TMap<FString, float> Shown;
		for (const FAHStoryScene& Scene : AHOpeningStory::GetScenes())
		{
			const FString Name(AHOpeningStory::GetShot(Scene.Picture));
			if (!Name.IsEmpty()) Shown.Add(Name, Scene.Length);
		}
		for (const FAHEndScene& Scene : AHEndScenes::GetLevelScenes())
		{
			const FString Name(AHEndScenes::GetShot(Scene.Picture));
			if (!Name.IsEmpty()) Shown.Add(Name, Scene.Length);
		}
		return Shown;
	}

	/** Where a place is in a wide picture; 0 to 1 is inside, X runs to the right and Y down. */
	bool Project(const FVector& Place, const FVector& Location, const FRotator& Rotation, float Lens, FVector2D& Out)
	{
		const FVector Seen = Rotation.UnrotateVector(Place - Location);
		const double Wide = FMath::Tan(FMath::DegreesToRadians(static_cast<double>(Lens) * 0.5));
		Out = FVector2D(0.5 + 0.5 * Seen.Y / FMath::Max(1.0, Seen.X) / Wide, 0.5 - 0.5 * Seen.Z / FMath::Max(1.0, Seen.X) / Wide * 16.0 / 9.0);
		return Seen.X > 40.0;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAHStoryShotScriptTest, "AshesOfHeaven.Story.FilmedScenes", EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)
bool FAHStoryShotScriptTest::RunTest(const FString& Parameters)
{
	TArray<FString> Problems;
	AHStoryShots::Read(TEXT("shot A\nperson Nobody at=0,0,0\nlight at=1,2 cd=x\nmood of=3 at=1\nwhatever a=1\ncamera at=0,0,0 zoom=3"), Problems);
	TestTrue(TEXT("Mistakes in a scene are found"), Problems.Num() >= 6);

	TSet<FString> Names;
	for (const FAHShot& Shot : AHStoryShots::GetAll())
	{
		TestFalse(FString::Printf(TEXT("Only one scene is called %s"), *Shot.Name), Names.Contains(Shot.Name));
		Names.Add(Shot.Name);
	}
	const TMap<FString, float> Shown = AHStoryShotTest::GetShown();
	TestEqual(TEXT("Every scene that was written is shown somewhere"), Names.Num(), Shown.Num());
	TestEqual(TEXT("Six levels and four people have one"), Shown.Num(), 10);
	for (const TPair<FString, float>& Scene : Shown)
	{
		const FAHShot* Shot = AHStoryShots::Find(Scene.Key);
		if (!TestNotNull(FString::Printf(TEXT("There is a scene %s"), *Scene.Key), Shot))
		{
			continue;
		}
		TestTrue(FString::Printf(TEXT("%s has somebody or something in it, and light"), *Shot->Name), Shot->Actors.Num() > 0 && Shot->Lights.Num() > 0);
		TestTrue(FString::Printf(TEXT("%s does not ask for more shadows than a weak card can draw"), *Shot->Name), Shot->Lights.Num() <= 6 && Shot->Actors.Num() <= 8);
		TestTrue(FString::Printf(TEXT("%s follows somebody who is there"), *Shot->Name), Shot->Camera.Follow == INDEX_NONE || Shot->Actors.IsValidIndex(Shot->Camera.Follow));
		for (const FAHShotLight& Light : Shot->Lights)
		{
			TestTrue(FString::Printf(TEXT("A light of %s comes on while it is shown"), *Shot->Name), Light.From < Scene.Value - 0.5f);
		}
		for (const FAHShotMood& Mood : Shot->Moods)
		{
			TestTrue(FString::Printf(TEXT("A face in %s changes while it is shown"), *Shot->Name), Mood.At < Scene.Value - 0.3f);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAHStoryStageTest, "AshesOfHeaven.Story.ScenesAreFilmedInTheLevel", EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)
bool FAHStoryStageTest::RunTest(const FString& Parameters)
{
	UGameInstance* GameInstance = NewObject<UGameInstance>(GEngine);
	GameInstance->InitializeStandalone();
	UWorld* World = GameInstance->GetWorld();
	if (!TestNotNull(TEXT("There is a world"), World))
	{
		return false;
	}
	World->InitializeActorsForPlay(FURL());
	World->SpawnActor<AAHChapterOneDirector>(AAHChapterOneDirector::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator);
	if (AWorldSettings* Settings = World->GetWorldSettings())
	{
		Settings->NotifyBeginPlay();
	}
	World->BeginPlay();

	const auto CountActors = [World](bool bHiddenOnly)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			Count += !bHiddenOnly || It->IsHidden() ? 1 : 0;
		}
		return Count;
	};
	for (const TPair<FString, float>& Scene : AHStoryShotTest::GetShown())
	{
		const FAHShot* Shot = AHStoryShots::Find(Scene.Key);
		if (!Shot)
		{
			continue;
		}
		const int32 Before = CountActors(false);
		const int32 HiddenBefore = CountActors(true);
		AAHStoryStage* Stage = AAHStoryStage::Open(*World, Scene.Key, Scene.Value);
		ACameraActor* Camera = World->SpawnActor<ACameraActor>();
		if (TestNotNull(FString::Printf(TEXT("%s can be shown"), *Scene.Key), Stage) && TestNotNull(TEXT("There is a camera"), Camera))
		{
			for (int32 Step = 0; Step <= 20; ++Step)
			{
				const float Time = Scene.Value * static_cast<float>(Step) / 20.0f;
				Stage->Advance(Time, Step > 0 ? Scene.Value / 20.0f : 0.0f);
				Stage->Film(*Camera);
				const FVector Location = Camera->GetActorLocation();
				const FString Where = FString::Printf(TEXT("%s at %.1f s"), *Scene.Key, Time);
				TestFalse(FString::Printf(TEXT("The camera is somewhere in %s"), *Where), Location.ContainsNaN() || Camera->GetActorRotation().ContainsNaN());
				TestTrue(FString::Printf(TEXT("The camera is inside the level in %s"), *Where), Location.X > -2400.0 && Location.X < 26500.0 && FMath::Abs(Location.Y) < 1500.0);

				// Whoever the scene names first is what it is about.
				const AActor* First = Stage->GetCast(0);
				if (First && Step > 0 && Step < 18)
				{
					const bool bVehicle = Shot->Actors[0].Role == EAHShotRole::Vehicle;
					FVector2D At;
					const bool bAhead = AHStoryShotTest::Project(First->GetActorLocation() + FVector(0.0, 0.0, bVehicle ? 60.0 : 160.0), Location, Camera->GetActorRotation(), Camera->GetCameraComponent()->FieldOfView, At);
					TestTrue(FString::Printf(TEXT("Who it is about is in the picture in %s (%.2f, %.2f)"), *Where, At.X, At.Y), bAhead && At.X > 0.06 && At.X < 0.94 && At.Y > 0.03 && At.Y < 0.95);
				}
			}
		}
		if (Stage) Stage->Destroy();
		if (Camera) Camera->Destroy();
		TestEqual(FString::Printf(TEXT("%s leaves nothing behind"), *Scene.Key), CountActors(false), Before);
		TestEqual(FString::Printf(TEXT("%s gives back what it hid"), *Scene.Key), CountActors(true), HiddenBefore);
	}
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	GameInstance->Shutdown();
	return true;
}

#endif
