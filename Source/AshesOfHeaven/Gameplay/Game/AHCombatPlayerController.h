#pragma once

#include "CoreMinimal.h"
#include "AshesOfHeavenPlayerController.h"
#include "Gameplay/Chapter/AHChapterTypes.h"
#include "Gameplay/Story/AHEndScenePainter.h"
#include "Platform/AHPlatformTypes.h"
#include "AHCombatPlayerController.generated.h"

class AAHCombatPlayerCharacter;
class AAHCombatHUD;
class UAHHUDRootWidget;
class AAHManticoreVehicle;
class AAHChapterOneDirector;
class UAHObjectiveSubsystem;
class UAHObjectiveHUDDelegateTestReceiver;
class UAHGameMenuWidget;
class UAHFieldMapWidget;
class UAHOpeningStoryWidget;
class UAHEndSceneWidget;
class AAHStoryStage;
struct FStreamableHandle;
class ACameraActor;
class UAudioComponent;
class USoundBase;
enum class EAHMenuMode : uint8;
enum class EAHMobileTouchAction : uint8;
enum class EAHShotResult : uint8;

UCLASS()
class ASHESOFHEAVEN_API AAHCombatPlayerController : public AAshesOfHeavenPlayerController
{
	GENERATED_BODY()

public:
	AAHCombatPlayerController();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnPossess(APawn* InPawn) override;
	virtual void SetupInputComponent() override;

	// --- Game menu (front end at boot, pause menu on ESC) -------------------
	void OpenGameMenu(EAHMenuMode MenuMode);
	void CloseGameMenu();
	void TogglePauseMenu();
	void MenuStartNewGame();
	void MenuExitGame();
	bool IsGameMenuOpen() const;

	/** Opens or closes the full map. The world is paused while it is up. */
	UFUNCTION(Exec)
	void ToggleFieldMap();
	void CloseFieldMap();
	bool IsFieldMapOpen() const { return FieldMap != nullptr; }
	UAHGameMenuWidget* GetGameMenu() const { return GameMenu; }

	/** Tells the story so far before a new game begins. The first spoken line waits for its end. */
	void PlayOpeningStory();
	/** Hands the screen, the camera and the sound back to the game. */
	void CloseOpeningStory();
	bool IsOpeningStoryPlaying() const { return OpeningStory != nullptr; }
	UAHOpeningStoryWidget* GetOpeningStory() const { return OpeningStory; }

	/** A finished level shows its goal being reached, and a dying player falls. Both have the screen. */
	bool IsEndScenePlaying() const { return PendingEnd != INDEX_NONE || EndScene != nullptr; }
	/** This level has had its scene, so no card has to say again that it is over. */
	bool HasShownLevelEnd(int32 Level) const { return Level >= 0 && (ShownEnds & (1u << Level)) != 0; }
	/** The countdown ran out: behind the headline the signal leaves the planet, until the reload. */
	void ShowTransmission();
	/** A level opened again for a checkpoint goes straight on, without the front end. */
	static void ContinueAfterReload();

	/** Console/test entry into the same menu handlers (Primary/Continue/Restart/Controls/Options/Back/Exit). */
	UFUNCTION(Exec)
	void MenuAction(const FString& ActionName);

	UFUNCTION(Exec)
	void SetGodMode(bool bEnabled = true);

	UFUNCTION(Exec)
	void SetInfiniteAmmo(bool bEnabled = true);

	UFUNCTION(Exec)
	void ReloadCheckpoint();

	UFUNCTION(Exec)
	void RestartEncounter();

	UFUNCTION(Exec)
	void KillAllEnemies();

	UFUNCTION(Exec)
	void AIDebug();

	UFUNCTION(Exec)
	void ObjectiveDebug();

	UFUNCTION(Exec)
	void SpawnPilgrim();

	UFUNCTION(Exec)
	void TeleportToEncounter(int32 EncounterIndex = 1);

	UFUNCTION(Exec)
	void ChapterSkipStage(int32 StageIndex = 0);

	UFUNCTION(Exec)
	void ChapterLoadCheckpoint(FName CheckpointId = NAME_None);

	UFUNCTION(Exec)
	void ChapterReset();

	UFUNCTION(Exec)
	void ChapterCompleteEncounter();

	UFUNCTION(Exec)
	void ChapterSetCountdown(float Seconds = 522.0f);

	/** Dies through the same damage as in a fight. */
	UFUNCTION(Exec)
	void ChapterKillPlayer();

	UFUNCTION(Exec)
	void ChapterSpawnManticore();

	UFUNCTION(Exec)
	void ChapterTeleportCathedral();

	UFUNCTION(Exec)
	void ChapterTeleportPresent();

protected:
	UFUNCTION()
	void HandleObjectiveChanged(FText Objective, int32 Index, int32 Count);

	UFUNCTION()
	void HandleMissionComplete();

	UFUNCTION()
	void HandleMobilePressed(EAHMobileTouchAction Action);

	UFUNCTION()
	void HandleMobileReleased(EAHMobileTouchAction Action);

