#include "Gameplay/UI/AHHUDRootWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Gameplay/Characters/AHCombatPlayerCharacter.h"
#include "Gameplay/Chapter/AHChapterSubsystem.h"
#include "Gameplay/Chapter/AHChapterTypes.h"
#include "Gameplay/Chapter/AHDialogueSubsystem.h"
#include "Gameplay/Chapter/AHLevelOneNarrative.h"
#include "Gameplay/Combat/AHArmorComponent.h"
#include "Gameplay/Combat/AHHealthComponent.h"
#include "Gameplay/Combat/AHInteractionComponent.h"
#include "Gameplay/Combat/AHInventoryComponent.h"
#include "Gameplay/UI/AHUIPalette.h"
#include "Gameplay/Weapons/AHWeaponBase.h"
#include "Gameplay/Vehicles/AHManticoreVehicle.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"
#include "HAL/IConsoleManager.h"
#include "UObject/WeakObjectPtr.h"

namespace
{
	// Verbose combat text (HIT CONFIRMED / INCOMING FIRE / ...) is a debug aid, not part of
	// the restrained gameplay HUD contract. Peripheral cues (reticle flash, directional
	// rule pulse) remain on in all builds.
	TAutoConsoleVariable<int32> CVarHUDDebugText(
		TEXT("AH.HUD.DebugText"), 0,
		TEXT("1 = show verbose HUD combat text (hit/damage labels); 0 = peripheral cues only."));

	template <typename WidgetType>
	WidgetType* FindChildWidget(UUserWidget* Parent, const TCHAR* Name)
	{
		return Parent ? Cast<WidgetType>(Parent->GetWidgetFromName(FName(Name))) : nullptr;
	}

	void PlaceOnCanvas(UWidget* Widget, const FMargin& Offsets)
	{
		if (UCanvasPanelSlot* CanvasSlot = Widget ? Cast<UCanvasPanelSlot>(Widget->Slot) : nullptr)
		{
			CanvasSlot->SetOffsets(Offsets);
		}
	}

	void StyleText(UTextBlock* Text, float Size, const FLinearColor& Color)
	{
		if (!Text)
		{
			return;
		}
		FSlateFontInfo Font = Text->GetFont();
		Font.Size = Size;
		// The street runs from black doorways to a white sky. Bone on that sky has almost no
		// contrast of its own, so every line carries a dark edge with it.
		Font.OutlineSettings = FFontOutlineSettings(1, FLinearColor(0.0f, 0.0f, 0.0f, 0.75f));
		Text->SetFont(Font);
		Text->SetColorAndOpacity(FSlateColor(Color));
	}
}

void UAHHUDRootWidget::NativeConstruct()
{
	Super::NativeConstruct();
	ResolveAuthoredWidgets();
	ApplyPresentationLayout();
	BuildHitTicks();
	bPresentationReady = ObjectiveText && ObjectiveIndexText && HealthValueText && ArmorValueText
		&& HealthBar && ArmorBar && WeaponNameText && AmmoText && GrenadeText && CrosshairText
		&& InteractionText && DamageText && DialogueSpeakerText && DialogueSubtitleText
		&& MissionCompleteText && VehicleText && VehicleHealthBar;
	// Widget Blueprint defaults are layout defaults, not gameplay state. Explicitly clear
	// every transient presentation element before the first delegate can arrive.
	ApplyVisibility(CrosshairText, false);
	ApplyVisibility(CrosshairCore, false);
	ApplyVisibility(CrosshairTop, false);
	ApplyVisibility(CrosshairBottom, false);
	ApplyVisibility(CrosshairLeft, false);
	ApplyVisibility(CrosshairRight, false);
	ApplyVisibility(CrosshairHit, false);
	HideHitMarker();
	ApplyVisibility(OpeningCurtain, false);
	ApplyVisibility(MissionCompleteText, false);
	ApplyVisibility(ChapterTitleWidget, false);
	ApplyVisibility(DamageText, false);
	ApplyVisibility(DamageRule, false);
	ApplyVisibility(InteractionText, false);
	ApplyVisibility(DialogueSpeakerText, false);
	ApplyVisibility(DialogueSubtitleText, false);
	ApplyVisibility(CountdownText, false);
	ApplyVisibility(VehicleText, false);
	ApplyVisibility(VehicleHealthBar, false);
	ApplyVisibility(WeaponNameText, false);
	if (UWorld* World = GetWorld())
	{
		if (UAHChapterSubsystem* Chapter = World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UAHChapterSubsystem>() : nullptr)
		{
			Chapter->OnCountdownChanged.AddDynamic(this, &UAHHUDRootWidget::HandleCountdownChanged);
			Chapter->OnStageChanged.AddDynamic(this, &UAHHUDRootWidget::HandleChapterStageChanged);
			HandleCountdownChanged(Chapter->GetCountdownSeconds(), Chapter->IsCountdownActive());
			HandleChapterStageChanged(Chapter->GetStage());
		}
		if (UAHDialogueSubsystem* Dialogue = World->GetSubsystem<UAHDialogueSubsystem>())
		{
			Dialogue->OnLineChanged.AddDynamic(this, &UAHHUDRootWidget::HandleDialogueLine);
			Dialogue->OnSequenceComplete.AddDynamic(this, &UAHHUDRootWidget::HandleDialogueSequenceComplete);
			const bool bOpeningDialogue = Dialogue->HasActiveDialogue() && Dialogue->GetCurrentSequence() == FName(TEXT("Ch01_Opening"));
			SetGameplayPresentationVisible(!bOpeningDialogue);
			if (Dialogue->HasActiveDialogue())
			{
				HandleDialogueLine(Dialogue->GetCurrentSpeaker(), Dialogue->GetCurrentSubtitle(), 0.0f);
			}
		}
	}
	if (APlayerController* PC = GetOwningPlayer())
	{
		SetPossessedPawn(PC->GetPawn());
	}
}

