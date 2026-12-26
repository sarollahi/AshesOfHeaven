#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "HAL/IConsoleManager.h"
#include "Misc/AutomationTest.h"
#include "Platform/AHPlatformManagerSubsystem.h"

namespace AHStartSettingsTest
{
	TAutoConsoleVariable<int32> First(TEXT("AH.Test.StartSettingFirst"), 7, TEXT("Changed by a test only."));
	TAutoConsoleVariable<int32> Second(TEXT("AH.Test.StartSettingSecond"), 7, TEXT("Changed by a test only."));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAHStartSettingsTest, "AshesOfHeaven.Platform.StartSettings", EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)
bool FAHStartSettingsTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Without the switch nothing is set"), UAHPlatformManagerSubsystem::ApplyStartSettings(TEXT("AshesOfHeaven -vulkan -windowed")), 0);
	TestEqual(TEXT("Every setting that exists is applied"), UAHPlatformManagerSubsystem::ApplyStartSettings(
		TEXT("AshesOfHeaven -vulkan -dpcvars=AH.Test.StartSettingFirst=0,AH.Test.NoSuchSetting=1,AH.Test.StartSettingSecond=2 -log")), 2);
	TestEqual(TEXT("The first setting"), AHStartSettingsTest::First.GetValueOnGameThread(), 0);
	TestEqual(TEXT("The last setting"), AHStartSettingsTest::Second.GetValueOnGameThread(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAHChosenQualityTest, "AshesOfHeaven.Platform.ChosenQualityIsKept", EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)
bool FAHChosenQualityTest::RunTest(const FString& Parameters)
{
	const int32 Before = UAHPlatformManagerSubsystem::GetChosenQuality();
	for (int32 Level = 0; Level < 4; ++Level)
	{
		UAHPlatformManagerSubsystem::SetChosenQuality(Level);
		TestEqual(TEXT("The quality from the menu is remembered"), UAHPlatformManagerSubsystem::GetChosenQuality(), Level);
	}
	UAHPlatformManagerSubsystem::SetChosenQuality(INDEX_NONE);
	TestEqual(TEXT("Without a choice the game decides"), UAHPlatformManagerSubsystem::GetChosenQuality(), static_cast<int32>(INDEX_NONE));
	UAHPlatformManagerSubsystem::SetChosenQuality(Before);
	return true;
}

#endif
