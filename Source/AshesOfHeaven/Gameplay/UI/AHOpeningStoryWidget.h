#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Gameplay/Story/AHStoryPainter.h"
#include "AHOpeningStoryWidget.generated.h"

class UTexture2D;

/**
 * The opening of a new game on the screen: its clock, its keys and its pictures. The player
 * controller owns the camera, the sound and what happens afterwards.
 */
UCLASS()
class ASHESOFHEAVEN_API UAHOpeningStoryWidget : public UUserWidget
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
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
	void PaintText(FSlateWindowElementList& OutDrawElements, int32 LayerId, const FGeometry& Geometry, const FAHStoryText& Text) const;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> FillTexture;
	FSlateBrush FillBrush;
	/** Kept between frames so that its arrays are not allocated again for each one. */
	mutable FAHStoryFrame Frame;
	FString NextHint;
	FString SkipHint;
	float Time = 0.0f;
	float Local = 0.0f;
	int32 Scene = 0;
	bool bSkipped = false;
};