void UAHHUDRootWidget::NativeDestruct()
{
	UnbindPlayerState();
	if (UWorld* World = GetWorld())
	{
		if (UAHChapterSubsystem* Chapter = World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UAHChapterSubsystem>() : nullptr)
		{
			Chapter->OnCountdownChanged.RemoveDynamic(this, &UAHHUDRootWidget::HandleCountdownChanged);
			Chapter->OnStageChanged.RemoveDynamic(this, &UAHHUDRootWidget::HandleChapterStageChanged);
		}
		if (UAHDialogueSubsystem* Dialogue = World->GetSubsystem<UAHDialogueSubsystem>())
		{
			Dialogue->OnLineChanged.RemoveDynamic(this, &UAHHUDRootWidget::HandleDialogueLine);
			Dialogue->OnSequenceComplete.RemoveDynamic(this, &UAHHUDRootWidget::HandleDialogueSequenceComplete);
		}
	}
	Super::NativeDestruct();
}

void UAHHUDRootWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (const UWorld* World = GetWorld(); World && DamageIndicatorWidget && World->GetTimerManager().IsTimerActive(DamageFeedbackTimer))
	{
		// Full strength at once, then a fade over the last part of its life.
		DamageIndicatorWidget->SetRenderOpacity(FMath::Clamp(
			World->GetTimerManager().GetTimerRemaining(DamageFeedbackTimer) / 0.4f, 0.0f, 1.0f));
	}
	NavigationElapsed += InDeltaTime;
	if (NavigationElapsed >= 0.2f && bGameplayPresentationVisible && ObjectiveIndexText && GetOwningPlayer() && GetOwningPlayer()->GetPawn())
	{
		NavigationElapsed = 0.0f;
		UAHChapterSubsystem* Chapter = GetGameInstance() ? GetGameInstance()->GetSubsystem<UAHChapterSubsystem>() : nullptr;
		if (Chapter && !Chapter->IsChapterComplete())
		{
			const EAHChapterStage Stage = Chapter->GetStage();
			const FAHStageSpatialDefinition& Definition = AHChapterSpatial::GetStageDefinition(Stage);
			APawn* Pawn = GetOwningPlayer()->GetPawn();
			FVector Target = Definition.ObjectiveTargetLocation;
			if (Stage == EAHChapterStage::OtherLucian)
				Target = AHChapterSpatial::GetStageDefinition(EAHChapterStage::Escape).ObjectiveTargetLocation;
			if (Stage == EAHChapterStage::CathedralApproach)
				Target = Cast<AAHManticoreVehicle>(Pawn) ? FVector(11000, 0, -12)
					: (Pawn->GetActorLocation().X < 11400 ? FVector(11400, 0, 50) : FVector(14000, 0, 890));
			if (Definition.ObjectiveTargetId != NAME_None)
			{
				const FVector Offset = Target - Pawn->GetActorLocation();
				const float Angle = FMath::FindDeltaAngleDegrees(GetOwningPlayer()->GetControlRotation().Yaw, Offset.Rotation().Yaw);
				const TCHAR* Direction = FMath::Abs(Angle) > 135 ? TEXT("TURN BACK")
					: (Angle > 35 ? TEXT("RIGHT") : (Angle < -35 ? TEXT("LEFT") : TEXT("AHEAD")));
				SetText(ObjectiveIndexText, FText::FromString(FString::Printf(TEXT("%s | %d m"), Direction, FMath::CeilToInt(Offset.Size2D() / 100.0f))));
			}
			else SetText(ObjectiveIndexText, NSLOCTEXT("AshesHUD", "HoldPosition", "HOLD POSITION"));
		}
	}
	if (OpeningRevealElapsed < 0.0f) return;
	// Slate can clamp its delta when the window loses focus. Follow the same world
	// clock as dialogue so the title cannot linger over later lines; pause still freezes it.
	OpeningRevealElapsed = GetWorld()
		? static_cast<float>(GetWorld()->GetTimeSeconds() - OpeningRevealStartTime)
		: OpeningRevealElapsed + InDeltaTime;
	const float CurtainAlpha = 1.0f - FMath::SmoothStep(0.0f, 1.8f, OpeningRevealElapsed);
	if (OpeningCurtain) OpeningCurtain->SetRenderOpacity(CurtainAlpha);
	const float TitleAlpha = FMath::SmoothStep(0.0f, 0.8f, OpeningRevealElapsed)
		* (1.0f - FMath::SmoothStep(3.0f, 4.5f, OpeningRevealElapsed));
	if (ChapterTitleWidget) ChapterTitleWidget->SetRenderOpacity(TitleAlpha);
	if (OpeningRevealElapsed >= 4.5f)
	{
		OpeningRevealElapsed = -1.0f;
		ApplyVisibility(OpeningCurtain, false);
		HideMissionComplete();
	}
}

void UAHHUDRootWidget::SetGameplayPresentationVisible(bool bVisible)
{
	bGameplayPresentationVisible = bVisible;
	ApplyVisibility(OpeningCurtain, !bVisible || OpeningRevealElapsed >= 0.0f);
	if (!bVisible && OpeningCurtain) OpeningCurtain->SetRenderOpacity(1.0f);

	if (!bVisible)
	{
		ApplyVisibility(ObjectiveWidget, false);
		ApplyVisibility(PlayerStatusWidget, false);
		ApplyVisibility(WeaponStatusWidget, false);
		ApplyVisibility(CrosshairWidget, false);
		ApplyVisibility(InteractionWidget, false);
		ApplyVisibility(DamageIndicatorWidget, false);
		ApplyVisibility(CountdownWidget, false);
		ApplyVisibility(ManticoreWidget, false);
		ApplyVisibility(ChapterTitleWidget, false);
		return;
	}

	ApplyVisibility(CrosshairWidget, true);
	ApplyVisibility(PlayerStatusWidget, true);
	ApplyVisibility(WeaponStatusWidget, true);
	ApplyVisibility(ObjectiveWidget, true);
	ApplyVisibility(InteractionWidget, InteractionText == nullptr || !InteractionText->GetText().IsEmpty());
	if (UWorld* World = GetWorld())
	{
		// Controller presentation binding can follow NativeConstruct or a dialogue
		// event. Preserve the active subtitle when gameplay becomes visible.
		if (UAHDialogueSubsystem* Dialogue = World->GetSubsystem<UAHDialogueSubsystem>())
		{
			ApplyVisibility(DialogueWidget, Dialogue->HasActiveDialogue());
		}
		if (UAHChapterSubsystem* Chapter = World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UAHChapterSubsystem>() : nullptr)
		{
			if (Chapter->IsChapterComplete())
			{
				ApplyVisibility(ObjectiveWidget, false);
			}
		}
	}
	RefreshPlayerState();
}

