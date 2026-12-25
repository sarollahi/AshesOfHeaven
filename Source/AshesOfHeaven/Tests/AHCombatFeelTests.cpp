#include "Misc/AutomationTest.h"

#include "Blueprint/UserWidget.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Gameplay/Combat/AHGameplayTypes.h"
#include "Gameplay/UI/AHHUDRootWidget.h"
#include "Gameplay/UI/AHUIPalette.h"
#include "Gameplay/Weapons/AHViewmodelPose.h"
#include "Platform/AHPlayerPreferences.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace AHCombatFeelSupport
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext
		| EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter;

	/** Rifles are authored with the barrel along the mesh's +Y. */
	FVector BarrelDirection(const AHViewmodel::FPose& Pose)
	{
		return Pose.Rotation.RotateVector(FVector(0.0f, 1.0f, 0.0f));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAHViewmodelPoseTest, "AshesOfHeaven.Combat.Feel.ViewmodelPose", AHCombatFeelSupport::Flags)
bool FAHViewmodelPoseTest::RunTest(const FString& Parameters)
{
	using namespace AHCombatFeelSupport;
	AHViewmodel::FPoseInputs Inputs;
	Inputs.HipOffset = FVector(38.0f, 14.0f, -14.0f);
	Inputs.HipRotation = FRotator(0.0f, -90.0f, 0.0f);
	Inputs.AimRotation = FRotator(0.0f, -90.0f, 0.0f);

	const AHViewmodel::FPose Rest = AHViewmodel::Evaluate(Inputs);
	TestTrue(TEXT("Standing still at the hip is exactly the authored hold"), Rest.Location.Equals(Inputs.HipOffset, 0.001f));
	TestTrue(TEXT("The barrel points forward at rest"), BarrelDirection(Rest).X > 0.99f);

	Inputs.KickAlpha = 1.0f;
	const AHViewmodel::FPose Kicked = AHViewmodel::Evaluate(Inputs);
	TestTrue(TEXT("A shot lifts the muzzle; it used to dip"), BarrelDirection(Kicked).Z > BarrelDirection(Rest).Z + 0.01f);
	TestTrue(TEXT("A shot drives the weapon back"), Kicked.Location.X < Rest.Location.X);
	Inputs.KickAlpha = 0.0f;

	const FVector BoundsOrigin(1.5f, 20.0f, 4.0f);
	const FVector BoundsExtent(3.0f, 40.0f, 9.0f);
	Inputs.AimOffset = AHViewmodel::AimOffsetFromBounds(BoundsOrigin, BoundsExtent, FVector::OneVector, 34.0f, 0.4f);
	Inputs.AimAlpha = 1.0f;
	const AHViewmodel::FPose Aimed = AHViewmodel::Evaluate(Inputs);
	const FVector SightTop = Aimed.Location + Aimed.Rotation.RotateVector(FVector(BoundsOrigin.X, BoundsOrigin.Y, BoundsOrigin.Z + BoundsExtent.Z));
	TestTrue(TEXT("Aiming centres the sights left to right"), FMath::Abs(SightTop.Y) < 0.01f);
	TestTrue(TEXT("Aiming puts the sights just under the centre line"), FMath::Abs(SightTop.Z + 0.4f) < 0.01f);

	TestEqual(TEXT("No reload means no reload pose"), AHViewmodel::ReloadEnvelope(-1.0f), 0.0f);
	TestEqual(TEXT("A reload starts from the hold"), AHViewmodel::ReloadEnvelope(0.0f), 0.0f);
	TestEqual(TEXT("A reload ends in the hold"), AHViewmodel::ReloadEnvelope(1.0f), 0.0f);
	TestTrue(TEXT("The weapon is down in the middle of a reload"), AHViewmodel::ReloadEnvelope(0.5f) > 0.99f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAHAmmoReadoutTest, "AshesOfHeaven.UI.AmmoReadout", AHCombatFeelSupport::Flags)
bool FAHAmmoReadoutTest::RunTest(const FString& Parameters)
{
	FAHAmmoState Ammo;
	Ammo.MagazineCapacity = 36;
	Ammo.Magazine = 36;
	Ammo.Reserve = 180;
	TestTrue(TEXT("Full magazine is quiet"), UAHHUDRootWidget::ClassifyAmmo(Ammo, false) == EAHAmmoReadout::Ready);
	Ammo.Magazine = 10;
	TestTrue(TEXT("Above a quarter is quiet"), UAHHUDRootWidget::ClassifyAmmo(Ammo, false) == EAHAmmoReadout::Ready);
	Ammo.Magazine = 9;
	TestTrue(TEXT("A quarter left warns"), UAHHUDRootWidget::ClassifyAmmo(Ammo, false) == EAHAmmoReadout::Low);
	Ammo.Magazine = 0;
	TestTrue(TEXT("Empty with reserve asks for a reload"), UAHHUDRootWidget::ClassifyAmmo(Ammo, false) == EAHAmmoReadout::Empty);
	TestTrue(TEXT("Reloading wins over empty"), UAHHUDRootWidget::ClassifyAmmo(Ammo, true) == EAHAmmoReadout::Reloading);
	Ammo.Reserve = 0;
	TestTrue(TEXT("Nothing anywhere says so"), UAHHUDRootWidget::ClassifyAmmo(Ammo, false) == EAHAmmoReadout::Dry);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAHReticleTest, "AshesOfHeaven.UI.ReticleIsCentredAndConfirmsHits", AHCombatFeelSupport::Flags)
bool FAHReticleTest::RunTest(const FString& Parameters)
{
	UGameInstance* GameInstance = NewObject<UGameInstance>(GEngine);
	GameInstance->AddToRoot();
	GameInstance->InitializeStandalone(FName(TEXT("AHReticleWorld")));
	UClass* HUDClass = LoadClass<UAHHUDRootWidget>(nullptr, TEXT("/Game/Ashes/UI/HUD/WBP_HUD_Root.WBP_HUD_Root_C"));
	UAHHUDRootWidget* Root = HUDClass ? CreateWidget<UAHHUDRootWidget>(GameInstance, HUDClass) : nullptr;
	if (TestNotNull(TEXT("Authored HUD can be created"), Root))
	{
		const TSharedRef<SWidget> BuiltHUD = Root->TakeWidget();
		UWidget* Crosshair = Root->GetWidgetFromName(TEXT("CrosshairWidget"));
		const UCanvasPanelSlot* CrosshairSlot = Crosshair ? Cast<UCanvasPanelSlot>(Crosshair->Slot) : nullptr;
		if (TestNotNull(TEXT("Crosshair sits on the HUD canvas"), CrosshairSlot))
		{
			// The marks are authored around the widget's own origin, so the origin has to be the
			// middle of the screen, where the shot trace goes.
			TestEqual(TEXT("Crosshair origin is centred horizontally"), CrosshairSlot->GetOffsets().Left, 0.0f);
			TestEqual(TEXT("Crosshair origin is centred vertically"), CrosshairSlot->GetOffsets().Top, 0.0f);
		}

		TestFalse(TEXT("No marker before a hit"), Root->IsHitMarkerVisible());
		Root->ShowHitMarker(false);
		TestTrue(TEXT("A hit shows the marker"), Root->IsHitMarkerVisible());
		// The controller refreshes the reticle every frame, and that used to hide the marker.
		Root->SetCrosshairState(false, 1.0f, false, false, false, false);
		TestTrue(TEXT("The marker survives the next reticle refresh"), Root->IsHitMarkerVisible());
	}
	GameInstance->Shutdown();
	GameInstance->RemoveFromRoot();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAHPaletteTest, "AshesOfHeaven.UI.PaletteMatchesHUDTarget", AHCombatFeelSupport::Flags)
bool FAHPaletteTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("Ink"), AHUIPalette::Ink.ToFColorSRGB() == FColor(0x0D, 0x11, 0x14));
	TestTrue(TEXT("Bone"), AHUIPalette::Bone.ToFColorSRGB() == FColor(0xD8, 0xD1, 0xBF));
	TestTrue(TEXT("Amber"), AHUIPalette::Amber.ToFColorSRGB() == FColor(0xC2, 0x8A, 0x4B));
	TestTrue(TEXT("Cool"), AHUIPalette::Cool.ToFColorSRGB() == FColor(0x8F, 0xA1, 0xA3));
	TestTrue(TEXT("Alert"), AHUIPalette::Alert.ToFColorSRGB() == FColor(0xB4, 0x5F, 0x52));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAHPlayerPreferencesTest, "AshesOfHeaven.Settings.PlayerPreferences", AHCombatFeelSupport::Flags)
