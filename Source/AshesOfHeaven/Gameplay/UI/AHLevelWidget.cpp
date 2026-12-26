#include "Gameplay/UI/AHLevelWidget.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Gameplay/Audio/AHAudioSubsystem.h"
#include "Gameplay/Chapter/AHChapterSubsystem.h"
#include "Gameplay/Game/AHCombatPlayerController.h"
#include "Gameplay/UI/AHCombatHUD.h"

void UAHLevelWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	UWorld* World = GetWorld();
	const UAHChapterSubsystem* Chapter = GetGameInstance() ? GetGameInstance()->GetSubsystem<UAHChapterSubsystem>() : nullptr;
	const AAHCombatPlayerController* Controller = Cast<AAHCombatPlayerController>(GetOwningPlayer());
	const AAHCombatHUD* HUD = Controller ? Cast<AAHCombatHUD>(Controller->GetHUD()) : nullptr;
	if (!World || !Chapter || !HUD)
	{
		View = FAHLevelView();
		return;
	}

	// The world's own clock: it stands still in the pause menu, and so do the cards.
	const double Now = World->GetTimeSeconds();
	const float Seconds = LastWorldTime < 0.0 ? 0.0f : static_cast<float>(FMath::Clamp(Now - LastWorldTime, 0.0, 0.5));
	LastWorldTime = Now;

	const EAHChapterStage Stage = Chapter->GetStage();
	const bool bPlaying = HUD->IsGameplayPresentationVisible() && !Controller->IsGameMenuOpen() && !Controller->IsOpeningStoryPlaying() && !Controller->IsEndScenePlaying();
	const bool bFree = bPlaying && !HUD->IsTitleShown();
	const EAHLevelCard Before = Banner.Card;
	const int32 LevelBefore = Banner.CardLevel;
	Banner.Update(Seconds, Stage, bFree);
	const bool bComplete = Banner.Card == EAHLevelCard::Complete;
	const bool bNewCard = Banner.Card != EAHLevelCard::None && (Banner.Card != Before || Banner.CardLevel != LevelBefore);
	if (bNewCard)
	{
		UE_LOG(LogTemp, Display, TEXT("[Levels] %s level=%d name=%s seconds=%.0f"), bComplete ? TEXT("complete") : TEXT("begin"),
			Banner.CardLevel + 1, AHCampaignLevels::GetLevels()[Banner.CardLevel].Name, bComplete ? Banner.FinishedSeconds : 0.0f);
	}
	if (bComplete && Stage != EAHChapterStage::ChapterComplete && Controller->HasShownLevelEnd(Banner.CardLevel))
	{
		Banner.DropCard();
	}

	View = FAHLevelView();
	View.bChapterOver = Stage == EAHChapterStage::ChapterComplete && !Controller->IsGameMenuOpen();
	if (bPlaying && !View.bChapterOver)
	{
		View.Level = Banner.GetLevel();
		AHCampaignLevels::GetStep(Stage, View.Step, View.StepCount);
	}
	if (bFree || View.bChapterOver)
	{
		View.Card = Banner.Card;
		View.CardLevel = Banner.CardLevel;
		View.CardTime = Banner.CardTime;
		View.FinishedSeconds = Banner.FinishedSeconds;
	}

	if (bNewCard && Banner.Card != EAHLevelCard::None)
	{
		if (UAHAudioSubsystem* Audio = World->GetSubsystem<UAHAudioSubsystem>())
		{
			// A finished level arrives together with the sound of the next objective; a fifth above fits it.
			Audio->PlayUICue(EAHAudioCue::Objective, 0.7f, bComplete ? 1.5f : 0.75f);
		}
	}
}

void UAHLevelWidget::DrawFrame(FAHStoryFrame& Frame) const
{
	AHLevelPainter::Paint(Frame, View);
}