void UAHHUDRootWidget::ResolveAuthoredWidgets()
{
	ObjectiveText = FindChildWidget<UTextBlock>(ObjectiveWidget, TEXT("ObjectiveText"));
	ObjectiveIndexText = FindChildWidget<UTextBlock>(ObjectiveWidget, TEXT("ObjectiveIndex"));
	CountdownText = FindChildWidget<UTextBlock>(CountdownWidget, TEXT("Countdown"));
	ArmorValueText = FindChildWidget<UTextBlock>(PlayerStatusWidget, TEXT("ArmorValue"));
	HealthValueText = FindChildWidget<UTextBlock>(PlayerStatusWidget, TEXT("HealthValue"));
	ArmorBar = FindChildWidget<UProgressBar>(PlayerStatusWidget, TEXT("ArmorBar"));
	HealthBar = FindChildWidget<UProgressBar>(PlayerStatusWidget, TEXT("HealthBar"));
	WeaponNameText = FindChildWidget<UTextBlock>(WeaponStatusWidget, TEXT("WeaponName"));
	AmmoText = FindChildWidget<UTextBlock>(WeaponStatusWidget, TEXT("Ammo"));
	GrenadeText = FindChildWidget<UTextBlock>(WeaponStatusWidget, TEXT("Grenades"));
	CrosshairText = FindChildWidget<UTextBlock>(CrosshairWidget, TEXT("Crosshair"));
	CrosshairCore = FindChildWidget<UWidget>(CrosshairWidget, TEXT("CrosshairCore"));
	CrosshairTop = FindChildWidget<UWidget>(CrosshairWidget, TEXT("CrosshairTop"));
	CrosshairBottom = FindChildWidget<UWidget>(CrosshairWidget, TEXT("CrosshairBottom"));
	CrosshairLeft = FindChildWidget<UWidget>(CrosshairWidget, TEXT("CrosshairLeft"));
	CrosshairRight = FindChildWidget<UWidget>(CrosshairWidget, TEXT("CrosshairRight"));
	CrosshairHit = FindChildWidget<UWidget>(CrosshairWidget, TEXT("CrosshairHit"));
	InteractionText = FindChildWidget<UTextBlock>(InteractionWidget, TEXT("InteractionPrompt"));
	DamageText = FindChildWidget<UTextBlock>(DamageIndicatorWidget, TEXT("DamageIndicator"));
	DamageRule = FindChildWidget<UBorder>(DamageIndicatorWidget, TEXT("DamageRule"));
	DialogueSpeakerText = FindChildWidget<UTextBlock>(DialogueWidget, TEXT("DialogueSpeaker"));
	DialogueSubtitleText = FindChildWidget<UTextBlock>(DialogueWidget, TEXT("DialogueSubtitle"));
	MissionCompleteText = FindChildWidget<UTextBlock>(ChapterTitleWidget, TEXT("MissionComplete"));
	VehicleText = FindChildWidget<UTextBlock>(ManticoreWidget, TEXT("ManticoreHUD"));
	VehicleHealthBar = FindChildWidget<UProgressBar>(ManticoreWidget, TEXT("ManticoreHealth"));
}

