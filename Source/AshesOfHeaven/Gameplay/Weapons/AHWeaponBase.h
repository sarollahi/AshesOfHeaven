#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Gameplay/Combat/AHGameplayTypes.h"
#include "NiagaraSystem.h"
#include "AHWeaponBase.generated.h"

class USceneComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class UPointLightComponent;
class UNiagaraComponent;
class USoundBase;
class AAHCombatantCharacter;
struct FStreamableHandle;
struct FAHEnemyLoadout;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FAHWeaponAmmoChangedDelegate, const FAHAmmoState&, Ammo);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FAHWeaponEventDelegate);

/** What a round did, for hit confirmation. World and corpse hits confirm nothing. */
enum class EAHShotResult : uint8
{
	NoTarget,
	Hit,
	Headshot,
	Kill
};

UCLASS(Blueprintable)
class ASHESOFHEAVEN_API AAHWeaponBase : public AActor
{
	GENERATED_BODY()

public:
	AAHWeaponBase();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<USkeletalMeshComponent> WeaponMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<UStaticMeshComponent> CapacitorMesh;

	/** One frame-scale burst of light per round. Works with no effect assets installed. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<UPointLightComponent> MuzzleLight;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon")
	FName WeaponId = FName(TEXT("M91_Revenant"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon")
	FText DisplayName = FText::FromString(TEXT("M91 REVENANT"));

	/** Prevents the carrying corpse from cleanup until this authored pickup is looted. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon")
	bool bImportantCorpseLoot = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon", meta=(ClampMin=1))
	int32 MagazineCapacity = 36;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon", meta=(ClampMin=0))
	int32 ReserveCapacity = 180;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon", meta=(ClampMin=1.0))
	float RoundsPerMinute = 700.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon", meta=(ClampMin=0.0))
	float BodyDamage = 24.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon", meta=(ClampMin=1.0))
	float HeadshotMultiplier = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon", meta=(ClampMin=0.0))
	float MaxRange = 20000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon", meta=(ClampMin=0.0))
	float FalloffStart = 5000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon", meta=(ClampMin=0.0))
	float FalloffEnd = 16000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon", meta=(ClampMin=0.0))
	float HipSpreadDegrees = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon", meta=(ClampMin=0.0))
	float ADSSpreadDegrees = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon", meta=(ClampMin=0.0))
	float VerticalRecoil = 0.7f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon", meta=(ClampMin=0.0))
	float HorizontalRecoil = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon", meta=(ClampMin=0.0))
	float ReloadDuration = 1.65f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Audio")
	TObjectPtr<USoundBase> ShotSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Audio")
	TObjectPtr<USoundBase> ReloadSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Audio")
	TObjectPtr<USoundBase> EmptySound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Audio")
	TObjectPtr<USoundBase> ImpactSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="VFX")
	TObjectPtr<UNiagaraSystem> MuzzleFlashEffect;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="VFX")
	TObjectPtr<UNiagaraSystem> ImpactEffect;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="VFX")
	TObjectPtr<UNiagaraSystem> TracerEffect;

	/** Used when no loadout supplies an effect, which today is every weapon in the game. The
	 *  flash comes from the NW_MuzzleFX pack, which is not in source control: a checkout without
	 *  it still gets MuzzleLight. */
	UPROPERTY(EditDefaultsOnly, Category="VFX")
	TSoftObjectPtr<UNiagaraSystem> DefaultMuzzleFlash;

	UPROPERTY(EditDefaultsOnly, Category="VFX")
	TSoftObjectPtr<UNiagaraSystem> DefaultImpact;

	/** Peak candelas. Erebus is keyed around 320 lux, so this has to be large to register at all. */
	UPROPERTY(EditDefaultsOnly, Category="VFX", meta=(ClampMin=0.0))
	float MuzzleLightIntensity = 1400.0f;

	UPROPERTY(EditDefaultsOnly, Category="VFX", meta=(ClampMin=0.01))
	float MuzzleFlashSeconds = 0.05f;

	UPROPERTY(BlueprintAssignable, Category="Weapon")
	FAHWeaponAmmoChangedDelegate OnAmmoChanged;

	UPROPERTY(BlueprintAssignable, Category="Weapon")
	FAHWeaponEventDelegate OnShot;

	UPROPERTY(BlueprintAssignable, Category="Weapon")
	FAHWeaponEventDelegate OnReloaded;

