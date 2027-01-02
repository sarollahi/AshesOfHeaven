#pragma once

#include "CoreMinimal.h"
#include "Gameplay/Combat/AHCombatantCharacter.h"
#include "AHCombatPlayerCharacter.generated.h"

class UInputComponent;
class UInputAction;
class AAHWeaponBase;
class UStaticMeshComponent;

UCLASS()
class ASHESOFHEAVEN_API AAHCombatPlayerCharacter : public AAHCombatantCharacter
{
	GENERATED_BODY()

public:
	AAHCombatPlayerCharacter();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Movement", meta=(ClampMin=100.0))
	float WalkSpeed = 420.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Movement", meta=(ClampMin=100.0))
	float SprintSpeed = 620.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Movement", meta=(ClampMin=100.0))
	float CrouchSpeed = 230.0f;

	/** Stride length per stance, in centimetres. Cadence is stride over current speed, so these
	 * are the numbers that decide whether the steps match the body: 145cm at the 420cm/s walk is
	 * 2.9 steps a second, which is a jog, which is what 420cm/s is. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Audio|Footsteps", meta=(ClampMin=20.0))
	float WalkStride = 145.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Audio|Footsteps", meta=(ClampMin=20.0))
	float SprintStride = 196.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Audio|Footsteps", meta=(ClampMin=20.0))
	float CrouchStride = 62.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Movement", meta=(ClampMin=0.0, ClampMax=1.0))
	float MilitaryAirControl = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Movement", meta=(ClampMin=0.0))
	float MantleDistance = 110.0f;

	/** Hip field of view that ADSFOV was tuned against. The camera itself uses the player's own
	 *  setting; this pair only fixes the zoom ratio. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera")
	float HipFOV = 90.0f;

	/** Aimed field of view at the default 90-degree hip setting. Scaled with the hip value, so
	 *  aiming gives the same zoom whatever the player picks. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera")
	float ADSFOV = 67.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapons")
	TSubclassOf<AAHWeaponBase> StartingWeaponClass;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Visual Target")
	TObjectPtr<UStaticMeshComponent> FirstPersonLeftGauntlet;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Visual Target")
	TObjectPtr<UStaticMeshComponent> FirstPersonRightGauntlet;

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void DoMove(float Right, float Forward) override;
	virtual void DoAim(float Yaw, float Pitch) override;
	virtual void DoJumpStart() override;
	virtual void DoJumpEnd() override;
	virtual float TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	void StartFire();
	void StopFire();
	void StartADS();
	void StopADS();
	void Reload();
	void StartSprint();
	void StopSprint();
	void StartCrouch();
	void StopCrouch();
	void Melee();
	void ThrowGrenade();
	void Interact();
	void NextWeapon();
	void PreviousWeapon();
	/** Shows the local weapon presentation after the opening curtain without exposing placeholder arms. */
	void SetFirstPersonPresentationVisible(bool bVisible);

	virtual void OnDeathStarted() override;

	bool IsSprinting() const { return bSprinting; }
	/** Centimetres per step in the current stance. The weapon bob walks with it. */
	float GetCurrentStride() const { return FootstepStride; }
	/** Field of view the camera is heading for, from the player's setting and the aim state. */
	float GetTargetFieldOfView() const;
	bool IsCrouchedForCombat() const { return bCrouched; }
	void SetGodMode(bool bEnabled) { bGodMode = bEnabled; }

protected:
	bool TryMantle();
	/** Drains colour and closes the edges in as health runs out, with a short pulse per hit. */
	void UpdateWoundedView(float DeltaSeconds);
	float HurtPulse = 0.0f;
	void RefreshMovementSpeed();

	bool bSprinting = false;

	/** The sprint footstep loop. A recorded running-feet loop replaces per-step one-shots
	 *  while sprinting: at sprint cadence a 6-second sample retriggered every step stacks
	 *  twenty deep, and a loop is what the recording actually is. Spawned lazily from the
	 *  palette's Player.Footstep.Run event; when that event is unbound the per-step path
	 *  keeps working untouched. */
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> SprintLoop;

	void UpdateSprintLoop();
	bool bCrouched = false;
	bool bGodMode = false;
	float LookInputEnableTime = 0.0f;
	int32 TicksSinceBeginPlay = 0;
};