void UAHHUDRootWidget::ApplyPresentationLayout()
{
	// The reticle's marks are authored around its widget's top-left corner, and that corner was
	// placed at (-20, -16) from the middle of the screen as though they were centred in the box.
	// Rounds leave through the exact middle, so every shot landed low and right of the crosshair.
	PlaceOnCanvas(CrosshairWidget, FMargin(0.0f, 0.0f, 40.0f, 32.0f));

	// Centred text was given a wider box than the widget holding it, which pushed subtitles,
	// prompts and titles 40 units right of centre. Match the boxes.
	PlaceOnCanvas(DialogueSpeakerText, FMargin(0.0f, 0.0f, 720.0f, 22.0f));
	PlaceOnCanvas(DialogueSubtitleText, FMargin(0.0f, 24.0f, 720.0f, 96.0f));
	PlaceOnCanvas(InteractionText, FMargin(0.0f, 0.0f, 440.0f, 32.0f));
	PlaceOnCanvas(MissionCompleteText, FMargin(0.0f, 0.0f, 640.0f, 112.0f));
	// Lines run to 145 characters and one row holds about 60. Without wrapping the rest left the
	// subtitle area on both sides.
	if (DialogueSubtitleText)
	{
		DialogueSubtitleText->SetAutoWrapText(true);
	}

	// The title used to sit on the crosshair while the player already had control.
	PlaceOnCanvas(ChapterTitleWidget, FMargin(-320.0f, -266.0f, 640.0f, 112.0f));

	// Status blocks: one 36-unit margin and one baseline for both corners, and nothing smaller
	// than 14 points (18 pixels at 1080p), which the 11-point labels were well under.
	PlaceOnCanvas(PlayerStatusWidget, FMargin(36.0f, -40.0f, 220.0f, 66.0f));
	PlaceOnCanvas(ArmorValueText, FMargin(0.0f, 0.0f, 220.0f, 22.0f));
	PlaceOnCanvas(ArmorBar, FMargin(0.0f, 23.0f, 220.0f, 5.0f));
	PlaceOnCanvas(HealthValueText, FMargin(0.0f, 34.0f, 220.0f, 22.0f));
	PlaceOnCanvas(HealthBar, FMargin(0.0f, 57.0f, 220.0f, 7.0f));
	PlaceOnCanvas(WeaponStatusWidget, FMargin(-266.0f, -40.0f, 230.0f, 84.0f));
	PlaceOnCanvas(WeaponNameText, FMargin(0.0f, 0.0f, 230.0f, 22.0f));
	PlaceOnCanvas(AmmoText, FMargin(0.0f, 20.0f, 230.0f, 40.0f));
	PlaceOnCanvas(GrenadeText, FMargin(0.0f, 60.0f, 230.0f, 22.0f));
	PlaceOnCanvas(ObjectiveText, FMargin(16.0f, 22.0f, 520.0f, 32.0f));
	PlaceOnCanvas(ObjectiveIndexText, FMargin(16.0f, 0.0f, 420.0f, 22.0f));
	PlaceOnCanvas(CountdownWidget, FMargin(-256.0f, 28.0f, 220.0f, 38.0f));

	// The damage cue is a bar on a ring around the crosshair. Turning it about the middle of the
	// ring, far outside its own box, puts it on the side the shot came from. It used to be a
	// three-unit sliver spinning in place near the top left, which pointed at nothing.
	constexpr float RingRadius = 150.0f;
	constexpr float BarHeight = 5.0f;
	if (UCanvasPanelSlot* CanvasSlot = DamageIndicatorWidget ? Cast<UCanvasPanelSlot>(DamageIndicatorWidget->Slot) : nullptr)
	{
		CanvasSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		CanvasSlot->SetAlignment(FVector2D::ZeroVector);
		CanvasSlot->SetOffsets(FMargin(0.0f, 0.0f, 40.0f, 32.0f));
	}
	PlaceOnCanvas(DamageText, FMargin(-210.0f, 96.0f, 420.0f, 32.0f));
	if (DamageRule)
	{
		PlaceOnCanvas(DamageRule, FMargin(-42.0f, -RingRadius, 84.0f, BarHeight));
		DamageRule->SetRenderTransformPivot(FVector2D(0.5f, RingRadius / BarHeight));
	}

	StyleText(ObjectiveText, 19.0f, AHUIPalette::Bone);
	StyleText(ObjectiveIndexText, 14.0f, AHUIPalette::Cool);
	StyleText(CountdownText, 24.0f, AHUIPalette::Amber);
	StyleText(ArmorValueText, 14.0f, AHUIPalette::Cool);
	StyleText(HealthValueText, 14.0f, AHUIPalette::Bone);
	StyleText(AmmoText, 26.0f, AHUIPalette::Bone);
	StyleText(GrenadeText, 14.0f, AHUIPalette::Cool);
	StyleText(WeaponNameText, 14.0f, AHUIPalette::Amber);
	StyleText(InteractionText, 17.0f, AHUIPalette::Amber);
	StyleText(DamageText, 16.0f, AHUIPalette::Alert);
	StyleText(DialogueSpeakerText, 14.0f, AHUIPalette::Amber);
	StyleText(DialogueSubtitleText, 20.0f, AHUIPalette::Bone);
	StyleText(MissionCompleteText, 30.0f, AHUIPalette::Bone);
	StyleText(VehicleText, 17.0f, AHUIPalette::Amber);
}

void UAHHUDRootWidget::BuildHitTicks()
{
	// NativeConstruct runs again whenever the widget re-enters the viewport.
	if (!HitTicks.IsEmpty() || !CrosshairHit || !CrosshairWidget || !CrosshairWidget->WidgetTree)
	{
		return;
	}
	UCanvasPanel* Canvas = Cast<UCanvasPanel>(CrosshairHit->GetParent());
	if (!Canvas)
	{
		return;
	}
	const FVector2D Corners[] = { FVector2D(1, -1), FVector2D(1, 1), FVector2D(-1, 1), FVector2D(-1, -1) };
	for (const FVector2D& Corner : Corners)
	{
		UBorder* Tick = CrosshairWidget->WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		constexpr float Reach = 10.0f;
		constexpr float Width = 3.0f;
		constexpr float Length = 11.0f;
		Canvas->AddChildToCanvas(Tick);
		PlaceOnCanvas(Tick, FMargin(Corner.X * Reach - Width * 0.5f, Corner.Y * Reach - Length * 0.5f, Width, Length));
		Tick->SetRenderTransformAngle(Corner.X * Corner.Y < 0.0f ? 45.0f : -45.0f);
		HitTicks.Add(Tick);
	}
}

void UAHHUDRootWidget::HideHitMarker()
{
	for (UBorder* Tick : HitTicks)
	{
		ApplyVisibility(Tick, false);
	}
}

bool UAHHUDRootWidget::IsHitMarkerVisible() const
{
	return HitTicks.Num() > 0 && HitTicks[0] && HitTicks[0]->GetVisibility() != ESlateVisibility::Collapsed;
}

void UAHHUDRootWidget::HideDamageFeedback()
{
	ApplyVisibility(DamageText, false);
	ApplyVisibility(DamageRule, false);
	ApplyVisibility(DamageIndicatorWidget, false);
}

void UAHHUDRootWidget::SetPossessedPawn(APawn* NewPawn)
{
	if (PossessedPawn.Get() == NewPawn)
	{
		return;
	}
	UnbindPlayerState();
	PossessedPawn = NewPawn;
	if (AAHCombatPlayerCharacter* Player = Cast<AAHCombatPlayerCharacter>(NewPawn))
	{
		BindPlayerState(Player);
		ApplyVisibility(VehicleText, false);
		ApplyVisibility(VehicleHealthBar, false);
	}
	else if (AAHManticoreVehicle* Vehicle = Cast<AAHManticoreVehicle>(NewPawn))
	{
		Vehicle->OnPresentationStateChanged.AddDynamic(this, &UAHHUDRootWidget::HandleVehiclePresentationChanged);
		RefreshVehicleState(Vehicle);
	}
}

