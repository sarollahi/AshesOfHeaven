#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Gameplay/Map/AHMapCanvas.h"
#include "AHFieldMapWidget.generated.h"

class UAHTacticalMapSubsystem;

/** The full map. The world is paused while it is open. */
UCLASS()
class ASHESOFHEAVEN_API UAHFieldMapWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UAHFieldMapWidget(const FObjectInitializer& ObjectInitializer);

	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

protected:
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnKeyUp(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnAnalogValueChanged(const FGeometry& InGeometry, const FAnalogInputEvent& InAnalogEvent) override;
	virtual FReply NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
	const UAHTacticalMapSubsystem* GetMap() const;
	/** The level the player is in, or INDEX_NONE. */
	int32 GetLevel() const;
	/** Zooms so that the ground under Anchor stays under it. */
	void ZoomBy(float Factor, const FVector2f& Anchor);
	void KeepInView();
	void PaintGrid(FAHMapCanvas& Canvas, const UAHTacticalMapSubsystem& Map, const FVector2f& Min, const FVector2f& Max) const;
	void PaintMission(FAHMapCanvas& Canvas, const UAHTacticalMapSubsystem& Map, const FVector2f& Min, const FVector2f& Max) const;
	void PaintLegend(FAHMapCanvas& Canvas, const FVector2f& Screen) const;

	FAHMapView View;
	FVector2f PanelMin = FVector2f::ZeroVector;
	FVector2f PanelMax = FVector2f::ZeroVector;
	FVector2f Stick = FVector2f::ZeroVector;
	float StickZoom = 0.0f;
	TSet<FKey> Held;
	/** The key whose release closes the map. */
	FKey ClosingKey;
	bool bPlaced = false;
	bool bDragging = false;
	float Opening = 0.0f;
};
