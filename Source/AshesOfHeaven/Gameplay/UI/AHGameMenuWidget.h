#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AHGameMenuWidget.generated.h"

class UBorder;
class UButton;
class UTextBlock;
class UTexture2D;
class UVerticalBox;
class UWidgetSwitcher;

UENUM()
enum class EAHMenuMode : uint8
{
	FrontEnd,
	Pause
};

UENUM()
enum class EAHMenuPage : uint8
{
	Root,
	Controls,
	Options,
	Briefing
};

/**
 * The full-screen game menu: the boot front end (START / CONTINUE / CONTROLS /
 * OPTIONS / EXIT) and the in-game ESC pause menu (RESUME / RESTART CHECKPOINT /
 * CONTROLS / OPTIONS / EXIT). Built entirely from C++ in the HUD target's design
 * language (ink ground, bone type, amber accents, letterspaced small caps).
 * Owned and driven by AAHCombatPlayerController.
 */
UCLASS()
class ASHESOFHEAVEN_API UAHGameMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void InitializeMenu(EAHMenuMode InMode);
	void ShowPage(EAHMenuPage Page);
	EAHMenuMode GetMode() const { return Mode; }
	EAHMenuPage GetPage() const { return CurrentPage; }

	/** Simulates activating a root action by name; the test/console path into the same handlers. */
	bool ActivateAction(const FString& ActionName);

	virtual bool NativeSupportsKeyboardFocus() const override { return true; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnKeyUp(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnFocusReceived(const FGeometry& InGeometry, const FFocusEvent& InFocusEvent) override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	void BuildTree();
	UWidget* BuildRootPage();
	UWidget* BuildControlsPage();
	UWidget* BuildOptionsPage();
	UWidget* BuildBriefingPage();
	UButton* MakeMenuButton(const FText& Label, FName Action, UVerticalBox* Container);
	UTextBlock* MakeText(const FText& Value, float Size, const FLinearColor& Color, float LetterSpacing = 60.0f);
	/** Registers a button for the shared focus highlight. Returns it for chaining. */
	UButton* RegisterButton(UButton* Button, UTextBlock* Label, UWidget* Marker, const FLinearColor& RestColor);
	/** The button that should hold focus on the current page, or null before the tree exists. */
	UButton* GetPageFocusButton() const;
	void RefreshOptionRows();

	UFUNCTION() void HandlePrimary();
	UFUNCTION() void HandleContinue();
	UFUNCTION() void HandleRestartCheckpoint();
	UFUNCTION() void HandleControls();
	UFUNCTION() void HandleOptions();
	UFUNCTION() void HandleBriefing();
	UFUNCTION() void HandleExit();
	UFUNCTION() void HandleBack();
	UFUNCTION() void HandleButtonHovered();
	UFUNCTION() void HandleWindowModePrevious();
	UFUNCTION() void HandleWindowModeNext();
	UFUNCTION() void HandleQualityDown();
	UFUNCTION() void HandleQualityUp();
	UFUNCTION() void HandleResolutionDown();
	UFUNCTION() void HandleResolutionUp();
	UFUNCTION() void HandleToggleInvertLook();
	UFUNCTION() void HandleToggleReduceFlashes();
	UFUNCTION() void HandleVolumeDown();
	UFUNCTION() void HandleVolumeUp();
	UFUNCTION() void HandleSensitivityDown();
	UFUNCTION() void HandleSensitivityUp();
	UFUNCTION() void HandleFieldOfViewDown();
	UFUNCTION() void HandleFieldOfViewUp();

	void StepWindowMode(int32 Direction);
	void StepQuality(int32 Direction);
	void FinishOptionChange();

	class AAHCombatPlayerController* GetOwningCombatController() const;

	EAHMenuMode Mode = EAHMenuMode::FrontEnd;
	EAHMenuPage CurrentPage = EAHMenuPage::Root;
	/** The key whose release closes the pause menu. */
	FKey ClosingKey;

	UPROPERTY(Transient) TObjectPtr<UWidgetSwitcher> PageSwitcher;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> WindowModeValue;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> QualityValue;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ResolutionValue;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> InvertLookValue;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ReduceFlashesValue;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> VolumeValue;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SensitivityValue;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> FieldOfViewValue;
	UPROPERTY(Transient) TObjectPtr<UTexture2D> GroundTexture;
	UPROPERTY(Transient) TObjectPtr<UButton> ContinueButton;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PrimaryLabel;

	/** The widget tree owns all of these; this only remembers which belong together. */
	struct FMenuButton
	{
		TWeakObjectPtr<UButton> Button;
		TWeakObjectPtr<UTextBlock> Label;
		TWeakObjectPtr<UWidget> Marker;
		FLinearColor RestColor = FLinearColor::White;
		EAHMenuPage Page = EAHMenuPage::Root;
	};
	TArray<FMenuButton> MenuButtons;
	/** Page the builders are filling, so each button knows where it lives. */
	EAHMenuPage BuildingPage = EAHMenuPage::Root;
	/** Root entry that opened the current page. Going back returns to it, not to the top. */
	TWeakObjectPtr<UButton> ReturnButton;
};
