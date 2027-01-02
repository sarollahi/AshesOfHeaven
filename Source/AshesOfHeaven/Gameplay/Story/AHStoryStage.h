#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Gameplay/Story/AHStoryShots.h"
#include "AHStoryStage.generated.h"

class AAHHallShell;
class ACameraActor;
class UAnimSequence;
class ULightComponentBase;
class UMaterialInstanceDynamic;
class UPointLightComponent;

/**
 * One filmed scene in the running level: puts its people, vehicle, lights and smoke in place, keeps
 * them moving also while the game is paused, and holds the camera. Everything of the game that would
 * stand in the picture is hidden, and back where it was once this actor is destroyed.
 */
UCLASS(NotBlueprintable, NotPlaceable, Transient)
class ASHESOFHEAVEN_API AAHStoryStage : public AActor
{
	GENERATED_BODY()

public:
	AAHStoryStage();

	/** Returns nothing when there is no scene of that name. */
	static AAHStoryStage* Open(UWorld& World, const FString& ShotName, float Seconds);
	/** Shows the scene as it is at this time. Delta is how long the last picture was seen. */
	void Advance(float Time, float Delta);
	void Film(ACameraActor& Camera) const;

	const FString& GetShotName() const { return Shot.Name; }
	int32 GetCastSize() const { return Troupe.Num(); }
	/** Nothing where this build has nobody to play the part. */
	const AActor* GetCast(int32 Index) const { return Troupe[Index]; }

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void Build();
	AActor* SpawnRole(const FAHShotActor& Performer);
	void HideTheGame();
	/** Takes the light of the level down to what the scene wants, and gives it back. */
	void DimTheLevel();
	void LightTheLevel();
	/** Where a place of a light is now. */
	FVector GetLightPlace(const FAHShotLight& Light, const FVector& Offset) const;
	/** Writes to the log who cannot be seen when the scene opens, for whoever sets it up. */
	void ReportHiddenFaces() const;
	/** The ground under a place, or the place itself when there is none. */
	double FindGround(const FVector& At) const;
	void AdvanceEffects(float Delta) const;
	/** Roughly where the camera is, before anybody has moved. */
	FVector GetPlace() const;
	void Place(int32 Index, float Time, float Delta);

	FAHShot Shot;
	float Length = 6.0f;
	float Now = 0.0f;
	double WorldTime = 0.0;
	bool bPausedWorld = false;

	/** One for each of Shot.Actors; empty where this build has nobody to play it. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> Troupe;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimSequence>> Moves;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Eyes;
	/** One for each of Shot.Lights. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UPointLightComponent>> Lamps;
	/** Animations whose root is held in place only while this scene uses them. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimSequence>> HeldRoots;

	TArray<float> Speeds;
	/** How fast each animation runs, so that the feet keep up with the speed. */
	TArray<float> Rates;
	TArray<double> Grounds;
	/** The feet of everybody, and for creatures how the body stands above them. */
	TArray<FVector> Places;
	TArray<FTransform> Stances;
	struct FDimmed
	{
		TWeakObjectPtr<ULightComponentBase> Light;
		float Intensity = 0.0f;
		bool bVisible = true;
	};
	TArray<FDimmed> Dimmed;
	TArray<bool> Started;
	TArray<TWeakObjectPtr<AActor>> Hidden;
	TWeakObjectPtr<AAHHallShell> Halls;
};
