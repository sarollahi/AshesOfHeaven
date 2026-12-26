#pragma once

#include "CoreMinimal.h"
#include "AshesOfHeavenPlayerController.h"
#include "Gameplay/Chapter/AHChapterTypes.h"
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
class ACameraActor;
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
	void HandleDamageFeedback(float Damage, bool bHeadshot, bool bArmorHit, bool bArmorBroken, float DirectionAngle);

	void HandleWeaponShot(const FHitResult& Hit, EAHShotResult Result);
	void FinishDeathRestart();
	void BindObjectiveEvents(UAHObjectiveSubsystem* Objectives);
	void UpdatePresentationState();

	AAHCombatHUD* GetCombatHUD() const;

	friend class UAHObjectiveHUDDelegateTestReceiver;

	void MaybeOpenFrontEndMenu();
	void TickOpeningStory(float DeltaSeconds);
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

	/** The scene whose sound and camera are set up. */
	int32 StoryScene = INDEX_NONE;
	/** Scenes already photographed by -MenuCapture=Opening. */
	int32 StoryPhotographs = 0;
};
