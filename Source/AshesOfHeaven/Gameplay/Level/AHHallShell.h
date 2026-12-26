#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AHHallShell.generated.h"

class UMaterialInterface;
class USkyLightComponent;
class ULightComponent;

/**
 * The shelled buildings of the opening street, the station's roof and floor, the cover on the open
 * battlefield, and the Cathedral's stair, walkway and great hall. They are built from the repeating
 * pieces in Scripts/art (ModelStreet.py, ModelField.py, ModelHalls.py) around what the authored
 * levels already have.
 *
 * Buildings, cover and trees are solid. The rest is only ever seen: there the authored pieces and the
 * collision floor are still the solid ones. Sky light does not know about roofs at the lower quality
 * levels, so it is turned down while the player is indoors.
 */
UCLASS(NotPlaceable, Transient)
class ASHESOFHEAVEN_API AAHHallShell : public AActor
{
	GENERATED_BODY()

public:
	AAHHallShell();

	virtual void Tick(float DeltaSeconds) override;

	/** Lights the halls for somebody other than the player: the camera of a filmed scene. */
	void Watch(const FVector& Location);
	/** The player's place counts again, at once. */
	void StopWatching();

	/** Spawns the shell and puts everything up. Returns the number of pieces, 0 when this build has none. */
	static int32 Build(UWorld* World);

	/** Whether a piece, named as in Halls/Cathedral_Pier, came with this build. */
	static bool IsInstalled(const TCHAR* MeshPath);

	/** Where the Cathedral's hanging slabs carry a glyph. Empty when this build has no slabs. */
	static TArray<FVector> GetGlyphSpots();

	/** Whether a point is under one of the two roofs. */
	static bool IsUnderRoof(const FVector& Location);

	/** Component tag of the floors the tactical map draws as road. */
	static const FName MapRoadTag;

private:
	/** Change is the largest part of the way between outdoor and indoor light that may be gone. */
	void LightFor(const FVector& Location, float Change);
	int32 BuildStreet();
	int32 BuildField();
	int32 BuildCathedral();
	int32 BuildStation();
	/** @param MeshPath folder and name, as in Halls/Cathedral_Pier. A DrawDistance of 0 means always. */
	bool Place(const TCHAR* MeshPath, const FVector& Location, float Yaw = 0.0f, float DrawDistance = 0.0f);
	/** An unseen block that stops bodies and bullets. Enemies only path around it when told to. */
	void AddSolid(const FVector& Center, const FVector& HalfSize, float Yaw = 0.0f, bool bBlocksPaths = false);
	/** Marks a modelled floor as road for the tactical map. Nothing stands on it: the floor below is the solid one. */
	void AddMapFloor(const FVector& From, const FVector& To, float HalfWidth);
	void AddShaft(const FVector& From, const FVector& To);
	void AddLamp(const FVector& Location, const FLinearColor& Color, float Candelas, float Radius, TArray<TObjectPtr<ULightComponent>>& Group);
	void AddSign(const FVector& Location, const TCHAR* Text, float Size, const FColor& Color);

	UPROPERTY(Transient)
	TArray<TObjectPtr<ULightComponent>> StreetLights;

	UPROPERTY(Transient)
	TArray<TObjectPtr<ULightComponent>> CathedralLights;
	UPROPERTY(Transient)
	TArray<TObjectPtr<ULightComponent>> StairLights;

	UPROPERTY(Transient)
	TArray<TObjectPtr<ULightComponent>> StationLights;

	UPROPERTY(Transient)
	TObjectPtr<USkyLightComponent> SkyLight;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> SignMaterial;

	float OutdoorSkyIntensity = 0.0f;
	float IndoorAlpha = 0.0f;
	bool bWatched = false;
};
