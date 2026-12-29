#include "Gameplay/Game/AHCombatPlayerController.h"
#include "AshesOfHeaven.h"
#include "Gameplay/AI/AHCombatAIController.h"
#include "Gameplay/Characters/AHCombatPlayerCharacter.h"
#include "Gameplay/Characters/AHVeilPilgrimCharacter.h"
#include "Gameplay/Checkpoints/AHCheckpointSubsystem.h"
#include "Gameplay/Chapter/AHCampaignLevels.h"
#include "Gameplay/Chapter/AHChapterSubsystem.h"
#include "Gameplay/Chapter/AHLevelOneNarrative.h"
#include "Gameplay/Combat/AHInventoryComponent.h"
#include "Gameplay/Combat/AHCombatComponent.h"
#include "Gameplay/Combat/AHCombatantCharacter.h"
#include "Gameplay/Combat/AHHealthComponent.h"
#include "Gameplay/Encounters/AHCombatEncounter.h"
#include "Gameplay/Level/AHChapterOneDirector.h"
#include "Gameplay/Objectives/AHObjectiveSubsystem.h"
#include "Gameplay/UI/AHCombatHUD.h"
#include "Gameplay/UI/AHEndSceneWidget.h"
#include "Gameplay/UI/AHHUDRootWidget.h"
#include "Gameplay/UI/AHLevelWidget.h"
#include "Gameplay/UI/AHOpeningStoryWidget.h"
#include "Gameplay/Audio/AHAudioSubsystem.h"
#include "Gameplay/Chapter/AHDialogueSubsystem.h"
#include "Gameplay/Story/AHOpeningStory.h"
#include "Gameplay/Story/AHStoryStage.h"
#include "Gameplay/Weapons/AHWeaponBase.h"
#include "Gameplay/Vehicles/AHManticoreVehicle.h"
#include "Gameplay/Map/AHTacticalMapSubsystem.h"
#include "Gameplay/UI/AHFieldMapWidget.h"
#include "Gameplay/UI/AHGameMenuWidget.h"
#include "Platform/AHMobileControlsWidget.h"
#include "Platform/AHPlatformSaveSubsystem.h"
#include "Blueprint/UserWidget.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StreamableManager.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "EngineUtils.h"

namespace
{
	/** What the level shows first when it has been opened again within the same session. */
	enum class EAHAfterReload : uint8
	{
		FrontEnd,
		/** "NEW EXPEDITION" begins with the story. */
		Story,
		/** A checkpoint goes on where it was taken. */
		Game
	};
	EAHAfterReload GAHAfterReload = EAHAfterReload::FrontEnd;
}

void AAHCombatPlayerController::ContinueAfterReload()
{
	GAHAfterReload = EAHAfterReload::Game;
}

AAHCombatPlayerController::AAHCombatPlayerController()
{
}

void AAHCombatPlayerController::BeginPlay()
{
	Super::BeginPlay();
#if !UE_BUILD_SHIPPING
	if (!GIsEditor)
	{
		// The engine writes its warnings in red across the picture. They are in the log as well.
		GAreScreenMessagesEnabled = false;
	}
#endif
	if (UAHMobileControlsWidget* Mobile = Cast<UAHMobileControlsWidget>(MobileControlsWidget))
	{
		Mobile->OnActionPressed.AddDynamic(this, &AAHCombatPlayerController::HandleMobilePressed);
		Mobile->OnActionReleased.AddDynamic(this, &AAHCombatPlayerController::HandleMobileReleased);
		Mobile->OnVehicleAxesChanged.AddDynamic(this, &AAHCombatPlayerController::HandleMobileVehicleAxes);
	}
	if (UAHObjectiveSubsystem* Objectives = GetWorld()->GetSubsystem<UAHObjectiveSubsystem>())
	{
		BindObjectiveEvents(Objectives);
	}
	if (UAHChapterSubsystem* Chapter = GetGameInstance() ? GetGameInstance()->GetSubsystem<UAHChapterSubsystem>() : nullptr)
	{
		LastStage = Chapter->GetStage();
		Chapter->OnStageChanged.AddUniqueDynamic(this, &AAHCombatPlayerController::HandleChapterStageChanged);
	}
	MaybeOpenFrontEndMenu();
}

void AAHCombatPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	if (InputComponent)
	{
		FInputKeyBinding& EscapeBinding = InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &AAHCombatPlayerController::TogglePauseMenu);
		EscapeBinding.bExecuteWhenPaused = true;
		EscapeBinding.bConsumeInput = true;
		FInputKeyBinding& StartBinding = InputComponent->BindKey(EKeys::Gamepad_Special_Right, IE_Pressed, this, &AAHCombatPlayerController::TogglePauseMenu);
		StartBinding.bExecuteWhenPaused = true;
		// Once open, the map holds the keyboard and closes itself.
		InputComponent->BindKey(EKeys::M, IE_Pressed, this, &AAHCombatPlayerController::ToggleFieldMap);
		InputComponent->BindKey(EKeys::Gamepad_Special_Left, IE_Pressed, this, &AAHCombatPlayerController::ToggleFieldMap);
	}
}

void AAHCombatPlayerController::MaybeOpenFrontEndMenu()
{
	// The front end is a real product surface, never a test surface: automation,
	// commandlets and evidence captures must keep booting straight into the field.
	if (GIsAutomationTesting || IsRunningCommandlet() || !IsLocalPlayerController())
	{
		return;
	}
	const EAHAfterReload After = GAHAfterReload;
	GAHAfterReload = EAHAfterReload::FrontEnd;
	if (After == EAHAfterReload::Game)
	{
		// The viewport outlives the level and would go on ignoring the keys, as the last scene had it.
		SetShowMouseCursor(false);
		SetInputMode(FInputModeGameOnly());
		UE_LOG(LogAshesOfHeaven, Display, TEXT("[Story] back in the level after a reload"));
		return;
	}
	// -LevelOneAutoplay implies -NoFrontEnd. The front end opens paused and waits for input,
	// and an unattended run has none, so leaving it up parks the world paused forever: no
	// timers, no dialogue, no autoplay, and a packaged E2E that looks like a hang.
	if (FParse::Param(FCommandLine::Get(), TEXT("NoFrontEnd")) ||
		FParse::Param(FCommandLine::Get(), TEXT("LevelOneAutoplay")) ||
		FCString::Strifind(FCommandLine::Get(), TEXT("-ArtTarget=")) != nullptr)
	{
		return;
	}
	if (After == EAHAfterReload::Story)
	{
		PlayOpeningStory();
		return;
	}

	FString MenuCapture;
	const bool bHasCapture = FParse::Value(FCommandLine::Get(), TEXT("MenuCapture="), MenuCapture);
	if (bHasCapture && MenuCapture.Equals(TEXT("Opening"), ESearchCase::IgnoreCase))
	{
		PlayOpeningStory();
		return;
	}
	if (bHasCapture && MenuCapture.Equals(TEXT("Endings"), ESearchCase::IgnoreCase))
	{
		// -EndingOnly=<level> plays that one alone.
		CapturedEnd = 0;
		LastCapturedEnd = AHEndScenes::GetLevelScenes().Num() + 1;
		int32 Only = 0;
		if (FParse::Value(FCommandLine::Get(), TEXT("EndingOnly="), Only) && Only > 0)
		{
			CapturedEnd = LastCapturedEnd = Only - 1;
		}
		PrepareStage();
		return;
	}
	if (bHasCapture && MenuCapture.Equals(TEXT("Pause"), ESearchCase::IgnoreCase))
	{
		OpenGameMenu(EAHMenuMode::Pause);
		return;
	}
	OpenGameMenu(EAHMenuMode::FrontEnd);
	if (bHasCapture && GameMenu)
	{
		if (MenuCapture.Equals(TEXT("Controls"), ESearchCase::IgnoreCase))
		{
			GameMenu->ShowPage(EAHMenuPage::Controls);
		}
		else if (MenuCapture.Equals(TEXT("Options"), ESearchCase::IgnoreCase))
		{
			GameMenu->ShowPage(EAHMenuPage::Options);
		}
	}
}