void UAHHUDRootWidget::BindPlayerState(AAHCombatPlayerCharacter* Player)
{
	if (!Player)
	{
		return;
	}
	if (UAHHealthComponent* Health = Player->GetHealthComponent())
	{
		Health->OnHealthChanged.AddDynamic(this, &UAHHUDRootWidget::HandleHealthChanged);
	}
	if (UAHArmorComponent* Armor = Player->GetArmorComponent())
	{
		Armor->OnArmorChanged.AddDynamic(this, &UAHHUDRootWidget::HandleArmorChanged);
	}
	if (UAHInventoryComponent* Inventory = Player->GetInventoryComponent())
	{
		Inventory->OnInventoryChanged.AddDynamic(this, &UAHHUDRootWidget::HandleInventoryChanged);
		if (AAHWeaponBase* Weapon = Inventory->GetCurrentWeapon())
		{
			BindWeapon(Weapon);
		}
	}
	if (UAHInteractionComponent* Interaction = Player->GetInteractionComponent())
	{
		Interaction->OnTargetChanged.AddDynamic(this, &UAHHUDRootWidget::HandleInteractionTargetChanged);
		HandleInteractionTargetChanged(Interaction->GetCurrentTarget());
	}
	RefreshPlayerState();
}

void UAHHUDRootWidget::UnbindPlayerState()
{
	if (AAHCombatPlayerCharacter* Player = Cast<AAHCombatPlayerCharacter>(PossessedPawn.Get()))
	{
		if (Player->GetHealthComponent()) Player->GetHealthComponent()->OnHealthChanged.RemoveDynamic(this, &UAHHUDRootWidget::HandleHealthChanged);
		if (Player->GetArmorComponent()) Player->GetArmorComponent()->OnArmorChanged.RemoveDynamic(this, &UAHHUDRootWidget::HandleArmorChanged);
		if (Player->GetInventoryComponent()) Player->GetInventoryComponent()->OnInventoryChanged.RemoveDynamic(this, &UAHHUDRootWidget::HandleInventoryChanged);
		if (Player->GetInteractionComponent()) Player->GetInteractionComponent()->OnTargetChanged.RemoveDynamic(this, &UAHHUDRootWidget::HandleInteractionTargetChanged);
	}
	if (AAHWeaponBase* Weapon = BoundWeapon.Get())
	{
		Weapon->OnAmmoChanged.RemoveDynamic(this, &UAHHUDRootWidget::HandleAmmoChanged);
		Weapon->OnReloaded.RemoveDynamic(this, &UAHHUDRootWidget::HandleWeaponEvent);
		Weapon->OnReloadStarted.RemoveDynamic(this, &UAHHUDRootWidget::HandleWeaponEvent);
	}
	if (AAHManticoreVehicle* Vehicle = Cast<AAHManticoreVehicle>(PossessedPawn.Get()))
	{
		Vehicle->OnPresentationStateChanged.RemoveDynamic(this, &UAHHUDRootWidget::HandleVehiclePresentationChanged);
	}
	BoundWeapon.Reset();
}

void UAHHUDRootWidget::BindWeapon(AAHWeaponBase* Weapon)
{
	if (BoundWeapon.Get() == Weapon)
	{
		return;
	}
	if (AAHWeaponBase* Previous = BoundWeapon.Get())
	{
		Previous->OnAmmoChanged.RemoveDynamic(this, &UAHHUDRootWidget::HandleAmmoChanged);
		Previous->OnReloaded.RemoveDynamic(this, &UAHHUDRootWidget::HandleWeaponEvent);
		Previous->OnReloadStarted.RemoveDynamic(this, &UAHHUDRootWidget::HandleWeaponEvent);
	}
	BoundWeapon = Weapon;
	if (Weapon)
	{
		Weapon->OnAmmoChanged.AddDynamic(this, &UAHHUDRootWidget::HandleAmmoChanged);
		Weapon->OnReloaded.AddDynamic(this, &UAHHUDRootWidget::HandleWeaponEvent);
		Weapon->OnReloadStarted.AddDynamic(this, &UAHHUDRootWidget::HandleWeaponEvent);
		// The weapon model already identifies the weapon, so its name stays off screen. The line
		// authored for it is empty until the magazine needs attention.
		HandleAmmoChanged(Weapon->GetAmmoState());
	}
}

void UAHHUDRootWidget::RefreshPlayerState()
{
	AAHCombatPlayerCharacter* Player = Cast<AAHCombatPlayerCharacter>(PossessedPawn.Get());
	if (!Player)
	{
		return;
	}
	HandleHealthChanged(Player->GetHealthComponent() ? Player->GetHealthComponent()->GetHealth() : 0.0f, Player->GetHealthComponent() ? Player->GetHealthComponent()->MaxHealth : 1.0f);
	HandleArmorChanged(Player->GetArmorComponent() ? Player->GetArmorComponent()->GetArmor() : 0.0f, Player->GetArmorComponent() ? Player->GetArmorComponent()->MaxArmor : 1.0f);
	HandleInventoryChanged();
}

void UAHHUDRootWidget::RefreshVehicleState(AAHManticoreVehicle* Vehicle)
{
	if (!Vehicle)
	{
		return;
	}
	ApplyVisibility(VehicleText, true);
	ApplyVisibility(VehicleHealthBar, true);
	SetText(VehicleText, FText::FromString(FString::Printf(TEXT("MANTICORE  //  HULL %03d  //  SPEED %03d"), FMath::RoundToInt(Vehicle->GetHealthPercent() * 100.0f), FMath::RoundToInt(FMath::Abs(Vehicle->GetSpeed())))));
	SetBar(VehicleHealthBar, Vehicle->GetHealthPercent(), AHUIPalette::Amber);
	ApplyVisibility(HealthBar, false);
	ApplyVisibility(ArmorBar, false);
}

void UAHHUDRootWidget::SetText(UTextBlock* Text, const FText& Value) const
{
	if (Text)
	{
		Text->SetText(Value);
	}
}