	UPROPERTY(BlueprintAssignable, Category="Weapon")
	FAHWeaponEventDelegate OnReloadStarted;

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Applies presentation assets already made resident by the owning enemy lease. */
	void ApplyStreamedLoadout(const FAHEnemyLoadout& Loadout);

	void SetWeaponActive(bool bActive);
	/** Hides only the local first-person mesh while retaining weapon/gameplay state. */
	void SetLocalPresentationVisible(bool bVisible);
	void StartFire();
	void StopFire();
	void Reload();

	UFUNCTION(BlueprintPure, Category="Weapon")
	bool IsReloading() const { return bIsReloading; }

	/** 0..1 through the current reload, or -1 when not reloading. */
	UFUNCTION(BlueprintPure, Category="Weapon")
	float GetReloadProgress() const;

	UFUNCTION(BlueprintPure, Category="Weapon")
	bool IsFiring() const { return bWantsToFire; }

	UFUNCTION(BlueprintPure, Category="Weapon")
	const FAHAmmoState& GetAmmoState() const { return Ammo; }

	void SetAmmoState(const FAHAmmoState& SavedAmmo);
	void AddReserveAmmo(int32 Amount);
	AAHCombatantCharacter* GetCombatantOwner() const;

protected:
	/** Where the weapon sits relative to the camera while no hand socket exists (greybox).
	 * Tuned against References/ArtTargets/01_Erebus_Battlefield.png: lower-right quadrant,
	 * clearly visible but secondary to the world, not pinned to the screen edge. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	FVector FirstPersonHoldOffset = FVector(42.0f, 19.0f, -23.0f);

	/** SKM_Rifle is authored with its length along Y, so it needs a quarter turn to aim down X.
	 * The slight pitch raises the muzzle line toward the crosshair like the reference framing. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	FRotator FirstPersonHoldRotation = FRotator(-6.0f, -90.0f, 0.0f);

	/** Greybox fallback pose used when a third-person hand socket is unavailable. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	FVector ThirdPersonHoldOffset = FVector(20.0f, 24.0f, 42.0f);

	/** The greybox rifle is authored along Y and must face the character's forward axis. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	FRotator ThirdPersonHoldRotation = FRotator(0.0f, -90.0f, 0.0f);

	/** Keep the prototype rifle readable without occupying the lower-right third of the view. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	FVector FirstPersonHoldScale = FVector(0.56f);

	/** How far in front of the eye the weapon sits on the sights. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	float AimForwardOffset = 34.0f;

	/** Gap left between the top of the sights and the centre of the view. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	float AimSightClearance = 0.4f;

	USceneComponent* GetFirstPersonHoldParent(AAHCombatantCharacter* Combatant, USkeletalMeshComponent* AttachTarget) const;

	bool bUsingFirstPersonHold = false;
	bool bUsingThirdPersonHold = false;
	bool bLocalPresentationVisible = true;
	bool bHasStreamedLoadout = false;
	TSharedPtr<FStreamableHandle> LegacyPresentationHandle;

	/** Player only: aim, bob, sway, sprint, reload and recoil, all from AHViewmodel::Evaluate. */
	void UpdateFirstPersonPose(float DeltaSeconds);
	float AimAlpha = 0.0f;
	float SprintAlpha = 0.0f;
	float BobPhase = 0.0f;
	float BobStrength = 0.0f;
	float KickAlpha = 0.0f;
	FRotator Sway = FRotator::ZeroRotator;
	FRotator LastViewRotation = FRotator::ZeroRotator;
	bool bHasLastViewRotation = false;

	void RequestDefaultEffectsAsync();
	void HandleDefaultEffectsLoaded();
	void PlayMuzzleFlash();
	void UpdateMuzzleFlash(float DeltaSeconds);
	void PlayImpactEffect(const FHitResult& Hit);
	TSharedPtr<FStreamableHandle> DefaultEffectsHandle;
	/** One reused component. The flash must never outlive its shot whatever the asset's own
	 *  loop settings say, and at 700 rounds a minute a fresh component per round adds up. */
	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> MuzzleFlashComponent;
	float MuzzleFlashRemaining = 0.0f;

	FRotator GetRestRotation() const;
	void RequestLegacyPresentationAsync();
	void HandleLegacyPresentationLoaded();

	virtual void FireShot();
	void FinishReload();
	float GetDamageAtDistance(float Distance) const;

	FAHAmmoState Ammo;
	FTimerHandle FireTimer;
	FTimerHandle ReloadTimer;
	bool bWantsToFire = false;
	bool bIsReloading = false;
	bool bWeaponActive = false;
};