void AAHCombatPlayerController::ToggleFieldMap()
{
	if (FieldMap)
	{
		CloseFieldMap();
		return;
	}
	AAHCombatHUD* HUD = GetCombatHUD();
	const UAHTacticalMapSubsystem* Map = GetWorld()->GetSubsystem<UAHTacticalMapSubsystem>();
	if (IsGameMenuOpen() || EndScene || !HUD || !HUD->IsGameplayPresentationVisible() || !Map || !Map->IsMapReady())
	{
		return;
	}
	FieldMap = CreateWidget<UAHFieldMapWidget>(this, UAHFieldMapWidget::StaticClass());
	if (!FieldMap)
	{
		return;
	}
	FieldMap->AddToViewport(110);
	HUD->SetHiddenForMenu(true);
	SetPause(true);
	SetShowMouseCursor(true);
	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(FieldMap->TakeWidget());
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
	UE_LOG(LogAshesOfHeaven, Display, TEXT("[Map] opened"));
}

void AAHCombatPlayerController::CloseFieldMap()
{
	if (!FieldMap)
	{
		return;
	}
	FieldMap->RemoveFromParent();
	FieldMap = nullptr;
	if (AAHCombatHUD* HUD = GetCombatHUD())
	{
		HUD->SetHiddenForMenu(false);
	}
	SetPause(false);
	SetShowMouseCursor(false);
	SetInputMode(FInputModeGameOnly());
	UE_LOG(LogAshesOfHeaven, Display, TEXT("[Map] closed"));
}

void AAHCombatPlayerController::PlayOpeningStory()
{
	if (OpeningStory)
	{
		return;
	}
	CloseFieldMap();
	CloseEndScene();
	OpeningStory = CreateWidget<UAHOpeningStoryWidget>(this, UAHOpeningStoryWidget::StaticClass());
	if (!OpeningStory)
	{
		return;
	}
	OpeningStory->AddToViewport(115);
	StoryScene = INDEX_NONE;
	StoryPhotographs = 0;
	NarratedLines = 0;
	Narration.Reset();
	for (const FAHStoryScene& Told : AHOpeningStory::GetScenes())
	{
		for (const TCHAR* Words : {Told.First, Told.Second})
		{
			Narration.Add(Words[0] != 0 ? AHLevelOneNarrative::FindRecording(TEXT("NARRATOR"), Words) : nullptr);
		}
	}
	PrepareStage();
#if !UE_BUILD_SHIPPING
	// -OpeningScene=<number> begins with that one, to look at it without waiting for the others.
	int32 First = 0;
	if (FParse::Value(FCommandLine::Get(), TEXT("OpeningScene="), First))
	{
		for (StoryPhotographs = 0; StoryPhotographs < First - 1; ++StoryPhotographs)
		{
			OpeningStory->NextScene();
		}
	}
#endif

	// The world runs on, so that fire and smoke move in the filmed scenes. Only the dialogue waits.
	HoldDialogue(true);
	SpawnStoryCamera(FVector::ZeroVector, FRotator::ZeroRotator, 74.0f);
	SetShowMouseCursor(false);
	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(OpeningStory->TakeWidget());
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
	TickOpeningStory(0.0f);
	UE_LOG(LogAshesOfHeaven, Display, TEXT("[Story] opening started scenes=%d seconds=%.1f"), AHOpeningStory::GetScenes().Num(), AHOpeningStory::GetLength());
}

void AAHCombatPlayerController::SpawnStoryCamera(const FVector& Location, const FRotator& Rotation, float FieldOfView)
{
	if (!StoryCamera)
	{
		FActorSpawnParameters Parameters;
		Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Parameters.ObjectFlags |= RF_Transient;
		StoryCamera = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform(Rotation, Location), Parameters);
	}
	if (StoryCamera)
	{
		StoryCamera->GetCameraComponent()->SetConstraintAspectRatio(false);
		StoryCamera->GetCameraComponent()->SetFieldOfView(FieldOfView);
	}
}

void AAHCombatPlayerController::PrepareStage()
{
	if (!StageAssets.IsValid())
	{
		StageAssets = UAssetManager::GetStreamableManager().RequestAsyncLoad(AHStoryShots::GetAssetPaths());
	}
}

void AAHCombatPlayerController::OpenStage(const TCHAR* Shot, float Length)
{
	CloseStage();
	StoryStage = AAHStoryStage::Open(*GetWorld(), Shot, Length);
	SetLevelDrawn(StoryStage != nullptr);
	if (!StoryStage)
	{
		return;
	}
	SpawnStoryCamera(FVector::ZeroVector, FRotator::ZeroRotator, 40.0f);
	TickStage(0.0f, 0.0f);
	if (PlayerCameraManager)
	{
		PlayerCameraManager->SetGameCameraCutThisFrame();
	}
}

void AAHCombatPlayerController::TickStage(float Time, float DeltaSeconds)
{
	if (!StoryStage || !StoryCamera)
	{
		return;
	}
	StoryStage->Advance(Time, DeltaSeconds);
	StoryStage->Film(*StoryCamera);
	if (GetViewTarget() != StoryCamera.Get())
	{
		SetViewTarget(StoryCamera.Get());
	}
	if (PlayerCameraManager && GetWorld()->IsPaused())
	{
		// Nobody else moves the camera in the pause.
		PlayerCameraManager->UpdateCamera(DeltaSeconds);
	}
}

void AAHCombatPlayerController::CloseStage()
{
	if (StoryStage)
	{
		StoryStage->Destroy();
		StoryStage = nullptr;
	}
	if (StoryCamera)
	{
		StoryCamera->GetCameraComponent()->PostProcessSettings = FPostProcessSettings();
	}
}

void AAHCombatPlayerController::HoldDialogue(bool bHeld) const
{
	if (UAHDialogueSubsystem* Dialogue = GetWorld() ? GetWorld()->GetSubsystem<UAHDialogueSubsystem>() : nullptr)
	{
		Dialogue->SetHeld(bHeld);
	}
}

void AAHCombatPlayerController::SetLevelDrawn(bool bDrawn) const
{
	if (UGameViewportClient* GameViewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
	{
		GameViewport->bDisableWorldRendering = !bDrawn;
	}
}

void AAHCombatPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// The viewport outlives the level, so it must not stay switched off.
	if (OpeningStory || EndScene || Backdrop)
	{
		SetLevelDrawn(true);
	}
	if (UAHChapterSubsystem* Chapter = GetGameInstance() ? GetGameInstance()->GetSubsystem<UAHChapterSubsystem>() : nullptr)
	{
		Chapter->OnStageChanged.RemoveDynamic(this, &AAHCombatPlayerController::HandleChapterStageChanged);
	}
	Super::EndPlay(EndPlayReason);
}

