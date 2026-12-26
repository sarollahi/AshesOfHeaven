#include "Gameplay/UI/AHOpeningStoryWidget.h"

#include "AshesOfHeavenPlayerController.h"
#include "InputCoreTypes.h"

namespace
{
	/** A press that belongs to the menu must not already turn the first page. */
	constexpr float StoryDeafSeconds = 0.4f;
}

UAHOpeningStoryWidget::UAHOpeningStoryWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(true);
	bCoversLevel = true;
	bShowsImages = true;
	NextHint = TEXT("SPACE   NEXT");
	SkipHint = TEXT("ESC   SKIP STORY");
}

void UAHOpeningStoryWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::Visible);
	const AAshesOfHeavenPlayerController* Controller = Cast<AAshesOfHeavenPlayerController>(GetOwningPlayer());
	if (Controller && Controller->ShouldUseTouchControls())
	{
		NextHint = TEXT("TAP   NEXT");
		SkipHint = TEXT("SKIP STORY");
	}
}

void UAHOpeningStoryWidget::Advance(float Seconds)
{
	if (IsFinished())
	{
		return;
	}
	Time += FMath::Max(0.0f, Seconds);
	AHOpeningStory::FindScene(Time, Scene, Local);
}

void UAHOpeningStoryWidget::NextScene()
{
	if (!IsFinished())
	{
		Time = AHOpeningStory::GetSceneStart(Scene + 1);
		AHOpeningStory::FindScene(Time, Scene, Local);
	}
}

void UAHOpeningStoryWidget::Skip()
{
	if (!IsFinished())
	{
		bSkipped = true;
		Time = AHOpeningStory::GetLength();
		AHOpeningStory::FindScene(Time, Scene, Local);
	}
}

FReply UAHOpeningStoryWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (InKeyEvent.IsRepeat() || Time < StoryDeafSeconds)
	{
		return FReply::Handled();
	}
	if (Key.IsGamepadKey())
	{
		NextHint = TEXT("A   NEXT");
		SkipHint = TEXT("B   SKIP STORY");
	}
	if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::Gamepad_Special_Right)
	{
		Skip();
	}
	else if (Key == EKeys::SpaceBar || Key == EKeys::Enter || Key == EKeys::Right || Key == EKeys::E
		|| Key == EKeys::Gamepad_FaceButton_Bottom || Key == EKeys::Gamepad_DPad_Right)
	{
		NextScene();
	}
	return FReply::Handled();
}

FReply UAHOpeningStoryWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (Time < StoryDeafSeconds)
	{
		return FReply::Handled();
	}
	// The corner that says so skips; a touch arrives here as well.
	const FVector2f At(InGeometry.AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition()));
	const FVector2f Size(InGeometry.GetLocalSize());
	if (AHStoryPainter::IsOnSkip(Size, At))
	{
		Skip();
	}
	else
	{
		NextScene();
	}
	return FReply::Handled();
}

void UAHOpeningStoryWidget::DrawFrame(FAHStoryFrame& Frame) const
{
	AHStoryPainter::Paint(Frame, Scene, Local, NextHint, SkipHint);
}
