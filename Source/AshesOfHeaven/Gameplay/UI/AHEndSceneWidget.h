#pragma once

#include "CoreMinimal.h"
#include "Gameplay/Story/AHEndScenePainter.h"
#include "Gameplay/UI/AHFrameWidget.h"
#include "AHEndSceneWidget.generated.h"

/**
 * The scene at the end of a level or of a life on the screen: its clock, its key and its picture.
 * The player controller owns everything else, the same way as for the opening story.
 */
UCLASS()
class ASHESOFHEAVEN_API UAHEndSceneWidget : public UAHFrameWidget
{
	GENERATED_BODY()

public:
	UAHEndSceneWidget(const FObjectInitializer& ObjectInitializer);

	void Begin(const FAHEndView& InView);
	void Advance(float Seconds);
	/** The picture is over; what is left is a black screen that opens on the game again. */
	bool IsOver() const { return View.Time >= View.Length; }
	bool IsGone() const { return View.Time >= View.Length + AHEndScenes::LeaveSeconds; }
	void SetHint(const FString& InHint) { View.Hint = InHint; }
	const FAHEndView& GetView() const { return View; }

protected:
	virtual void NativeConstruct() override;
	virtual void DrawFrame(FAHStoryFrame& Frame) const override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
	void Skip();

	FAHEndView View;
};