void AAHCombatPlayerController::TickOpeningStory(float DeltaSeconds)
{
	if (!OpeningStory)
	{
		return;
	}
	// A frame spent loading must not swallow a line of text.
	OpeningStory->Advance(FMath::Min(DeltaSeconds, 0.5f));
	if (OpeningStory->IsFinished())
	{
		CloseOpeningStory();
		return;
	}
	// Both can be created after the story began.
	if (AAHCombatHUD* HUD = GetCombatHUD())
	{
		HUD->SetHiddenForMenu(true);
	}
	if (MobileControlsWidget)
	{
		MobileControlsWidget->SetRenderOpacity(0.0f);
	}

	const int32 Scene = OpeningStory->GetScene();
	const FAHStoryScene& Now = AHOpeningStory::GetScenes()[Scene];
	const bool bNewScene = Scene != StoryScene;
	const TCHAR* const Shot = AHOpeningStory::GetShot(Now.Picture);
	const bool bStaged = Shot[0] != 0;
	if (bNewScene && StoryStage)
	{
		CloseStage();
	}
	if (bStaged && !bNewScene)
	{
		TickStage(OpeningStory->GetSceneTime(), FMath::Min(DeltaSeconds, 0.5f));
	}
	else if (StoryCamera && !bStaged && AHOpeningStory::IsFilmed(Now.Picture))
	{
		FVector Location;
		FRotator Rotation;
		AHOpeningStory::GetCamera(Now.Picture, OpeningStory->GetSceneTime(), Now.Length, Location, Rotation);
		StoryCamera->SetActorLocationAndRotation(Location, Rotation);
		StoryCamera->GetCameraComponent()->SetFieldOfView(74.0f);
	}
	if (StoryCamera && GetViewTarget() != StoryCamera.Get())
	{
		// Possessing the pawn takes the view back, and that can happen after the story began.
		SetViewTarget(StoryCamera.Get());
	}
	if (bNewScene)
	{
		StoryScene = Scene;
		StopNarrator();
		NarratedLines = 0;
		if (bStaged)
		{
			OpenStage(Shot, Now.Length);
		}
		else
		{
			SetLevelDrawn(AHOpeningStory::IsFilmed(Now.Picture));
		}
		if (PlayerCameraManager)
		{
			PlayerCameraManager->SetGameCameraCutThisFrame();
		}
		if (UAHAudioSubsystem* Audio = GetWorld()->GetSubsystem<UAHAudioSubsystem>())
		{
			Audio->PlayEnvironment(FName(Now.Ambience));
			if (Now.Picture == EAHStoryPicture::Fall)
			{
				Audio->PlayUICue(EAHAudioCue::Grenade, 1.0f, 0.82f);
			}
		}
		UE_LOG(LogAshesOfHeaven, Display, TEXT("[Story] scene=%d heading=%s"), Scene, Now.Heading);
	}
	TickNarrator(Scene, OpeningStory->GetSceneTime());

#if !UE_BUILD_SHIPPING
	static const bool bPhotograph = FCString::Strifind(FCommandLine::Get(), TEXT("-MenuCapture=Opening")) != nullptr;
	const float Moment = Now.Picture == EAHStoryPicture::Fall ? 2.95f : Now.Length * 0.70f;
	if (bPhotograph && StoryPhotographs <= Scene && OpeningStory->GetSceneTime() >= Moment)
	{
		StoryPhotographs = Scene + 1;
		FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(), FString::Printf(TEXT("Opening_%d.png"), Scene + 1)), true, false);
	}
#endif
}

void AAHCombatPlayerController::TickNarrator(int32 Scene, float SceneTime)
{
	const FAHStoryScene& Now = AHOpeningStory::GetScenes()[Scene];
	if (NarratedLines > 1 || SceneTime < (NarratedLines == 0 ? AHOpeningStory::GetFirstAt(Now.Picture) : Now.SecondAt))
	{
		return;
	}
	const int32 Entry = Scene * 2 + NarratedLines++;
	USoundBase* Recording = Narration.IsValidIndex(Entry) ? Narration[Entry].Get() : nullptr;
	if (!Recording)
	{
		return;
	}
	StopNarrator();
	Narrator = UGameplayStatics::SpawnSound2D(this, Recording, 1.0f, 1.0f, 0.0f, nullptr, false, true);
	UE_LOG(LogAshesOfHeaven, Display, TEXT("[Story] narrator scene=%d line=%d at=%.1f seconds=%.1f playing=%s"), Scene, NarratedLines, SceneTime,
		Recording->GetDuration(), Narrator && Narrator->IsPlaying() ? TEXT("true") : TEXT("false"));
}

void AAHCombatPlayerController::StopNarrator()
{
	if (IsValid(Narrator))
	{
		Narrator->FadeOut(0.12f, 0.0f);
	}
	Narrator = nullptr;
}

void AAHCombatPlayerController::CloseOpeningStory()
{
	if (!OpeningStory)
	{
		return;
	}
	StopNarrator();
	Narration.Reset();
	UE_LOG(LogAshesOfHeaven, Display, TEXT("[Story] opening finished skipped=%s"), OpeningStory->WasSkipped() ? TEXT("true") : TEXT("false"));
	OpeningStory->RemoveFromParent();
	OpeningStory = nullptr;
	CloseStage();
	StageAssets.Reset();
	SetLevelDrawn(true);
	if (GetPawn())
	{
		SetViewTarget(GetPawn());
		if (PlayerCameraManager)
		{
			PlayerCameraManager->SetGameCameraCutThisFrame();
		}
	}
	if (StoryCamera)
	{
		StoryCamera->Destroy();
		StoryCamera = nullptr;
	}
	if (AAHCombatHUD* HUD = GetCombatHUD())
	{
		HUD->SetHiddenForMenu(false);
	}
	if (MobileControlsWidget)
	{
		MobileControlsWidget->SetRenderOpacity(1.0f);
	}
	SetShowMouseCursor(false);
	SetInputMode(FInputModeGameOnly());
	if (UAHAudioSubsystem* Audio = GetWorld()->GetSubsystem<UAHAudioSubsystem>())
	{
		Audio->PlayStageEnvironment();
	}
	HoldDialogue(false);
}

bool AAHCombatPlayerController::AreEndScenesWanted() const
{
	if (GIsAutomationTesting || IsRunningCommandlet() || !IsLocalPlayerController()
		|| FParse::Param(FCommandLine::Get(), TEXT("LevelOneAutoplay"))
		|| FCString::Strifind(FCommandLine::Get(), TEXT("-ArtTarget=")) != nullptr)
	{
		return false;
	}
	return !FParse::Param(FCommandLine::Get(), TEXT("NoFrontEnd")) || FParse::Param(FCommandLine::Get(), TEXT("EndScenes"));
}

void AAHCombatPlayerController::HandleChapterStageChanged(EAHChapterStage Stage)
{
	const int32 Ended = AHCampaignLevels::FindEnded(LastStage, Stage);
	LastStage = Stage;
	if (Backdrop && Stage == EAHChapterStage::ChapterComplete && MobileControlsWidget)
	{
		MobileControlsWidget->SetRenderOpacity(1.0f);
	}
	const AAHCombatHUD* HUD = GetCombatHUD();
	const UAHLevelWidget* Shown = HUD ? HUD->GetLevelWidget() : nullptr;
	if (Ended == INDEX_NONE || !Shown || IsEndScenePlaying() || Backdrop || OpeningStory || IsGameMenuOpen() || !AreEndScenesWanted())
	{
		return;
	}
	// A checkpoint that is being loaded also moves the stage on, but nobody has played that level here.
	const FAHLevelBanner& Banner = Shown->GetBanner();
	if (Banner.GetLevel() != Ended || Banner.GetLevelSeconds() < AHEndScenes::PlayedSeconds)
	{
		return;
	}
	const UAHChapterSubsystem* Chapter = GetGameInstance()->GetSubsystem<UAHChapterSubsystem>();
	PendingEnd = Ended;
	PendingEndSeconds = AHEndScenes::WaitSeconds;
	PendingFinished = Banner.GetWholeSeconds();
	PendingCountdown = Chapter && Chapter->GetCountdownSeconds() > 0.0f ? Chapter->GetCountdownSeconds() : -1.0f;
	ShownEnds |= 1u << Ended;
	PrepareStage();
	// What is said in the next level is said when it is there.
	HoldDialogue(true);
}