void UAHHUDRootWidget::ApplyVisibility(UWidget* Widget, bool bVisible) const
{
	if (Widget)
	{
		Widget->SetVisibility(bVisible ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void UAHHUDRootWidget::SetBar(UProgressBar* Bar, float Percent, const FLinearColor& Color) const
{
	if (Bar)
	{
		Bar->SetPercent(FMath::Clamp(Percent, 0.0f, 1.0f));
		Bar->SetFillColorAndOpacity(Color);
	}
}

void UAHHUDRootWidget::SetReticleVisibility(bool bVisible, bool bAimingDownSights, bool bVehicle, bool bInteraction) const
{
	const bool bShowCore = bVisible && (bAimingDownSights || bVehicle || bInteraction);
	const bool bShowArms = bVisible && !bAimingDownSights && !bVehicle && !bInteraction;
	ApplyVisibility(CrosshairCore, bShowCore);
	ApplyVisibility(CrosshairTop, bShowArms);
	ApplyVisibility(CrosshairBottom, bShowArms);
	ApplyVisibility(CrosshairLeft, bShowArms);
	ApplyVisibility(CrosshairRight, bShowArms);
	// The hit marker is not touched here. This runs every frame from the controller, and clearing
	// the marker as part of it is why hit confirmation only ever lasted one frame.
}

void UAHHUDRootWidget::SetReticleColor(const FLinearColor& Color) const
{
	for (UWidget* Widget : { CrosshairCore.Get(), CrosshairTop.Get(), CrosshairBottom.Get(), CrosshairLeft.Get(), CrosshairRight.Get() })
	{
		if (UBorder* Border = Cast<UBorder>(Widget))
		{
			Border->SetBrushColor(Color);
		}
	}
}

void UAHHUDRootWidget::PlayPresentationAnimation(UWidgetAnimation* Animation)
{
	if (Animation)
	{
		PlayAnimation(Animation, 0.0f, 1, EUMGSequencePlayMode::Forward, 1.0f);
	}
}

void UAHHUDRootWidget::SetObjective(const FText& Objective, int32 Index, int32 Count)
{
	if (UWorld* World = GetWorld())
	{
		if (UAHChapterSubsystem* Chapter = World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UAHChapterSubsystem>() : nullptr)
		{
			if (Chapter->IsChapterComplete())
			{
				HideMissionComplete();
				return;
			}
		}
	}
	const bool bChanged = !CurrentObjective.EqualTo(Objective) || CurrentObjectiveIndex != Index;
	CurrentObjective = Objective;
	CurrentObjectiveIndex = Index;
	CurrentObjectiveCount = Count;
	ApplyVisibility(ObjectiveWidget, bGameplayPresentationVisible);
	if (OpeningRevealElapsed < 0.0f) ApplyVisibility(ChapterTitleWidget, false);
	SetText(ObjectiveIndexText, bChanged ? NSLOCTEXT("AshesHUD", "ObjectiveUpdated", "OBJECTIVE UPDATED") : FText::GetEmpty());
	SetText(ObjectiveText, Objective.IsEmpty() ? NSLOCTEXT("AshesHUD", "AwaitingOrders2", "AWAITING ORDERS") : Objective);
	if (bChanged)
	{
		// Prominent on update, then settle: after a few seconds the banner drops to low
		// opacity so the world owns the screen while the objective stays referenceable.
		if (ObjectiveWidget)
		{
			ObjectiveWidget->SetRenderOpacity(1.0f);
		}
		PlayPresentationAnimation(ObjectiveRevealAnimation);
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(ObjectiveMetadataTimer);
			World->GetTimerManager().SetTimer(ObjectiveMetadataTimer, [WeakThis = TWeakObjectPtr<UAHHUDRootWidget>(this)]()
			{
				if (UAHHUDRootWidget* Widget = WeakThis.Get())
				{
					Widget->SetText(Widget->ObjectiveIndexText, FText::GetEmpty());
				}
			}, 2.6f, false);
			World->GetTimerManager().ClearTimer(ObjectiveSettleTimer);
			World->GetTimerManager().SetTimer(ObjectiveSettleTimer, [WeakThis = TWeakObjectPtr<UAHHUDRootWidget>(this)]()
			{
				if (UAHHUDRootWidget* Widget = WeakThis.Get())
				{
					if (Widget->ObjectiveWidget)
					{
						Widget->ObjectiveWidget->SetRenderOpacity(0.72f);
					}
				}
			}, 6.0f, false);
		}
	}
}

void UAHHUDRootWidget::ShowHitMarker(bool bHeadshot, bool bKill)
{
	// Three readings: bone for a hit, amber for the head, and a wider alert-red cross for a kill.
	// The kill is larger as well as red so it does not depend on telling the colours apart.
	const FLinearColor Color = bKill ? AHUIPalette::Alert : bHeadshot ? AHUIPalette::Amber : AHUIPalette::Bone;
	for (UBorder* Tick : HitTicks)
	{
		if (Tick)
		{
			Tick->SetBrushColor(Color);
			Tick->SetRenderScale(bKill ? FVector2D(1.35f, 1.7f) : FVector2D(1.0f, 1.0f));
			ApplyVisibility(Tick, true);
		}
	}
	if (CVarHUDDebugText.GetValueOnGameThread() != 0)
	{
		SetText(DamageText, bKill ? NSLOCTEXT("AshesHUD", "KillLabel", "KILL CONFIRMED")
			: bHeadshot ? NSLOCTEXT("AshesHUD", "HeadshotLabel", "HEADSHOT CONFIRMED")
			: NSLOCTEXT("AshesHUD", "HitLabel", "HIT CONFIRMED"));
		ApplyVisibility(DamageText, true);
		ApplyVisibility(DamageIndicatorWidget, true);
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(DamageFeedbackTimer, this, &UAHHUDRootWidget::HideDamageFeedback, 0.75f, false);
		}
	}
	if (UWorld* World = GetWorld())
	{
		// One handle, so each hit restarts the clock. A fresh timer per hit let the first round of
		// a burst hide the marker the third had just shown.
		World->GetTimerManager().SetTimer(HitMarkerTimer, this, &UAHHUDRootWidget::HideHitMarker, bKill ? 0.4f : 0.2f, false);
	}
}

void UAHHUDRootWidget::ShowDamageFeedback(bool bArmorBreak, float DirectionAngle)
{
	// Damage feedback stays peripheral: a bar on the side the shot came from and a colour cue.
	// Center-screen text (INCOMING FIRE / ARMOR IMPACT) is debug-only.
	const bool bDebugText = CVarHUDDebugText.GetValueOnGameThread() != 0;
	SetText(DamageText, bDebugText ? FText::FromString(bArmorBreak ? TEXT("ARMOR IMPACT") : TEXT("INCOMING FIRE")) : FText::GetEmpty());
	ApplyVisibility(DamageText, bDebugText);
	if (DamageRule)
	{
		ApplyVisibility(DamageRule, true);
		DamageRule->SetBrushColor(bArmorBreak ? AHUIPalette::Cool : AHUIPalette::Alert);
		DamageRule->SetRenderTransformAngle(DirectionAngle);
	}
	ApplyVisibility(DamageIndicatorWidget, true);
	// The authored pulse starts at zero, peaks and is gone within 0.22 seconds, too short to read a
	// direction from. NativeTick fades this instead.
	if (DamageIndicatorWidget)
	{
		DamageIndicatorWidget->SetRenderOpacity(1.0f);
	}
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(DamageFeedbackTimer, this, &UAHHUDRootWidget::HideDamageFeedback, 0.75f, false);
	}
}

