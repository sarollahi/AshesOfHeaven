#pragma once

#include "CoreMinimal.h"
#include "Gameplay/UI/AHFrameWidget.h"
#include "Gameplay/UI/AHLevelPainter.h"
#include "AHLevelWidget.generated.h"

/** Tells the player which level this is, what its goal is, where it ends, and when it is done. */
UCLASS()
class ASHESOFHEAVEN_API UAHLevelWidget : public UAHFrameWidget
{
	GENERATED_BODY()

public:
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	const FAHLevelView& GetView() const { return View; }
	const FAHLevelBanner& GetBanner() const { return Banner; }

protected:
	virtual void DrawFrame(FAHStoryFrame& Frame) const override;

private:
	FAHLevelBanner Banner;
	FAHLevelView View;
	double LastWorldTime = -1.0;
};