void AAHCombatPlayerController::PlayLevelEnd(int32 Level, float FinishedSeconds, float CountdownSeconds)
{
	const TConstArrayView<FAHEndScene> Scenes = AHEndScenes::GetLevelScenes();
	if (!Scenes.IsValidIndex(Level))
	{
		return;
	}
	FAHEndView View;
	View.Picture = Scenes[Level].Picture;
	View.Level = Level;
	View.Length = Scenes[Level].Length;
	View.Time = -AHEndScenes::LeadSeconds;
	View.FinishedSeconds = FinishedSeconds;
	View.CountdownSeconds = CountdownSeconds;
	if (!StartEndScene(View))
	{
		HoldDialogue(false);
		return;
	}
	// Nothing in the next level moves, shoots or counts down until the player is back.
	SetPause(true);
	if (UAHAudioSubsystem* Audio = GetWorld()->GetSubsystem<UAHAudioSubsystem>())
	{
		Audio->PlayUICue(EAHAudioCue::Objective, 0.7f, 1.5f);
	}
	UE_LOG(LogAshesOfHeaven, Display, TEXT("[Story] level end started level=%d"), Level + 1);
}

bool AAHCombatPlayerController::StartEndScene(const FAHEndView& View)
{
	EndScene = CreateWidget<UAHEndSceneWidget>(this, UAHEndSceneWidget::StaticClass());
	if (!EndScene)
	{
		return false;
	}
	EndScene->Begin(View);
	bEndLeft = false;
	EndScene->AddToViewport(115);
	if (AAHCombatHUD* HUD = GetCombatHUD())
	{
		HUD->SetHiddenForMenu(true);
	}
	if (MobileControlsWidget)
	{
		MobileControlsWidget->SetRenderOpacity(0.0f);
	}
	// A trigger that is let go during the scene is never heard of here.
	FlushPressedKeys();
	if (AAHCombatPlayerCharacter* Soldier = Cast<AAHCombatPlayerCharacter>(GetPawn()))
	{
		Soldier->StopFire();
		Soldier->StopADS();
		Soldier->StopSprint();
	}
	SetShowMouseCursor(false);
	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(EndScene->TakeWidget());
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
	return true;
}

void AAHCombatPlayerController::TickEndScene(float DeltaSeconds)
{
	if (const UAHChapterSubsystem* Chapter = GetGameInstance() ? GetGameInstance()->GetSubsystem<UAHChapterSubsystem>() : nullptr)
	{
		// A save can put the chapter somewhere else without a word.
		LastStage = Chapter->GetStage();
	}
	if (IsGameMenuOpen() || FieldMap)
	{
		return;
	}
	// A frame spent loading must not swallow a sentence.
	const float Step = FMath::Clamp(DeltaSeconds, 0.0f, 0.5f);
	if (Backdrop)
	{
		Backdrop->Advance(Step);
		if (AAHCombatHUD* HUD = GetCombatHUD())
		{
			HUD->HideFieldInstruments();
		}
		if (LastStage == EAHChapterStage::ChapterComplete && Backdrop->GetView().Picture == EAHEndPicture::LastLight && !ShouldUseTouchControls())
		{
			Backdrop->SetHint(TEXT("ESC   MENU"));
		}
	}
	if (PendingEnd != INDEX_NONE)
	{
		PendingEndSeconds -= Step;
		if (PendingEndSeconds > 0.0f)
		{
			return;
		}
		const int32 Level = PendingEnd;
		PendingEnd = INDEX_NONE;
		PlayLevelEnd(Level, PendingFinished, PendingCountdown);
		return;
	}
	if (!EndScene)
	{
		return;
	}

	const float Before = EndScene->GetView().Time;
	EndScene->Advance(Step);
	const FAHEndView View = EndScene->GetView();
	const auto Passes = [Before, &View](float Moment) { return Before < Moment && View.Time >= Moment; };
	UAHAudioSubsystem* Audio = GetWorld()->GetSubsystem<UAHAudioSubsystem>();
	if (View.Picture == EAHEndPicture::Fallen)
	{
		TickFall();
		if (Audio && Passes(0.95f))
		{
			Audio->PlayUICue(EAHAudioCue::Impact, 0.9f, 0.6f);
		}
#if !UE_BUILD_SHIPPING
		static const bool bPhotographFall = FParse::Param(FCommandLine::Get(), TEXT("PhotographFall"));
		if (bPhotographFall && (Passes(0.55f) || Passes(2.6f)))
		{
			FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(), FString::Printf(TEXT("Fall_%d.png"), View.Time < 2.0f ? 1 : 2)), true, false);
		}
#endif
		if (EndScene->IsOver() && !bReloading)
		{
			// The scene stays, black, until the level is gone.
			bReloading = true;
			FinishDeathRestart();
		}
		return;
	}

	if (Passes(0.0f))
	{
		// The game has faded to black; now the scene takes its place.
		OpenStage(AHEndScenes::GetShot(View.Picture), View.Length);
	}
	else if (!EndScene->IsOver())
	{
		TickStage(View.Time, Step);
	}
	const TConstArrayView<FAHEndScene> Scenes = AHEndScenes::GetLevelScenes();
	const float LoudAt = Scenes.IsValidIndex(View.Level) ? Scenes[View.Level].LoudAt : 0.0f;
	if (Audio && LoudAt > 0.0f && Passes(LoudAt) && !EndScene->IsOver())
	{
		Audio->PlayUICue(EAHAudioCue::Grenade, 0.8f, 0.62f);
	}
	if (EndScene->IsOver() && !bEndLeft)
	{
		// A key can end it between two frames, so what was so in the last one does not tell.
		bEndLeft = true;
		if (View.Level == Scenes.Num() - 1)
		{
			// The planet is seen from the fleet from here on; the level does not come back.
			CloseEndScene();
			ShowBackdrop(EAHEndPicture::LastLight);
			return;
		}
		LeaveStage();
	}
	if (EndScene->IsGone())
	{
		CloseEndScene();
	}
}

void AAHCombatPlayerController::LeaveStage()
{
	SetLevelDrawn(true);
	if (!StoryStage)
	{
		return;
	}
	CloseStage();
	if (GetPawn())
	{
		SetViewTarget(GetPawn());
	}
	if (StoryCamera)
	{
		StoryCamera->Destroy();
		StoryCamera = nullptr;
	}
	if (PlayerCameraManager)
	{
		PlayerCameraManager->SetGameCameraCutThisFrame();
		if (GetWorld()->IsPaused())
		{
			PlayerCameraManager->UpdateCamera(0.0f);
		}
	}
}

