#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Gameplay/Story/AHStoryPainter.h"
#include "AHFrameWidget.generated.h"

class UTexture2D;

/** Puts a FAHStoryFrame on the screen: the rendered pictures first, then the triangles, then the text. */
UCLASS(Abstract)
class ASHESOFHEAVEN_API UAHFrameWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeConstruct() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

	/** The frame is empty and has the size of the widget. */
	virtual void DrawFrame(FAHStoryFrame& Frame) const {}

	/** The level behind may not show, not even in the first moment when nothing can be drawn yet. */
	bool bCoversLevel = false;

	/** The frame shows rendered pictures, so they are loaded before the widget comes on the screen. */
	bool bShowsImages = false;

private:
	void PaintText(FSlateWindowElementList& OutDrawElements, int32 LayerId, const FGeometry& Geometry, const FAHStoryText& Text, float Opacity) const;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> FillTexture;
	FSlateBrush FillBrush;
	/** In the order of EAHStoryImage. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTexture2D>> Images;
	TArray<FSlateBrush> ImageBrushes;
	/** Kept between frames so that its arrays are not allocated again for each one. */
	mutable FAHStoryFrame Picture;
};
