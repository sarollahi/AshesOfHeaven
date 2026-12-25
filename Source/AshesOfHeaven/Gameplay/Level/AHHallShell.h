#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AHHallShell.generated.h"

class UMaterialInterface;
class USkyLightComponent;
class ULightComponent;

/**
 * The shelled buildings of the opening street, the station roof and the Cathedral's great hall. They
 * are built from the repeating pieces in Scripts/art (ModelStreet.py, ModelHalls.py) around the walls
 * and columns that the authored levels already have.
 *
 * Apart from the buildings it is only ever seen: the authored pieces are still the solid ones. Sky light does not
 * know about roofs at the lower quality levels, so it is turned down while the player is indoors.
 */
UCLASS(NotPlaceable, Transient)
class ASHESOFHEAVEN_API AAHHallShell : public AActor
{
	GENERATED_BODY()

public:
	AAHHallShell();

	virtual void Tick(float DeltaSeconds) override;

	/** Spawns the shell and puts everything up. Returns the number of pieces, 0 when this build has none. */
	static int32 Build(UWorld* World);

	/** Whether a point is under one of the two roofs. */
	static bool IsUnderRoof(const FVector& Location);

private:
	int32 BuildStreet();
	int32 BuildCathedral();
	int32 BuildStation();
	/** @param MeshPath folder and name, as in Halls/Cathedral_Pier. A DrawDistance of 0 means always. */
	bool Place(const TCHAR* MeshPath, const FVector& Location, float Yaw = 0.0f, float DrawDistance = 0.0f);
	void AddSolid(const FVector& Center, const FVector& HalfSize);
	void AddShaft(const FVector& From, const FVector& To);
	void AddLamp(const FVector& Location, const FLinearColor& Color, float Candelas, float Radius, TArray<TObjectPtr<ULightComponent>>& Group);
	void AddSign(const FVector& Location, const TCHAR* Text, float Size, const FColor& Color);

	UPROPERTY(Transient)
	TArray<TObjectPtr<ULightComponent>> StreetLights;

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