void AAHCombatPlayerController::CloseEndScene()
{
	const bool bWaited = PendingEnd != INDEX_NONE;
	PendingEnd = INDEX_NONE;
	if (EndScene)
	{
		UE_LOG(LogAshesOfHeaven, Display, TEXT("[Story] level end finished level=%d"), EndScene->GetView().Level + 1);
		EndScene->RemoveFromParent();
		EndScene = nullptr;
		LeaveStage();
		StageAssets.Reset();
		SetLevelDrawn(!Backdrop);
		if (AAHCombatHUD* HUD = GetCombatHUD())
		{
			HUD->SetHiddenForMenu(false);
		}
		if (MobileControlsWidget)
		{
			MobileControlsWidget->SetRenderOpacity(1.0f);
		}
		SetPause(false);
		SetShowMouseCursor(false);
		SetInputMode(FInputModeGameOnly());
		HoldDialogue(false);
	}
	else if (bWaited)
	{
		HoldDialogue(false);
	}
}

void AAHCombatPlayerController::ShowBackdrop(EAHEndPicture Picture)
{
	if (Backdrop)
	{
		Backdrop->RemoveFromParent();
	}
	Backdrop = CreateWidget<UAHEndSceneWidget>(this, UAHEndSceneWidget::StaticClass());
	if (!Backdrop)
	{
		return;
	}
	FAHEndView View;
	View.Picture = Picture;
	// It stays until the level is opened again.
	View.Length = 86400.0f;
	Backdrop->Begin(View);
	// Under the subtitles, the title and the last card.
	Backdrop->AddToViewport(97);
	SetLevelDrawn(false);
	if (AAHCombatHUD* HUD = GetCombatHUD(); HUD && HUD->GetRootWidget())
	{
		HUD->GetRootWidget()->SetGameplayPresentationVisible(false, false);
	}
	if (MobileControlsWidget)
	{
		MobileControlsWidget->SetRenderOpacity(0.0f);
	}
	if (APawn* Seen = GetPawn())
	{
		// Nobody walks or shoots around unseen behind the picture.
		Seen->DisableInput(this);
		Seen->SetCanBeDamaged(false);
	}
	UE_LOG(LogAshesOfHeaven, Display, TEXT("[Story] backdrop=%s"), Picture == EAHEndPicture::LastLight ? TEXT("LastLight") : TEXT("Transmission"));
}

void AAHCombatPlayerController::ShowTransmission()
{
	if (AreEndScenesWanted() && !EndScene && !Backdrop)
	{
		CloseEndScene();
		ShowBackdrop(EAHEndPicture::Transmission);
	}
}

bool AAHCombatPlayerController::PlayFall()
{
	// Whoever dies in a vehicle, or while the chapter ends, only gets the reload.
	AAHCombatPlayerCharacter* Soldier = Cast<AAHCombatPlayerCharacter>(GetPawn());
	if (!Soldier || !PlayerCameraManager || EndScene || Backdrop || OpeningStory || !AreEndScenesWanted())
	{
		return false;
	}
	CloseFieldMap();
	PendingEnd = INDEX_NONE;
	FallFrom = PlayerCameraManager->GetCameraLocation();
	FallView = PlayerCameraManager->GetCameraRotation();

	FCollisionQueryParams Query(SCENE_QUERY_STAT(AHPlayerFall), false, Soldier);
	FHitResult Ground;
	const bool bGround = GetWorld()->LineTraceSingleByChannel(Ground, FallFrom, FallFrom - FVector(0.0, 0.0, 400.0), ECC_Visibility, Query);
	// The head comes to rest on the ground, not in it.
	constexpr float Head = 20.0f;
	FallDrop = FMath::Max(0.0f, (bGround ? static_cast<float>(Ground.Distance) : 165.0f) - Head);
	const FVector Right = FRotationMatrix(FRotator(0.0, FallView.Yaw, 0.0)).GetUnitAxis(EAxis::Y);
	const FVector Low = FallFrom - FVector(0.0, 0.0, static_cast<double>(FallDrop) * 0.8);
	const auto RoomTo = [&](float Side)
	{
		FHitResult Wall;
		return GetWorld()->LineTraceSingleByChannel(Wall, Low, Low + Right * static_cast<double>(Side) * 70.0, ECC_Visibility, Query)
			? static_cast<float>(Wall.Distance) : 70.0f;
	};
	const float RoomRight = RoomTo(1.0f);
	const float RoomLeft = RoomTo(-1.0f);
	FallSide = FMath::IsNearlyEqual(RoomRight, RoomLeft, 1.0f) ? (FMath::RandBool() ? 1.0f : -1.0f) : (RoomRight > RoomLeft ? 1.0f : -1.0f);
	FallRoom = FMath::Clamp((FMath::Max(RoomRight, RoomLeft) - 18.0f) / 34.0f, 0.0f, 1.0f);

	const UAHChapterSubsystem* Chapter = GetGameInstance() ? GetGameInstance()->GetSubsystem<UAHChapterSubsystem>() : nullptr;
	FAHEndView View;
	View.Picture = EAHEndPicture::Fallen;
	View.Level = Chapter ? AHCampaignLevels::FindLevel(Chapter->GetStage()) : INDEX_NONE;
	View.Length = AHEndScenes::FallenSeconds;
	if (!StartEndScene(View))
	{
		return false;
	}
	HoldDialogue(true);
	SpawnStoryCamera(FallFrom, FallView, PlayerCameraManager->GetFOVAngle());
	// The world runs on. The own body and the weapon were made to be seen from inside only.
	TArray<AActor*> Carried;
	Soldier->GetAttachedActors(Carried, true, true);
	Carried.Add(Soldier);
	for (AActor* Part : Carried)
	{
		Part->SetActorHiddenInGame(true);
	}
	TickFall();
	UE_LOG(LogAshesOfHeaven, Display, TEXT("[Story] fall started level=%d drop=%.0f side=%.0f room=%.2f"), View.Level + 1, FallDrop, FallSide, FallRoom);
	return true;
}

void AAHCombatPlayerController::TickFall()
{
	if (!StoryCamera || !EndScene)
	{
		return;
	}
	const float Local = FMath::Min(EndScene->GetView().Time, AHEndScenes::FallenSeconds);
	FVector Offset = FVector::ZeroVector;
	FRotator Turn = FRotator::ZeroRotator;
	AHEndScenes::GetFall(Local, FallSide, FallDrop, Offset, Turn);
	Offset.Y *= static_cast<double>(FallRoom);
	const FRotator Heading(0.0, FallView.Yaw, 0.0);
	// Whatever the player was looking up or down at is out of sight once the head is on the ground.
	const float Level = 1.0f - FMath::SmoothStep(0.0f, 1.0f, Local);
	const double Pitch = FRotator::NormalizeAxis(FallView.Pitch) * static_cast<double>(Level);
	StoryCamera->SetActorLocationAndRotation(FallFrom + Heading.RotateVector(Offset),
		FRotator(Pitch + Turn.Pitch, FallView.Yaw + Turn.Yaw, Turn.Roll));
	if (GetViewTarget() != StoryCamera.Get())
	{
		SetViewTarget(StoryCamera.Get());
	}
}

