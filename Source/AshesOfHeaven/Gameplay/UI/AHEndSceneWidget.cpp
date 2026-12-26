#include "Gameplay/UI/AHEndSceneWidget.h"

#include "AshesOfHeavenPlayerController.h"
#include "InputCoreTypes.h"

UAHEndSceneWidget::UAHEndSceneWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(true);
}

void UAHEndSceneWidget::Begin(const FAHEndView& InView)
{
	View = InView;
	Advance(0.0f);
}

void UAHEndSceneWidget::Advance(float Seconds)
{
	View.Time += FMath::Max(0.0f, Seconds);
	// The fades and a dying player let the level show through; a drawn picture never does.
	bCoversLevel = View.Time >= 0.0f && !IsOver() && View.Picture != EAHEndPicture::Fallen;
}

void UAHEndSceneWidget::NativeConstruct()
{
	Super::NativeConstruct();
	const bool bBackdrop = AHEndScenes::IsBackdrop(View.Picture);
	SetVisibility(bBackdrop ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Visible);
	if (!bBackdrop)
	{
		const AAshesOfHeavenPlayerController* Controller = Cast<AAshesOfHeavenPlayerController>(GetOwningPlayer());
		View.Hint = Controller && Controller->ShouldUseTouchControls() ? TEXT("TAP   CONTINUE") : TEXT("SPACE   CONTINUE");
	}
}

void UAHEndSceneWidget::Skip()
{
	// The shot or the button that ended the level must not end the scene as well.
	if (View.Time >= AHEndScenes::DeafSeconds && !IsOver())
	{
		View.Time = View.Length;
	}
}

FReply UAHEndSceneWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key.IsGamepadKey())
	{
		View.Hint = TEXT("A   CONTINUE");
	}
	if (!InKeyEvent.IsRepeat() && (Key == EKeys::SpaceBar || Key == EKeys::Enter || Key == EKeys::Escape || Key == EKeys::E
		|| Key == EKeys::Gamepad_FaceButton_Bottom || Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::Gamepad_Special_Right))
	{
		Skip();
	}
	return FReply::Handled();
}

FReply UAHEndSceneWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	Skip();
	return FReply::Handled();
}

void UAHEndSceneWidget::DrawFrame(FAHStoryFrame& Frame) const
{
	AHEndScenePainter::Paint(Frame, View);
}