bool FAHPlayerPreferencesTest::RunTest(const FString& Parameters)
{
	using namespace AHPlayerPreferences;
	const float OriginalSensitivity = GetLookSensitivity();
	const float OriginalFieldOfView = GetFieldOfView();
	const float OriginalVolume = GetMasterVolume();
	const bool bOriginalReduceFlashes = GetReduceFlashes();

	SetLookSensitivity(1.4f);
	TestEqual(TEXT("Sensitivity reads back"), GetLookSensitivity(), 1.4f);
	SetLookSensitivity(-5.0f);
	TestEqual(TEXT("Sensitivity cannot reach zero or reverse"), GetLookSensitivity(), MinLookSensitivity);
	SetFieldOfView(500.0f);
	TestEqual(TEXT("Field of view is capped"), GetFieldOfView(), MaxFieldOfView);
	SetMasterVolume(-0.1f);
	TestEqual(TEXT("Volume stops at silence"), GetMasterVolume(), 0.0f);
	SetReduceFlashes(true);
	TestTrue(TEXT("Reduce flashes reads back on"), GetReduceFlashes());
	SetReduceFlashes(false);
	TestFalse(TEXT("Reduce flashes reads back off"), GetReduceFlashes());

	SetLookSensitivity(OriginalSensitivity);
	SetFieldOfView(OriginalFieldOfView);
	SetMasterVolume(OriginalVolume);
	SetReduceFlashes(bOriginalReduceFlashes);
	return true;
}

#endif