void AAHCombatPlayerController::TickEndingsCapture()
{
#if !UE_BUILD_SHIPPING
	const int32 Levels = AHEndScenes::GetLevelScenes().Num();
	if (CapturedEnd == INDEX_NONE || CapturedEnd > LastCapturedEnd || !GetCombatHUD())
	{
		return;
	}
	if (!EndScene && !Backdrop)
	{
		PlayLevelEnd(CapturedEnd, 254.0f, 187.0f);
		EndPhotographs = 0;
		return;
	}
	if (!EndScene && CapturedEnd < Levels)
	{
		// The last level's scene has already made way for the picture behind the last words.
		CapturedEnd = Levels;
		EndPhotographs = 0;
	}
	// Parts of its length at which a scene is photographed; -EndingAt=0.2,0.5,0.8 asks for others.
	static const TArray<float> Moments = []()
	{
		FString Asked = TEXT("0.30,0.74");
		FParse::Value(FCommandLine::Get(), TEXT("EndingAt="), Asked, false);
		TArray<FString> Parts;
		Asked.ParseIntoArray(Parts, TEXT(","));
		TArray<float> Result;
		for (const FString& Part : Parts)
		{
			Result.Add(FMath::Clamp(FCString::Atof(*Part), 0.02f, 0.95f));
		}
		return Result;
	}();
	const UAHEndSceneWidget* Shown = EndScene ? EndScene.Get() : Backdrop.Get();
	const FAHEndView& View = Shown->GetView();
	const int32 Wanted = EndScene ? Moments.Num() : 1;
	const float Moment = View.Picture == EAHEndPicture::LastLight ? 6.5f : View.Picture == EAHEndPicture::Transmission ? 2.6f
		: Moments.IsValidIndex(EndPhotographs) ? View.Length * Moments[EndPhotographs] : 0.0f;
	if (EndPhotographs < Wanted && View.Time >= Moment && !Shown->IsOver())
	{
		++EndPhotographs;
		FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(), FString::Printf(TEXT("Ending_%d_%d.png"), CapturedEnd + 1, EndPhotographs)), true, false);
		return;
	}
	if (EndPhotographs < Wanted || (EndScene ? !EndScene->IsOver() : View.Time < Moment + 1.0f))
	{
		return;
	}
	EndPhotographs = 0;
	++CapturedEnd;
	if (EndScene)
	{
		CloseEndScene();
	}
	if (CapturedEnd > LastCapturedEnd)
	{
		UE_LOG(LogAshesOfHeaven, Display, TEXT("[Story] endings finished"));
	}
	else if (CapturedEnd == Levels + 1)
	{
		ShowBackdrop(EAHEndPicture::Transmission);
	}
#endif
}

void AAHCombatPlayerController::OpenGameMenu(EAHMenuMode MenuMode)
{
	if (EndScene)
	{
		// Any key ends the scene, and the menu is there again a moment later.
		return;
	}
	CloseOpeningStory();
	CloseFieldMap();
	if (GameMenu)
	{
		GameMenu->RemoveFromParent();
		GameMenu = nullptr;
	}
	GameMenu = CreateWidget<UAHGameMenuWidget>(this, UAHGameMenuWidget::StaticClass(), TEXT("GameMenu"));
	if (!GameMenu)
	{
		return;
	}
	GameMenu->InitializeMenu(MenuMode);
	GameMenu->AddToViewport(120);
	if (AAHCombatHUD* HUD = GetCombatHUD())
	{
		HUD->SetHiddenForMenu(true);
	}
	SetPause(true);
	SetShowMouseCursor(true);
	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(GameMenu->TakeWidget());
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
	UE_LOG(LogAshesOfHeaven, Display, TEXT("[Menu] opened mode=%s"),
		MenuMode == EAHMenuMode::FrontEnd ? TEXT("FrontEnd") : TEXT("Pause"));
}

void AAHCombatPlayerController::CloseGameMenu()
{
	if (!GameMenu)
	{
		return;
	}
	GameMenu->RemoveFromParent();
	GameMenu = nullptr;
	if (AAHCombatHUD* HUD = GetCombatHUD())
	{
		HUD->SetHiddenForMenu(false);
	}
	SetPause(false);
	SetShowMouseCursor(false);
	SetInputMode(FInputModeGameOnly());
	UE_LOG(LogAshesOfHeaven, Display, TEXT("[Menu] closed"));
}

bool AAHCombatPlayerController::IsGameMenuOpen() const
{
	return GameMenu != nullptr && GameMenu->IsInViewport();
}

void AAHCombatPlayerController::TogglePauseMenu()
{
	if (IsGameMenuOpen())
	{
		// The front end never closes on ESC alone; the field starts on an explicit choice.
		if (GameMenu->GetMode() == EAHMenuMode::Pause)
		{
			CloseGameMenu();
		}
		return;
	}
	OpenGameMenu(EAHMenuMode::Pause);
}

void AAHCombatPlayerController::MenuStartNewGame()
{
	UAHPlatformSaveSubsystem* Save = GetGameInstance() ? GetGameInstance()->GetSubsystem<UAHPlatformSaveSubsystem>() : nullptr;
	const bool bHadSave = Save && Save->HasSave();
	if (bHadSave)
	{
		Save->ResetProgress();
		GAHAfterReload = EAHAfterReload::Story;
		CloseGameMenu();
		UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this)));
		return;
	}
	CloseGameMenu();
	PlayOpeningStory();
}

void AAHCombatPlayerController::MenuExitGame()
{
	UE_LOG(LogAshesOfHeaven, Display, TEXT("[Menu] exit requested"));
	ConsoleCommand(TEXT("quit"));
}

void AAHCombatPlayerController::MenuAction(const FString& ActionName)
{
	if (ActionName.Equals(TEXT("OpenPause"), ESearchCase::IgnoreCase))
	{
		OpenGameMenu(EAHMenuMode::Pause);
		return;
	}
	if (ActionName.Equals(TEXT("OpenFrontEnd"), ESearchCase::IgnoreCase))
	{
		OpenGameMenu(EAHMenuMode::FrontEnd);
		return;
	}
	if (GameMenu && !GameMenu->ActivateAction(ActionName))
	{
		UE_LOG(LogAshesOfHeaven, Warning, TEXT("[Menu] unknown action %s"), *ActionName);
	}
}

void AAHCombatPlayerController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	TickOpeningStory(DeltaSeconds);
	TickEndScene(DeltaSeconds);
	TickEndingsCapture();
	UpdatePresentationState();
}

void AAHCombatPlayerController::UpdatePresentationState()
{
	AAHCombatHUD* HUD = GetCombatHUD();
	UAHHUDRootWidget* Root = HUD ? HUD->GetRootWidget() : nullptr;
	AAHCombatPlayerCharacter* Soldier = Cast<AAHCombatPlayerCharacter>(GetPawn());
	AAHManticoreVehicle* Vehicle = Cast<AAHManticoreVehicle>(GetPawn());
	AAHChapterOneDirector* Director = Cast<AAHChapterOneDirector>(UGameplayStatics::GetActorOfClass(GetWorld(), AAHChapterOneDirector::StaticClass()));
	const bool bOpening = Director && Director->IsOpeningPresentationActive();
	if (Root && (Root != BoundPresentationRoot || bOpening != bOpeningPresentationState))
	{
		BoundPresentationRoot = Root;
		bOpeningPresentationState = bOpening;
		Root->SetGameplayPresentationVisible(!bOpening);
		if (Soldier)
		{
			Soldier->SetFirstPersonPresentationVisible(!bOpening);
		}
		SetIgnoreMoveInput(bOpening);
		SetIgnoreLookInput(bOpening);
	}
	if (!Root || bOpening)
	{
		return;
	}
	if (Vehicle)
	{
		Root->SetCrosshairState(false, 0.0f, false, false, false, true);
		return;
	}
	if (Soldier)
	{
		AAHWeaponBase* Weapon = Soldier->GetInventoryComponent() ? Soldier->GetInventoryComponent()->GetCurrentWeapon() : nullptr;
		const bool bADS = Soldier->IsAimingDownSights();
		const float Spread = Weapon ? (bADS ? Weapon->ADSSpreadDegrees : Weapon->HipSpreadDegrees) : 0.0f;
		const bool bInteraction = Soldier->GetInteractionComponent() && Soldier->GetInteractionComponent()->GetCurrentTarget() != nullptr;
		Root->SetCrosshairState(bADS, Spread, false, false, bInteraction, false);
	}
}