void UAHHUDRootWidget::ShowMissionComplete()
{
	if (UWorld* World = GetWorld())
	{
		if (UAHChapterSubsystem* Chapter = World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UAHChapterSubsystem>() : nullptr)
		{
			if (!Chapter->IsChapterComplete())
			{
				HideMissionComplete();
				return;
			}
		}
	}
	OpeningRevealElapsed = -1.0f;
	SetText(MissionCompleteText, FText::FromString(TEXT("FOR A WHILE\nCHAPTER ONE COMPLETE")));
	if (ChapterTitleWidget) ChapterTitleWidget->SetRenderOpacity(1.0f);
	ApplyVisibility(ChapterTitleWidget, true);
	ApplyVisibility(MissionCompleteText, true);
	ApplyVisibility(ObjectiveWidget, false);
	ApplyVisibility(InteractionText, false);
	ApplyVisibility(CountdownText, false);
	PlayPresentationAnimation(ObjectiveRevealAnimation);
}

void UAHHUDRootWidget::ShowMissionFailed(const FText& Headline)
{
	OpeningRevealElapsed = -1.0f;
	if (ChapterTitleWidget) ChapterTitleWidget->SetRenderOpacity(1.0f);
	// No IsChapterComplete() guard here: this is the opposite outcome, and it is raised while
	// the chapter is mid-stage.
	SetText(MissionCompleteText, Headline);
	ApplyVisibility(ChapterTitleWidget, true);
	ApplyVisibility(MissionCompleteText, true);
	ApplyVisibility(ObjectiveWidget, false);
	ApplyVisibility(InteractionText, false);
	ApplyVisibility(CountdownText, false);
	PlayPresentationAnimation(ObjectiveRevealAnimation);
}

void UAHHUDRootWidget::HideMissionComplete()
{
	ApplyVisibility(MissionCompleteText, false);
	ApplyVisibility(ChapterTitleWidget, false);
}

void UAHHUDRootWidget::SetCrosshairState(bool bAimingDownSights, float Spread, bool bHit, bool bHeadshot, bool bInteraction, bool bVehicle)
{
	SetReticleVisibility(!bHit, bAimingDownSights, bVehicle, bInteraction);
	SetReticleColor(bVehicle ? AHUIPalette::Cool : bInteraction ? AHUIPalette::Amber : AHUIPalette::Bone);
	const float ReticleScale = bAimingDownSights ? 0.72f : FMath::Clamp(0.88f + Spread * 0.02f, 0.88f, 1.18f);
	for (UWidget* Widget : { CrosshairCore.Get(), CrosshairTop.Get(), CrosshairBottom.Get(), CrosshairLeft.Get(), CrosshairRight.Get() })
	{
		if (Widget)
		{
			Widget->SetRenderScale(FVector2D(ReticleScale, ReticleScale));
		}
	}
}

void UAHHUDRootWidget::HandleHealthChanged(float Health, float MaxHealth)
{
	const float Percent = MaxHealth > 0.0f ? Health / MaxHealth : 0.0f;
	SetBar(HealthBar, Percent, Percent < 0.25f ? AHUIPalette::Alert : AHUIPalette::Amber);
	SetText(HealthValueText, FText::FromString(FString::Printf(TEXT("VITALS  %03d"), FMath::RoundToInt(FMath::Clamp(Percent, 0.0f, 1.0f) * 100.0f))));
}

void UAHHUDRootWidget::HandleArmorChanged(float Armor, float MaxArmor)
{
	const float Percent = MaxArmor > 0.0f ? Armor / MaxArmor : 0.0f;
	SetBar(ArmorBar, Percent, AHUIPalette::Cool);
	SetText(ArmorValueText, FText::FromString(FString::Printf(TEXT("ARMOR  %03d"), FMath::RoundToInt(FMath::Clamp(Percent, 0.0f, 1.0f) * 100.0f))));
}

void UAHHUDRootWidget::HandleInventoryChanged()
{
	if (AAHCombatPlayerCharacter* Player = Cast<AAHCombatPlayerCharacter>(PossessedPawn.Get()))
	{
		if (UAHInventoryComponent* Inventory = Player->GetInventoryComponent())
		{
			SetText(GrenadeText, FText::FromString(FString::Printf(TEXT("FRAG  %02d"), Inventory->GetGrenades())));
			BindWeapon(Inventory->GetCurrentWeapon());
		}
	}
}

void UAHHUDRootWidget::HandleAmmoChanged(const FAHAmmoState& Ammo)
{
	SetText(AmmoText, FText::FromString(FString::Printf(TEXT("%02d  /  %03d"), Ammo.Magazine, Ammo.Reserve)));
	RefreshWeaponStatus();
}

EAHAmmoReadout UAHHUDRootWidget::ClassifyAmmo(const FAHAmmoState& Ammo, bool bReloading)
{
	if (bReloading)
	{
		return EAHAmmoReadout::Reloading;
	}
	if (Ammo.Magazine <= 0)
	{
		return Ammo.Reserve > 0 ? EAHAmmoReadout::Empty : EAHAmmoReadout::Dry;
	}
	return Ammo.Magazine * 4 <= Ammo.MagazineCapacity ? EAHAmmoReadout::Low : EAHAmmoReadout::Ready;
}

