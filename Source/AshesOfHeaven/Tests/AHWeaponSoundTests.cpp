#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Gameplay/Audio/AHAudioSubsystem.h"
#include "Misc/AutomationTest.h"
#include "Sound/SoundBase.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAHWeaponSoundsTest, "AshesOfHeaven.Audio.OnlyTheShotIsAShot", EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)
bool FAHWeaponSoundsTest::RunTest(const FString& Parameters)
{
	// Three of the four oldest sounds of the rifle are copies of its shot.
	TestTrue(TEXT("The shot is a shot"), UAHAudioSubsystem::IsRealSound(FSoftObjectPath(TEXT("/Game/Ashes/Audio/Weapons/M91/SC_M91_Fire.SC_M91_Fire"))));
	for (const TCHAR* Name : {TEXT("Reload"), TEXT("Empty"), TEXT("Impact")})
	{
		const FString Asset = FString::Printf(TEXT("SC_M91_%s.SC_M91_%s"), Name, Name);
		TestFalse(FString::Printf(TEXT("%s: the copy of the shot is not played"), Name), UAHAudioSubsystem::IsRealSound(FSoftObjectPath(TEXT("/Game/Ashes/Audio/Weapons/M91/") + Asset)));
		const FString Path = TEXT("/Game/Ashes/Audio/Cues/") + Asset;
		TestTrue(FString::Printf(TEXT("%s: the cue is played"), Name), UAHAudioSubsystem::IsRealSound(FSoftObjectPath(Path)));
		const USoundBase* Cue = LoadObject<USoundBase>(nullptr, *Path);
		if (TestNotNull(FString::Printf(TEXT("%s: the cue exists"), Name), Cue))
		{
			TestTrue(FString::Printf(TEXT("%s: the cue is short, %.2f s"), Name, Cue->GetDuration()), Cue->GetDuration() > 0.05f && Cue->GetDuration() < 1.3f);
		}
	}
	return true;
}

#endif