void AAHCombatPlayerController::BindObjectiveEvents(UAHObjectiveSubsystem* Objectives)
{
	if (!Objectives)
	{
		return;
	}
	Objectives->OnObjectiveChanged.AddDynamic(this, &AAHCombatPlayerController::HandleObjectiveChanged);
	Objectives->OnMissionComplete.AddDynamic(this, &AAHCombatPlayerController::HandleMissionComplete);
	HandleObjectiveChanged(Objectives->GetCurrentObjective().DisplayText, Objectives->GetCurrentObjectiveIndex(), Objectives->GetObjectiveCount());
}

void AAHCombatPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	if (AAHCombatHUD* HUD = GetCombatHUD())
	{
		HUD->SetPossessedPawn(InPawn);
	}
	if (AAHCombatPlayerCharacter* Soldier = Cast<AAHCombatPlayerCharacter>(InPawn))
	{
		Soldier->OnCombatantDeath.AddUniqueDynamic(this, &AAHCombatPlayerController::HandlePlayerDeath);
		Soldier->OnDamageFeedback.AddUniqueDynamic(this, &AAHCombatPlayerController::HandleDamageFeedback);
		Soldier->OnWeaponShot.RemoveAll(this);
		Soldier->OnWeaponShot.AddUObject(this, &AAHCombatPlayerController::HandleWeaponShot);
	}
}

AAHCombatHUD* AAHCombatPlayerController::GetCombatHUD() const
{
	return Cast<AAHCombatHUD>(GetHUD());
}

void AAHCombatPlayerController::HandleMobilePressed(EAHMobileTouchAction Action)
{
	if (AAHManticoreVehicle* Vehicle = Cast<AAHManticoreVehicle>(GetPawn()))
	{
		switch (Action)
		{
		case EAHMobileTouchAction::Fire: Vehicle->FireMountedWeapon(); break;
		case EAHMobileTouchAction::VehicleAccelerate: Vehicle->SetMobileThrottle(1.0f); break;
		case EAHMobileTouchAction::VehicleBrake: Vehicle->SetMobileThrottle(-1.0f); break;
		case EAHMobileTouchAction::VehicleExit: Vehicle->ExitVehicle(); break;
		case EAHMobileTouchAction::VehicleSwitchSeat: Vehicle->FireMountedWeapon(); break;
		default: break;
		}
		return;
	}

	AAHCombatPlayerCharacter* Soldier = Cast<AAHCombatPlayerCharacter>(GetPawn());
	if (!Soldier)
	{
		return;
	}
	switch (Action)
	{
	case EAHMobileTouchAction::Fire: Soldier->StartFire(); break;
	case EAHMobileTouchAction::ADS: Soldier->StartADS(); break;
	case EAHMobileTouchAction::Jump: Soldier->DoJumpStart(); break;
	case EAHMobileTouchAction::Crouch: Soldier->StartCrouch(); break;
	case EAHMobileTouchAction::Reload: Soldier->Reload(); break;
	case EAHMobileTouchAction::Interact: Soldier->Interact(); break;
	case EAHMobileTouchAction::Grenade: Soldier->ThrowGrenade(); break;
	case EAHMobileTouchAction::Melee: Soldier->Melee(); break;
	case EAHMobileTouchAction::Sprint: Soldier->StartSprint(); break;
	case EAHMobileTouchAction::WeaponNext: Soldier->NextWeapon(); break;
	case EAHMobileTouchAction::WeaponPrevious: Soldier->PreviousWeapon(); break;
	default: break;
	}
}

void AAHCombatPlayerController::HandleMobileReleased(EAHMobileTouchAction Action)
{
	if (AAHManticoreVehicle* Vehicle = Cast<AAHManticoreVehicle>(GetPawn()))
	{
		if (Action == EAHMobileTouchAction::VehicleAccelerate || Action == EAHMobileTouchAction::VehicleBrake)
		{
			Vehicle->SetMobileThrottle(0.0f);
		}
		return;
	}

	AAHCombatPlayerCharacter* Soldier = Cast<AAHCombatPlayerCharacter>(GetPawn());
	if (!Soldier)
	{
		return;
	}
	switch (Action)
	{
	case EAHMobileTouchAction::Fire: Soldier->StopFire(); break;
	case EAHMobileTouchAction::ADS: Soldier->StopADS(); break;
	case EAHMobileTouchAction::Jump: Soldier->DoJumpEnd(); break;
	case EAHMobileTouchAction::Crouch: Soldier->StopCrouch(); break;
	case EAHMobileTouchAction::Sprint: Soldier->StopSprint(); break;
	default: break;
	}
}

void AAHCombatPlayerController::HandleMobileVehicleAxes(float Steering, float Camera)
{
	if (AAHManticoreVehicle* Vehicle = Cast<AAHManticoreVehicle>(GetPawn()))
	{
		Vehicle->SetMobileSteering(Steering);
		AddYawInput(Camera);
	}
}

void AAHCombatPlayerController::HandlePlayerDeath()
{
	#if !UE_BUILD_SHIPPING
	UE_LOG(LogAshesOfHeaven, Warning, TEXT("[Phase3.2][Player] death restart_scheduled=true"));
	#endif
	if (!PlayFall())
	{
		GetWorldTimerManager().SetTimer(DeathRestartTimer, this, &AAHCombatPlayerController::FinishDeathRestart, 1.35f, false);
	}
}

void AAHCombatPlayerController::FinishDeathRestart()
{
	#if !UE_BUILD_SHIPPING
	UE_LOG(LogAshesOfHeaven, Display, TEXT("[Phase3.2][Player] death_restart_execute"));
	#endif
	if (UAHCheckpointSubsystem* Checkpoints = GetWorld()->GetSubsystem<UAHCheckpointSubsystem>())
	{
		Checkpoints->ReloadLatestCheckpoint();
	}
}

void AAHCombatPlayerController::HandleDamageFeedback(float Damage, bool bHeadshot, bool bArmorHit, bool bArmorBroken, float DirectionAngle)
{
	if (bGodMode)
	{
		return;
	}
	if (AAHCombatHUD* HUD = GetCombatHUD())
	{
		HUD->ShowDamageFeedback(bArmorBroken || bArmorHit, DirectionAngle);
	}
}

void AAHCombatPlayerController::HandleWeaponShot(const FHitResult& Hit, EAHShotResult Result)
{
	// Only a live enemy confirms. This used to fire for walls and corpses too, which taught the
	// player to ignore it.
	if (Result != EAHShotResult::NoTarget)
	{
		if (AAHCombatHUD* HUD = GetCombatHUD())
		{
			HUD->ShowHitMarker(Result == EAHShotResult::Headshot, Result == EAHShotResult::Kill);
		}
	}
	if (bInfiniteAmmo)
	{
		if (AAHCombatPlayerCharacter* Soldier = Cast<AAHCombatPlayerCharacter>(GetPawn()))
		{
			if (Soldier->GetInventoryComponent() && Soldier->GetInventoryComponent()->GetCurrentWeapon())
			{
				Soldier->GetInventoryComponent()->GetCurrentWeapon()->AddReserveAmmo(1);
			}
		}
	}
}

void AAHCombatPlayerController::HandleObjectiveChanged(FText Objective, int32 Index, int32 Count)
{
	#if !UE_BUILD_SHIPPING
	UE_LOG(LogAshesOfHeaven, Display, TEXT("[Phase3.2][HUD] objective index=%d/%d text=%s"), Index, Count, *Objective.ToString());
	#endif
	if (AAHCombatHUD* HUD = GetCombatHUD())
	{
		if (HUD->IsMissionCompleteDisplayed())
		{
			HUD->HideMissionComplete();
		}
		HUD->SetObjective(Objective, Index, Count);
	}
}

