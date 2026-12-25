#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AHHallShell.generated.h"

class UMaterialInterface;
class USkyLightComponent;
class ULightComponent;

/**
 * The Cathedral's great hall and the station roof, built from the repeating bays in
 * Scripts/art/ModelHalls.py around the columns and walls that the authored levels already have.
 *
 * It is only ever seen: the solid pieces are still the ones the player can reach. Sky light does not
 * know about roofs at the lower quality levels, so it is turned down while the player is indoors.
 */
UCLASS(NotPlaceable, Transient)
class ASHESOFHEAVEN_API AAHHallShell : public AActor
{
	GENERATED_BODY()

public:
	AAHHallShell();

	virtual void Tick(float DeltaSeconds) override;

	/** Spawns the shell and puts up both halls. Returns the number of pieces, 0 when this build has none. */
	static int32 Build(UWorld* World);

	/** Whether a point is under one of the two roofs. */
	static bool IsUnderRoof(const FVector& Location);

private:
	int32 BuildCathedral();
	int32 BuildStation();
	bool Place(const TCHAR* MeshName, const FVector& Location, float Yaw = 0.0f);
	void AddShaft(const FVector& From, const FVector& To);
	void AddLamp(const FVector& Location, const FLinearColor& Color, float Candelas, float Radius, TArray<TObjectPtr<ULightComponent>>& Group);
	void AddSign(const FVector& Location, const TCHAR* Text, float Size, const FColor& Color);

	UPROPERTY(Transient)
	TArray<TObjectPtr<ULightComponent>> CathedralLights;

	UPROPERTY(Transient)
	TArray<TObjectPtr<ULightComponent>> StationLights;

	UPROPERTY(Transient)
	TObjectPtr<USkyLightComponent> SkyLight;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> SignMaterial;

	float OutdoorSkyIntensity = 0.0f;
	float IndoorAlpha = 0.0f;
};