	UFUNCTION()
	void HandleMobileVehicleAxes(float Steering, float Camera);

	UFUNCTION()
	void HandlePlayerDeath();

	UFUNCTION()
	void HandleChapterStageChanged(EAHChapterStage Stage);

	UFUNCTION()
	void HandleDamageFeedback(float Damage, bool bHeadshot, bool bArmorHit, bool bArmorBroken, float DirectionAngle);

	void HandleWeaponShot(const FHitResult& Hit, EAHShotResult Result);
	void FinishDeathRestart();
	void BindObjectiveEvents(UAHObjectiveSubsystem* Objectives);
	void UpdatePresentationState();

	AAHCombatHUD* GetCombatHUD() const;

	friend class UAHObjectiveHUDDelegateTestReceiver;

	void MaybeOpenFrontEndMenu();
	void TickOpeningStory(float DeltaSeconds);
	/** The narrator reads each line of a scene when it appears on the screen. */
	void TickNarrator(int32 Scene, float SceneTime);
	/** The player went on: what she was saying ends as well. */
	void StopNarrator();
	/** Never in a test, an unattended run or an art capture; -EndScenes asks for them without the front end. */
	bool AreEndScenesWanted() const;
	void PlayLevelEnd(int32 Level, float FinishedSeconds, float CountdownSeconds);
	/** The camera falls with the player. False when there is nothing to show, and only the reload is left. */
	bool PlayFall();
	bool StartEndScene(const FAHEndView& View);
	void TickEndScene(float DeltaSeconds);
	void TickFall();
	void CloseEndScene();
	void ShowBackdrop(EAHEndPicture Picture);
	/** -MenuCapture=Endings: plays one after another and photographs each. */
	void TickEndingsCapture();
	void HoldDialogue(bool bHeld) const;
	void SpawnStoryCamera(const FVector& Location, const FRotator& Rotation, float FieldOfView);
	/** Loads the people of the filmed scenes while the game still runs. */
	void PrepareStage();
	/** Films a scene of AHStoryShots in the level. Without one the level is not drawn at all. */
	void OpenStage(const TCHAR* Shot, float Length);
	void TickStage(float Time, float DeltaSeconds);
	/** Everything the scene has put into the level goes, and the camera is an ordinary one again. */
	void CloseStage();
	/** Back from the scene to what the player sees. */
	void LeaveStage();
	/** The drawn scenes hide the level completely; a slow graphics chip need not draw it behind them. */
	void SetLevelDrawn(bool bDrawn) const;

	bool bGodMode = false;
	bool bInfiniteAmmo = false;
	FTimerHandle DeathRestartTimer;
	TWeakObjectPtr<UAHHUDRootWidget> BoundPresentationRoot;
	bool bOpeningPresentationState = false;

	UPROPERTY(Transient)
	TObjectPtr<UAHGameMenuWidget> GameMenu;

	UPROPERTY(Transient)
	TObjectPtr<UAHFieldMapWidget> FieldMap;

	UPROPERTY(Transient)
	TObjectPtr<UAHOpeningStoryWidget> OpeningStory;

	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> StoryCamera;

	/** The scene that is being filmed. */
	UPROPERTY(Transient)
	TObjectPtr<AAHStoryStage> StoryStage;

	/** Keeps the people of the scenes loaded as long as one may still come. */
	TSharedPtr<FStreamableHandle> StageAssets;

	/** The narrator's recordings, two for each scene of the opening; a scene with one line has a null. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USoundBase>> Narration;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Narrator;

	/** Lines of the present scene that she has begun. */
	int32 NarratedLines = 0;

	/** The scene whose sound and camera are set up. */
	int32 StoryScene = INDEX_NONE;
	/** Scenes already photographed by -MenuCapture=Opening. */
	int32 StoryPhotographs = 0;

	/** The end of a level, or of the player. Has the screen and the keys. */
	UPROPERTY(Transient)
	TObjectPtr<UAHEndSceneWidget> EndScene;

	/** The end of the planet, behind the last words of the chapter or the headline of a defeat. */
	UPROPERTY(Transient)
	TObjectPtr<UAHEndSceneWidget> Backdrop;

	EAHChapterStage LastStage = EAHChapterStage::OpeningBlack;
	/** The level that has just ended, while its last moment is still seen. */
	int32 PendingEnd = INDEX_NONE;
	float PendingEndSeconds = 0.0f;
	float PendingFinished = -1.0f;
	float PendingCountdown = -1.0f;
	uint32 ShownEnds = 0;
	/** The scene is over and the camera is back in the game. */
	bool bEndLeft = false;
	bool bReloading = false;

	FVector FallFrom = FVector::ZeroVector;
	FRotator FallView = FRotator::ZeroRotator;
	float FallSide = 1.0f;
	float FallDrop = 150.0f;
	/** The part of the way to the side that no wall is in. */
	float FallRoom = 1.0f;

	int32 CapturedEnd = INDEX_NONE;
	int32 LastCapturedEnd = INDEX_NONE;
	int32 EndPhotographs = 0;
};