void AAHCombatPlayerController::HandleMissionComplete()
{
	if (UAHChapterSubsystem* Chapter = GetWorld() && GetWorld()->GetGameInstance()
		? GetWorld()->GetGameInstance()->GetSubsystem<UAHChapterSubsystem>()
		: nullptr)
	{
		if (!Chapter->IsChapterComplete())
		{
			UE_LOG(LogAshesOfHeaven, Warning, TEXT("[Phase4.4][HUD] ignored objective completion before ChapterComplete stage=%s objective=%d"),
				*UEnum::GetValueAsString(Chapter->GetStage()), Chapter->GetState().ObjectiveIndex);
			if (AAHCombatHUD* HUD = GetCombatHUD())
			{
				HUD->HideMissionComplete();
			}
			return;
		}
	}
	#if !UE_BUILD_SHIPPING
	UE_LOG(LogAshesOfHeaven, Display, TEXT("[Phase4.4][HUD] mission_complete_display stage=ChapterComplete"));
	#endif
	if (AAHCombatHUD* HUD = GetCombatHUD())
	{
		HUD->ShowMissionComplete();
	}
}

void AAHCombatPlayerController::SetGodMode(bool bEnabled)
{
	bGodMode = bEnabled;
	if (AAHCombatPlayerCharacter* Soldier = Cast<AAHCombatPlayerCharacter>(GetPawn()))
	{
		Soldier->SetGodMode(bEnabled);
	}
}

void AAHCombatPlayerController::SetInfiniteAmmo(bool bEnabled)
{
	bInfiniteAmmo = bEnabled;
}

void AAHCombatPlayerController::ReloadCheckpoint()
{
	if (UAHCheckpointSubsystem* Checkpoints = GetWorld()->GetSubsystem<UAHCheckpointSubsystem>())
	{
		Checkpoints->ReloadLatestCheckpoint();
	}
}

void AAHCombatPlayerController::RestartEncounter()
{
	ReloadCheckpoint();
}

void AAHCombatPlayerController::ChapterKillPlayer()
{
	if (GetPawn())
	{
		UGameplayStatics::ApplyDamage(GetPawn(), 99999.0f, this, this, nullptr);
	}
}

void AAHCombatPlayerController::KillAllEnemies()
{
	for (TActorIterator<AAHCombatantCharacter> It(GetWorld()); It; ++It)
	{
		if (It->GetFaction() == EAHFaction::Veil && !It->IsCombatantDead())
		{
			UGameplayStatics::ApplyDamage(*It, 99999.0f, this, this, nullptr);
		}
	}
}

void AAHCombatPlayerController::AIDebug()
{
	for (TActorIterator<AAHCombatAIController> It(GetWorld()); It; ++It)
	{
		It->DebugDrawAI();
	}
}

void AAHCombatPlayerController::ObjectiveDebug()
{
	if (UAHObjectiveSubsystem* Objectives = GetWorld()->GetSubsystem<UAHObjectiveSubsystem>())
	{
		Objectives->DebugAdvanceObjective();
	}
}

void AAHCombatPlayerController::SpawnPilgrim()
{
	if (AAHCombatPlayerCharacter* Soldier = Cast<AAHCombatPlayerCharacter>(GetPawn()))
	{
		GetWorld()->SpawnActor<AAHVeilPilgrimCharacter>(AAHVeilPilgrimCharacter::StaticClass(), Soldier->GetActorLocation() + Soldier->GetActorForwardVector() * 450.0f, Soldier->GetActorRotation());
	}
}

void AAHCombatPlayerController::TeleportToEncounter(int32 EncounterIndex)
{
	TArray<AActor*> Encounters;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), AAHCombatEncounter::StaticClass(), Encounters);
	if (Encounters.IsValidIndex(EncounterIndex - 1))
	{
		if (AAHCombatPlayerCharacter* Soldier = Cast<AAHCombatPlayerCharacter>(GetPawn()))
		{
			Soldier->SetActorLocation(Encounters[EncounterIndex - 1]->GetActorLocation());
		}
	}
}

void AAHCombatPlayerController::ChapterSkipStage(int32 StageIndex)
{
#if !UE_BUILD_SHIPPING
	if (AAHChapterOneDirector* Director = Cast<AAHChapterOneDirector>(UGameplayStatics::GetActorOfClass(GetWorld(), AAHChapterOneDirector::StaticClass())))
	{
		const int32 MaxStage = static_cast<int32>(EAHChapterStage::ChapterComplete);
		Director->DebugSkipToStage(static_cast<EAHChapterStage>(FMath::Clamp(StageIndex, 0, MaxStage)));
	}
#endif
}

void AAHCombatPlayerController::ChapterLoadCheckpoint(FName CheckpointId)
{
#if !UE_BUILD_SHIPPING
	if (AAHChapterOneDirector* Director = Cast<AAHChapterOneDirector>(UGameplayStatics::GetActorOfClass(GetWorld(), AAHChapterOneDirector::StaticClass())))
	{
		Director->DebugLoadCheckpoint(CheckpointId);
	}
#endif
}

void AAHCombatPlayerController::ChapterReset()
{
#if !UE_BUILD_SHIPPING
	if (AAHChapterOneDirector* Director = Cast<AAHChapterOneDirector>(UGameplayStatics::GetActorOfClass(GetWorld(), AAHChapterOneDirector::StaticClass())))
	{
		Director->DebugResetChapter();
	}
#endif
}

void AAHCombatPlayerController::ChapterCompleteEncounter()
{
#if !UE_BUILD_SHIPPING
	if (AAHChapterOneDirector* Director = Cast<AAHChapterOneDirector>(UGameplayStatics::GetActorOfClass(GetWorld(), AAHChapterOneDirector::StaticClass())))
	{
		Director->DebugCompleteCurrentEncounter();
	}
#endif
}

void AAHCombatPlayerController::ChapterSetCountdown(float Seconds)
{
#if !UE_BUILD_SHIPPING
	if (AAHChapterOneDirector* Director = Cast<AAHChapterOneDirector>(UGameplayStatics::GetActorOfClass(GetWorld(), AAHChapterOneDirector::StaticClass())))
	{
		Director->DebugSetCountdown(Seconds);
	}
#endif
}

void AAHCombatPlayerController::ChapterSpawnManticore()
{
#if !UE_BUILD_SHIPPING
	if (AAHChapterOneDirector* Director = Cast<AAHChapterOneDirector>(UGameplayStatics::GetActorOfClass(GetWorld(), AAHChapterOneDirector::StaticClass())))
	{
		Director->DebugSpawnManticore();
	}
#endif
}

void AAHCombatPlayerController::ChapterTeleportCathedral()
{
#if !UE_BUILD_SHIPPING
	if (AAHChapterOneDirector* Director = Cast<AAHChapterOneDirector>(UGameplayStatics::GetActorOfClass(GetWorld(), AAHChapterOneDirector::StaticClass())))
	{
		Director->DebugTeleportToCathedral();
	}
#endif
}

void AAHCombatPlayerController::ChapterTeleportPresent()
{
#if !UE_BUILD_SHIPPING
	if (AAHChapterOneDirector* Director = Cast<AAHChapterOneDirector>(UGameplayStatics::GetActorOfClass(GetWorld(), AAHChapterOneDirector::StaticClass())))
	{
		Director->DebugTeleportToPresentDay();
	}
#endif
}