void UAHHUDRootWidget::RefreshWeaponStatus()
{
	const AAHWeaponBase* Weapon = BoundWeapon.Get();
	const EAHAmmoReadout Readout = Weapon
		? ClassifyAmmo(Weapon->GetAmmoState(), Weapon->IsReloading()) : EAHAmmoReadout::Ready;
	FText Status;
	FLinearColor Color = AHUIPalette::Bone;
	switch (Readout)
	{
	case EAHAmmoReadout::Reloading:
		Status = NSLOCTEXT("AshesHUD", "WeaponReloading", "RELOADING");
		Color = AHUIPalette::Cool;
		break;
	case EAHAmmoReadout::Low:
		Status = NSLOCTEXT("AshesHUD", "WeaponLow", "LOW AMMO");
		Color = AHUIPalette::Amber;
		break;
	case EAHAmmoReadout::Empty:
		Status = NSLOCTEXT("AshesHUD", "WeaponEmpty", "RELOAD");
		Color = AHUIPalette::Alert;
		break;
	case EAHAmmoReadout::Dry:
		Status = NSLOCTEXT("AshesHUD", "WeaponDry", "NO AMMO");
		Color = AHUIPalette::Alert;
		break;
	default:
		break;
	}
	SetText(WeaponNameText, Status);
	ApplyVisibility(WeaponNameText, !Status.IsEmpty());
	for (UTextBlock* Text : { WeaponNameText.Get(), AmmoText.Get() })
	{
		if (Text)
		{
			Text->SetColorAndOpacity(FSlateColor(Color));
		}
	}
}

void UAHHUDRootWidget::HandleWeaponEvent()
{
	if (AAHWeaponBase* Weapon = BoundWeapon.Get())
	{
		HandleAmmoChanged(Weapon->GetAmmoState());
	}
}

void UAHHUDRootWidget::HandleInteractionTargetChanged(AActor* Target)
{
	if (AAHCombatPlayerCharacter* Player = Cast<AAHCombatPlayerCharacter>(PossessedPawn.Get()))
	{
		SetText(InteractionText, Player->GetInteractionComponent() ? Player->GetInteractionComponent()->GetPrompt() : FText::GetEmpty());
		ApplyVisibility(InteractionText, !InteractionText->GetText().IsEmpty());
	}
}

void UAHHUDRootWidget::HandleDialogueLine(FName Speaker, FText Subtitle, float Duration)
{
	SetText(DialogueSpeakerText, AHLevelOneNarrative::GetSpeakerIdentity(Speaker));
	SetText(DialogueSubtitleText, Subtitle);
	ApplyVisibility(DialogueSpeakerText, !Speaker.IsNone());
	ApplyVisibility(DialogueSubtitleText, !Subtitle.IsEmpty());
	ApplyVisibility(DialogueWidget, !Speaker.IsNone() || !Subtitle.IsEmpty());
}

void UAHHUDRootWidget::HandleDialogueSequenceComplete(FName SequenceId)
{
	SetText(DialogueSpeakerText, FText::GetEmpty());
	SetText(DialogueSubtitleText, FText::GetEmpty());
	ApplyVisibility(DialogueSpeakerText, false);
	ApplyVisibility(DialogueSubtitleText, false);
	ApplyVisibility(DialogueWidget, false);
	if (SequenceId == FName(TEXT("Ch01_Opening")))
	{
		SetGameplayPresentationVisible(true);
		OpeningRevealElapsed = 0.0f;
		OpeningRevealStartTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
		SetText(MissionCompleteText, FText::FromString(TEXT("FOR A WHILE\nEREBUS / DISTRICT NINE")));
		ApplyVisibility(MissionCompleteText, true);
		ApplyVisibility(ChapterTitleWidget, true);
		ApplyVisibility(OpeningCurtain, true);
	}
}

void UAHHUDRootWidget::HandleCountdownChanged(float SecondsRemaining, bool bActive)
{
	if (!bActive)
	{
		ApplyVisibility(CountdownText, false);
		return;
	}
	const int32 Remaining = FMath::Max(0, FMath::CeilToInt(SecondsRemaining));
	SetText(CountdownText, FText::FromString(FString::Printf(TEXT("FAILSAFE  %02d:%02d"), Remaining / 60, Remaining % 60)));
	if (CountdownText)
	{
		CountdownText->SetColorAndOpacity(Remaining <= 10 ? AHUIPalette::Alert : AHUIPalette::Amber);
	}
	ApplyVisibility(CountdownText, true);
	if (Remaining <= 10)
	{
		PlayPresentationAnimation(CountdownUrgencyAnimation);
	}
}

void UAHHUDRootWidget::HandleChapterStageChanged(EAHChapterStage Stage)
{
	if (Stage == EAHChapterStage::ChapterComplete)
	{
		ShowMissionComplete();
		SetText(ObjectiveText, FText::GetEmpty());
		SetText(ObjectiveIndexText, FText::GetEmpty());
		ApplyVisibility(DialogueSpeakerText, false);
		ApplyVisibility(DialogueSubtitleText, false);
		ApplyVisibility(InteractionText, false);
		ApplyVisibility(CountdownText, false);
	}
	else
	{
		// Opening completion both starts the reveal and advances the director to
		// ErebusOpening. Delegate order must not let that transition cancel the reveal.
		if (Stage != EAHChapterStage::ErebusOpening || OpeningRevealElapsed < 0.0f)
		{
			if (OpeningRevealElapsed >= 0.0f) ApplyVisibility(OpeningCurtain, false);
			OpeningRevealElapsed = -1.0f;
			HideMissionComplete();
		}
		ApplyVisibility(ObjectiveWidget, bGameplayPresentationVisible);
	}
}

void UAHHUDRootWidget::HandleVehiclePresentationChanged()
{
	RefreshVehicleState(Cast<AAHManticoreVehicle>(PossessedPawn.Get()));
}
