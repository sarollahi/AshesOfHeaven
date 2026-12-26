#pragma once

#include "CoreMinimal.h"
#include "Gameplay/UI/AHFrameWidget.h"
#include "AHOpeningStoryWidget.generated.h"

/**
 * The opening of a new game on the screen: its clock, its keys and its pictures. The player
 * controller owns the camera, the sound and what happens afterwards.
 */
UCLASS()
class ASHESOFHEAVEN_API UAHOpeningStoryWidget : public UAHFrameWidget
{
	GENERATED_BODY()

public:
	UAHOpeningStoryWidget(const FObjectInitializer& ObjectInitializer);

	/** Moves the story on. Called with the time that passed in the world, so both stop together. */
	void Advance(float Seconds);
	void NextScene();
	void Skip();

	bool IsFinished() const { return Scene == INDEX_NONE; }
	bool WasSkipped() const { return bSkipped; }
	/** INDEX_NONE once the story is over. */
	int32 GetScene() const { return Scene; }
	/** Seconds into the current scene. */
	float GetSceneTime() const { return Local; }

protected:
	virtual void NativeConstruct() override;
	virtual void DrawFrame(FAHStoryFrame& Frame) const override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
	FString NextHint;
	FString SkipHint;
	float Time = 0.0f;
	float Local = 0.0f;
	int32 Scene = 0;
	bool bSkipped = false;
};
