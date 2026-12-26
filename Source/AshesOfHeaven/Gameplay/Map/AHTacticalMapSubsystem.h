#pragma once

#include "CoreMinimal.h"
#include "Async/Future.h"
#include "Gameplay/Map/AHMapPainter.h"
#include "Styling/SlateBrush.h"
#include "Subsystems/WorldSubsystem.h"
#include "AHTacticalMapSubsystem.generated.h"

class APawn;
class UPrimitiveComponent;
class UTexture2D;

enum class EAHMapContact : uint8
{
	Friendly,
	Hostile,
	Vehicle
};

/** Somebody the player knows about, where they were last known to be. */
struct FAHMapContact
{
	TWeakObjectPtr<AActor> Actor;
	FVector Location = FVector::ZeroVector;
	float Yaw = 0.0f;
	EAHMapContact Type = EAHMapContact::Friendly;
	double LastSeen = 0.0;
	/** 1 while in view, fading to 0 once sight is lost. */
	float Certainty = 1.0f;
};

struct FAHMapPlace
{
	const TCHAR* Name;
	FVector2D Location;
};

/**
 * The map of the level the player is in, measured from the level itself.
 *
 * Once the scenery is built, a downward trace per cell records what stands where and how tall it
 * is, and a body-sized overlap records where the player fits. The work is cut into slices of a few
 * milliseconds and mostly happens behind the front end. AHMapPainter turns the result into the
 * picture on a worker thread, so the map can never disagree with the level.
 */
UCLASS()
class ASHESOFHEAVEN_API UAHTacticalMapSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickableWhenPaused() const override { return true; }

	/** Starts measuring. Call when every wall is in place. */
	void BeginSurvey();
	/** Measures the rest in one go. For tests. */
	void FinishSurveyNow();
	bool IsSurveyComplete() const { return bSurveyStarted && NextRow >= Survey.Height; }
	const FAHMapSurvey& GetSurvey() const { return Survey; }

	bool IsMapReady() const { return MapTexture != nullptr; }
	const FSlateBrush& GetMapBrush() const { return MapBrush; }
	const FSlateBrush& GetFillBrush() const { return FillBrush; }
	FVector2D GetMapMin() const;
	FVector2D GetMapSize() const;

	const TArray<FAHMapContact>& GetContacts() const { return Contacts; }

	/** Where the mission wants this pawn to go now. False while the order is to hold. */
	bool FindObjective(const APawn* Pawn, FVector& OutLocation) const;

	/** Squares of 25 m, lettered north to south and numbered west to east. */
	static constexpr float GridSpacing = 2500.0f;
	FString GetGridReference(const FVector& Location) const;
	static TConstArrayView<FAHMapPlace> GetPlaces();
	static EAHMapKind ClassifyMesh(const FString& MeshName);

private:
	void SurveyRow(int32 Row);
	/** Where the player walks under a roof or a beam, puts the floor on the map instead. */
	void SurveyUnderRoofs();
	void StartPainting();
	void CreateMapTexture(const TArray<FColor>& Pixels);
	void UpdateContacts();

	static constexpr int32 PixelsPerCell = 2;

	FAHMapSurvey Survey;
	TMap<const UPrimitiveComponent*, EAHMapKind> Kinds;
	TArray<TWeakObjectPtr<const AActor>> Ignored;
	int32 NextRow = 0;
	double SurveySeconds = 0.0;
	bool bSurveyStarted = false;
	TFuture<TArray<FColor>> Painting;
	float ContactElapsed = 0.0f;
	TArray<FAHMapContact> Contacts;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> MapTexture;
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> FillTexture;
	UPROPERTY(Transient)
	FSlateBrush MapBrush;
	UPROPERTY(Transient)
	FSlateBrush FillBrush;
};
