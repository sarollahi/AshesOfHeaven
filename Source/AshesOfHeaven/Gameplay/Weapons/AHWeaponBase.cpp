#include "Gameplay/Weapons/AHWeaponBase.h"
#include "AshesOfHeaven.h"
#include "Gameplay/Characters/AHCombatPlayerCharacter.h"
#include "Gameplay/Combat/AHCombatantCharacter.h"
#include "Gameplay/Weapons/AHViewmodelPose.h"
#include "Platform/AHPlayerPreferences.h"
#include "EngineUtils.h"
#include "Gameplay/AI/AHCombatAIController.h"
#include "Gameplay/Audio/AHAudioSubsystem.h"
#include "Gameplay/Enemies/AHEnemyDefinition.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Engine/DamageEvents.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

namespace AHWeaponFinish
{
	/** The metal's stains are placed in the world, so on something carried they would slide across it. */
	void Apply(USkeletalMeshComponent& Mesh, UMaterialInterface& Material)
	{
		for (int32 Index = 0; Index < Mesh.GetNumMaterials(); ++Index)
		{
			if (UMaterialInstanceDynamic* Finish = Mesh.CreateDynamicMaterialInstance(Index, &Material))
			{
				Finish->SetScalarParameterValue(TEXT("GrimeAmount"), 0.0f);
				Finish->SetScalarParameterValue(TEXT("WearAmount"), 0.0f);
			}
		}
	}
}

AAHWeaponBase::AAHWeaponBase()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("WeaponRoot"));
	WeaponMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("WeaponMesh"));
	WeaponMesh->SetupAttachment(RootComponent);
	WeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WeaponMesh->SetOnlyOwnerSee(true);
	// Without this the rifle draws at world scale and fills the view. First person primitives
	// use the camera's FirstPersonFieldOfView/FirstPersonScale, which is what makes a held
	// weapon read at the right size.
	WeaponMesh->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
	CapacitorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MagneticCapacitor"));
	CapacitorMesh->SetupAttachment(WeaponMesh);
	CapacitorMesh->SetRelativeLocation(FVector(0.0f, -28.0f, -8.0f));
	CapacitorMesh->SetRelativeScale3D(FVector(0.18f, 0.62f, 0.10f));
	CapacitorMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CapacitorMesh->SetOnlyOwnerSee(true);
	CapacitorMesh->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
	DefaultMuzzleFlash = TSoftObjectPtr<UNiagaraSystem>(
		FSoftObjectPath(TEXT("/Game/NW_MuzzleFX/Particle_FX/FXS_NS_MuzzleFlash_02.FXS_NS_MuzzleFlash_02")));
	DefaultImpact = TSoftObjectPtr<UNiagaraSystem>(
		FSoftObjectPath(TEXT("/Game/Ashes/VFX/NS_ImpactSparks.NS_ImpactSparks")));
	MuzzleLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("MuzzleLight"));
	MuzzleLight->SetupAttachment(WeaponMesh);
	MuzzleLight->SetMobility(EComponentMobility::Movable);
	MuzzleLight->SetIntensityUnits(ELightUnits::Candelas);
	MuzzleLight->SetIntensity(0.0f);
	MuzzleLight->SetAttenuationRadius(1100.0f);
	MuzzleLight->SetLightColor(FLinearColor(1.0f, 0.62f, 0.28f));
	// A shadow-casting light that exists for three frames costs a shadow setup every shot.
	MuzzleLight->SetCastShadows(false);
	MuzzleLight->SetVisibility(false);
}

namespace
{
	/** Every hostile AI inside Radius of a shot goes to look. Mirrors the grenade notify: a
	 *  direct call rather than a hearing sense, because nothing here listens for stimuli. */
	void NotifyNearbyAIOfShot(AAHCombatantCharacter* Shooter, float Radius)
	{
		if (!Shooter || !Shooter->GetWorld())
		{
			return;
		}
		const FVector ShotLocation = Shooter->GetActorLocation();
		const float RadiusSquared = FMath::Square(Radius);
		for (TActorIterator<AAHCombatantCharacter> It(Shooter->GetWorld()); It; ++It)
		{
			AAHCombatantCharacter* Listener = *It;
			if (!Listener || Listener == Shooter || Listener->IsCombatantDead())
			{
				continue;
			}
			if (FVector::DistSquared(Listener->GetActorLocation(), ShotLocation) > RadiusSquared)
			{
				continue;
			}
			if (AAHCombatAIController* AI = Cast<AAHCombatAIController>(Listener->GetController()))
			{
				AI->ReactToGunshot(ShotLocation, Shooter);
			}
		}
	}
}

void AAHWeaponBase::BeginPlay()
{
	Super::BeginPlay();
	if (!bHasStreamedLoadout)
	{
		RequestLegacyPresentationAsync();
	}
	RequestDefaultEffectsAsync();
	Ammo.MagazineCapacity = MagazineCapacity;
	Ammo.ReserveCapacity = ReserveCapacity;
	Ammo.Magazine = MagazineCapacity;
	Ammo.Reserve = ReserveCapacity;
	OnAmmoChanged.Broadcast(Ammo);
}

void AAHWeaponBase::ApplyStreamedLoadout(const FAHEnemyLoadout& Loadout)
{
	bHasStreamedLoadout = true;
	if (LegacyPresentationHandle.IsValid() && !LegacyPresentationHandle->HasLoadCompleted())
	{
		LegacyPresentationHandle->CancelHandle();
	}
	LegacyPresentationHandle.Reset();
	if (WeaponMesh)
	{
		if (USkeletalMesh* Mesh = Loadout.WeaponMesh.Get()) WeaponMesh->SetSkeletalMesh(Mesh);
		if (UMaterialInterface* Material = Loadout.WeaponMaterial.Get())
		{
			AHWeaponFinish::Apply(*WeaponMesh, *Material);
		}
	}
	if (CapacitorMesh)
	{
		if (UStaticMesh* Mesh = Loadout.CapacitorMesh.Get()) CapacitorMesh->SetStaticMesh(Mesh);
		if (UMaterialInterface* Material = Loadout.CapacitorMaterial.Get()) CapacitorMesh->SetMaterial(0, Material);
	}
	ShotSound = Loadout.ShotSound.Get();
	// Without a sound of its own the weapon uses the palette's.
	const auto OwnSound = [](const TSoftObjectPtr<USoundBase>& Sound) -> USoundBase*
	{
		return UAHAudioSubsystem::IsRealSound(Sound.ToSoftObjectPath()) ? Sound.Get() : nullptr;
	};
	ReloadSound = OwnSound(Loadout.ReloadSound);
	EmptySound = OwnSound(Loadout.EmptySound);
	ImpactSound = OwnSound(Loadout.ImpactSound);
	// No authored loadout sets either effect yet. Assigning them unconditionally replaced the
	// defaults with null and left every enemy rifle firing without a flash.
	if (UNiagaraSystem* Flash = Loadout.MuzzleFlashEffect.Get())
	{
		MuzzleFlashEffect = Flash;
	}
	if (UNiagaraSystem* Impact = Loadout.ImpactEffect.Get())
	{
		ImpactEffect = Impact;
	}
}

void AAHWeaponBase::RequestLegacyPresentationAsync()
{
	const TArray<FSoftObjectPath> Paths {
		FSoftObjectPath(TEXT("/Game/Weapons/Rifle/Meshes/SKM_Rifle.SKM_Rifle")),
		FSoftObjectPath(TEXT("/Game/Ashes/Materials/Instances/MI_HumanMetal_Dark.MI_HumanMetal_Dark")),
		FSoftObjectPath(TEXT("/Game/Ashes/Presentation/Meshes/SM_AH_Cube.SM_AH_Cube")),
		FSoftObjectPath(TEXT("/Game/Weapons/Rifle/Materials/M_Rifle.M_Rifle")),
		FSoftObjectPath(TEXT("/Game/Ashes/Audio/Weapons/M91/SC_M91_Fire.SC_M91_Fire"))
	};
	LegacyPresentationHandle = UAssetManager::GetStreamableManager().RequestAsyncLoad(
		Paths, FStreamableDelegate::CreateUObject(this, &ThisClass::HandleLegacyPresentationLoaded));
}

void AAHWeaponBase::HandleLegacyPresentationLoaded()
{
	if (bHasStreamedLoadout)
	{
		return;
	}
	if (WeaponMesh)
	{
		WeaponMesh->SetSkeletalMesh(Cast<USkeletalMesh>(FSoftObjectPath(
			TEXT("/Game/Weapons/Rifle/Meshes/SKM_Rifle.SKM_Rifle")).ResolveObject()));
		if (UMaterialInterface* Material = Cast<UMaterialInterface>(FSoftObjectPath(
			TEXT("/Game/Ashes/Materials/Instances/MI_HumanMetal_Dark.MI_HumanMetal_Dark")).ResolveObject()))
		{
			AHWeaponFinish::Apply(*WeaponMesh, *Material);
		}
	}
	if (CapacitorMesh)
	{
		CapacitorMesh->SetStaticMesh(Cast<UStaticMesh>(FSoftObjectPath(
			TEXT("/Game/Ashes/Presentation/Meshes/SM_AH_Cube.SM_AH_Cube")).ResolveObject()));
		CapacitorMesh->SetMaterial(0, Cast<UMaterialInterface>(FSoftObjectPath(
			TEXT("/Game/Weapons/Rifle/Materials/M_Rifle.M_Rifle")).ResolveObject()));
	}
	ShotSound = Cast<USoundBase>(FSoftObjectPath(
		TEXT("/Game/Ashes/Audio/Weapons/M91/SC_M91_Fire.SC_M91_Fire")).ResolveObject());
	LegacyPresentationHandle.Reset();
}

void AAHWeaponBase::RequestDefaultEffectsAsync()
{
	// Separate from the mesh request on purpose: a missing optional effect pack must not be able
	// to delay or fail the load that makes the weapon itself visible.
	TArray<FSoftObjectPath> Paths;
	for (const TSoftObjectPtr<UNiagaraSystem>* Effect : { &DefaultMuzzleFlash, &DefaultImpact })
	{
		if (!Effect->IsNull() && FPackageName::DoesPackageExist(Effect->GetLongPackageName()))
		{
			Paths.Add(Effect->ToSoftObjectPath());
		}
	}
	if (Paths.Num() > 0)
	{
		DefaultEffectsHandle = UAssetManager::GetStreamableManager().RequestAsyncLoad(
			Paths, FStreamableDelegate::CreateUObject(this, &ThisClass::HandleDefaultEffectsLoaded));
	}
}

void AAHWeaponBase::HandleDefaultEffectsLoaded()
{
	// A loadout that brings its own effect wins, whichever of the two finished first.
	if (!MuzzleFlashEffect)
	{
		MuzzleFlashEffect = DefaultMuzzleFlash.Get();
	}
	if (!ImpactEffect)
	{
		ImpactEffect = DefaultImpact.Get();
	}
	DefaultEffectsHandle.Reset();
}

FRotator AAHWeaponBase::GetRestRotation() const
{
	if (bUsingFirstPersonHold)
	{
		return FirstPersonHoldRotation;
	}
	return bUsingThirdPersonHold ? ThirdPersonHoldRotation : FRotator::ZeroRotator;
}

void AAHWeaponBase::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateMuzzleFlash(DeltaSeconds);
	if (bUsingFirstPersonHold)
	{
		UpdateFirstPersonPose(DeltaSeconds);
	}
	else if (WeaponMesh)
	{
		// Recoil settles back to the rest pose. With a hand socket that rest pose is zero,
		// because the socket already orients the weapon; without one it is the hold rotation,
		// otherwise this would drag the weapon back to the mesh's own axes every frame.
		const FRotator RestRotation = GetRestRotation();
		const FRotator Current = WeaponMesh->GetRelativeRotation();
		WeaponMesh->SetRelativeRotation(FMath::RInterpTo(Current, RestRotation, DeltaSeconds, 14.0f));
	}
}

void AAHWeaponBase::UpdateFirstPersonPose(float DeltaSeconds)
{
	const AAHCombatantCharacter* Combatant = GetCombatantOwner();
	if (!WeaponMesh || !Combatant || DeltaSeconds <= UE_KINDA_SMALL_NUMBER)
	{
		return;
	}

	const AAHCombatPlayerCharacter* Player = Cast<AAHCombatPlayerCharacter>(Combatant);
	const UCharacterMovementComponent* Movement = Combatant->GetCharacterMovement();
	const float Speed = Combatant->GetVelocity().Size2D();
	const bool bAiming = Combatant->IsAimingDownSights() && !bIsReloading;
	const bool bSprintPose = Player && Player->IsSprinting() && Speed > 100.0f && !bAiming && !bIsReloading && !bWantsToFire;

	AimAlpha = FMath::FInterpTo(AimAlpha, bAiming ? 1.0f : 0.0f, DeltaSeconds, 14.0f);
	SprintAlpha = FMath::FInterpTo(SprintAlpha, bSprintPose ? 1.0f : 0.0f, DeltaSeconds, 9.0f);
	KickAlpha = FMath::FInterpTo(KickAlpha, 0.0f, DeltaSeconds, 16.0f);

	// Phase follows distance walked, not time, so the weapon moves with the footsteps.
	const float TargetBob = Movement && Movement->IsMovingOnGround() ? FMath::Clamp(Speed / 420.0f, 0.0f, 1.5f) : 0.0f;
	BobStrength = FMath::FInterpTo(BobStrength, TargetBob, DeltaSeconds, 8.0f);
	const float Stride = Player ? FMath::Max(Player->GetCurrentStride(), 20.0f) : 145.0f;
	BobPhase = FMath::Fmod(BobPhase + (Speed * DeltaSeconds / (Stride * 2.0f)) * UE_TWO_PI, UE_TWO_PI);

	const FRotator View = Combatant->GetControlRotation();
	FRotator TargetSway = FRotator::ZeroRotator;
	if (bHasLastViewRotation)
	{
		// Degrees per second, so the lag is the same at 30 and 144 frames a second.
		const FRotator Turn = (View - LastViewRotation).GetNormalized();
		TargetSway.Pitch = FMath::Clamp(-Turn.Pitch / DeltaSeconds * 0.012f, -2.5f, 2.5f);
		TargetSway.Yaw = FMath::Clamp(-Turn.Yaw / DeltaSeconds * 0.012f, -3.0f, 3.0f);
	}
	LastViewRotation = View;
	bHasLastViewRotation = true;
	Sway = FMath::RInterpTo(Sway, TargetSway, DeltaSeconds, 10.0f);

	AHViewmodel::FPoseInputs Inputs;
	Inputs.HipOffset = FirstPersonHoldOffset;
	Inputs.HipRotation = FirstPersonHoldRotation;
	Inputs.AimOffset = FirstPersonHoldOffset;
	Inputs.AimRotation = FRotator(0.0f, FirstPersonHoldRotation.Yaw, 0.0f);
	if (const USkeletalMesh* Mesh = WeaponMesh->GetSkeletalMeshAsset())
	{
		const FBoxSphereBounds Bounds = Mesh->GetBounds();
		Inputs.AimOffset = AHViewmodel::AimOffsetFromBounds(
			Bounds.Origin, Bounds.BoxExtent, FirstPersonHoldScale, AimForwardOffset, AimSightClearance);
	}
	Inputs.AimAlpha = AimAlpha;
	Inputs.SprintAlpha = SprintAlpha;
	Inputs.ReloadProgress = GetReloadProgress();
	Inputs.BobPhase = BobPhase;
	Inputs.BobStrength = BobStrength;
	Inputs.KickAlpha = KickAlpha;
	Inputs.Sway = Sway;

	const AHViewmodel::FPose Pose = AHViewmodel::Evaluate(Inputs);
	WeaponMesh->SetRelativeLocationAndRotation(Pose.Location, Pose.Rotation);
}

void AAHWeaponBase::PlayMuzzleFlash()
{
	MuzzleFlashRemaining = MuzzleFlashSeconds;
	if (!WeaponMesh)
	{
		return;
	}

	static const FName MuzzleSocket(TEXT("Muzzle"));
	const bool bHasMuzzle = WeaponMesh->DoesSocketExist(MuzzleSocket);
	const FVector MuzzleOnMesh = bHasMuzzle
		? WeaponMesh->GetSocketTransform(MuzzleSocket, RTS_Component).GetLocation()
		: FVector(0.0f, 60.0f, 0.0f);

	// The player's rifle is drawn with its own FOV and scale; the flash and light are not. They
	// go where the muzzle appears on screen, hung off the camera so they stay there.
	USceneComponent* EffectParent = WeaponMesh;
	FVector EffectLocation = MuzzleOnMesh;
	// Barrels are authored along the mesh's +Y; effects fire along +X.
	FRotator EffectRotation(0.0f, 90.0f, 0.0f);
	const AAHCombatantCharacter* Combatant = GetCombatantOwner();
	UCameraComponent* Camera = Combatant ? Combatant->GetFirstPersonCameraComponent() : nullptr;
	if (bUsingFirstPersonHold && Camera)
	{
		const FVector InCamera = Camera->GetComponentTransform().InverseTransformPosition(
			WeaponMesh->GetComponentTransform().TransformPosition(MuzzleOnMesh));
		EffectParent = Camera;
		EffectLocation = AHViewmodel::ToRenderedPosition(
			InCamera, Camera->FieldOfView, Camera->FirstPersonFieldOfView, Camera->FirstPersonScale);
		EffectRotation = FRotator::ZeroRotator;
	}

	if (MuzzleLight && !AHPlayerPreferences::GetReduceFlashes())
	{
		if (MuzzleLight->GetAttachParent() != EffectParent)
		{
			MuzzleLight->AttachToComponent(EffectParent, FAttachmentTransformRules::KeepRelativeTransform);
		}
		MuzzleLight->SetRelativeLocation(EffectLocation);
		MuzzleLight->SetIntensity(MuzzleLightIntensity);
		MuzzleLight->SetVisibility(true);
	}

	if (!MuzzleFlashEffect)
	{
		return;
	}
	if (!MuzzleFlashComponent)
	{
		MuzzleFlashComponent = UNiagaraFunctionLibrary::SpawnSystemAttached(
			MuzzleFlashEffect, EffectParent, NAME_None, EffectLocation, EffectRotation,
			EAttachLocation::KeepRelativeOffset, false, false, ENCPoolMethod::None);
	}
	if (MuzzleFlashComponent)
	{
		if (MuzzleFlashComponent->GetAttachParent() != EffectParent)
		{
			MuzzleFlashComponent->AttachToComponent(EffectParent, FAttachmentTransformRules::KeepRelativeTransform);
		}
		MuzzleFlashComponent->SetRelativeLocationAndRotation(EffectLocation, EffectRotation);
		MuzzleFlashComponent->Activate(true);
	}
}

void AAHWeaponBase::UpdateMuzzleFlash(float DeltaSeconds)
{
	if (MuzzleFlashRemaining <= 0.0f)
	{
		return;
	}
	MuzzleFlashRemaining = FMath::Max(0.0f, MuzzleFlashRemaining - DeltaSeconds);
	if (MuzzleLight)
	{
		MuzzleLight->SetIntensity(MuzzleLightIntensity * MuzzleFlashRemaining / FMath::Max(MuzzleFlashSeconds, 0.01f));
		MuzzleLight->SetVisibility(MuzzleFlashRemaining > 0.0f);
	}
	if (MuzzleFlashRemaining <= 0.0f && MuzzleFlashComponent)
	{
		MuzzleFlashComponent->Deactivate();
	}
}

void AAHWeaponBase::PlayImpactEffect(const FHitResult& Hit)
{
	if (!ImpactEffect)
	{
		return;
	}
	UNiagaraComponent* Impact = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
		this, ImpactEffect, Hit.ImpactPoint, Hit.ImpactNormal.Rotation(), FVector(0.4f), true, true, ENCPoolMethod::None);
	if (Impact && GetWorld())
	{
		// NS_ImpactSparks emits at a rate rather than in a burst, so left alone it never
		// completes and every round fired would leave an emitter running on the wall.
		FTimerHandle StopTimer;
		GetWorld()->GetTimerManager().SetTimer(StopTimer, [WeakImpact = TWeakObjectPtr<UNiagaraComponent>(Impact)]()
		{
			if (UNiagaraComponent* Live = WeakImpact.Get())
			{
				Live->Deactivate();
			}
		}, 0.1f, false);
	}
}

float AAHWeaponBase::GetReloadProgress() const
{
	if (!bIsReloading || ReloadDuration <= 0.0f || !GetWorld())
	{
		return -1.0f;
	}
	const float Elapsed = GetWorld()->GetTimerManager().GetTimerElapsed(ReloadTimer);
	return Elapsed < 0.0f ? -1.0f : FMath::Clamp(Elapsed / ReloadDuration, 0.0f, 1.0f);
}

USceneComponent* AAHWeaponBase::GetFirstPersonHoldParent(AAHCombatantCharacter* Combatant, USkeletalMeshComponent* AttachTarget) const
{
	// Only the local view needs the offset hold pose; NPCs keep their own mesh as the parent.
	if (Combatant && Combatant->IsPlayerControlled())
	{
		if (USceneComponent* Camera = Combatant->GetFirstPersonCameraComponent())
		{
			return Camera;
		}
	}
	return AttachTarget;
}

void AAHWeaponBase::SetWeaponActive(bool bActive)
{
	bWeaponActive = bActive;
	SetActorHiddenInGame(!bActive);

	if (AAHCombatantCharacter* Combatant = GetCombatantOwner())
	{
		const bool bIsPlayer = Combatant->IsPlayerControlled();
		USkeletalMeshComponent* AttachTarget = bIsPlayer ? Combatant->GetFirstPersonMesh() : Combatant->GetMesh();
		WeaponMesh->SetOnlyOwnerSee(bIsPlayer);
		WeaponMesh->FirstPersonPrimitiveType = bIsPlayer ? EFirstPersonPrimitiveType::FirstPerson : EFirstPersonPrimitiveType::WorldSpaceRepresentation;
		if (CapacitorMesh)
		{
			CapacitorMesh->SetOnlyOwnerSee(bIsPlayer);
			CapacitorMesh->FirstPersonPrimitiveType = bIsPlayer ? EFirstPersonPrimitiveType::FirstPerson : EFirstPersonPrimitiveType::WorldSpaceRepresentation;
		}
		if (bIsPlayer)
		{
			WeaponMesh->SetVisibility(bActive && bLocalPresentationVisible);
			if (CapacitorMesh)
			{
				CapacitorMesh->SetVisibility(bActive && bLocalPresentationVisible);
			}
		}
		else
		{
			WeaponMesh->SetVisibility(bActive);
			if (CapacitorMesh)
			{
				CapacitorMesh->SetVisibility(bActive);
			}
		}
		if (!bIsPlayer)
		{
			bUsingFirstPersonHold = false;
		}
		const FName GripSocket(TEXT("HandGrip_R"));
		if (AttachTarget && AttachTarget->DoesSocketExist(GripSocket))
		{
			bUsingFirstPersonHold = false;
			bUsingThirdPersonHold = false;
			if (WeaponMesh->GetAttachParent() != AttachTarget || WeaponMesh->GetAttachSocketName() != GripSocket)
			{
				WeaponMesh->AttachToComponent(AttachTarget, FAttachmentTransformRules::SnapToTargetNotIncludingScale, GripSocket);
			}
			WeaponMesh->SetRelativeLocation(FVector::ZeroVector);
			WeaponMesh->SetRelativeRotation(FRotator::ZeroRotator);
			WeaponMesh->SetRelativeScale3D(FVector::OneVector);
		}
		else if (AttachTarget)
		{
			// Greybox characters have no skeletal mesh, so HandGrip_R does not exist. Snapping
			// to the meshless component drops the weapon on the character's origin, where it
			// fills the view, and re-resolving the missing socket logs a warning every frame.
			// Hang it off the camera at a hold offset instead so the weapon reads as carried.
			// Once a real mesh supplies the socket this branch stops being taken.
			USceneComponent* FallbackParent = GetFirstPersonHoldParent(Combatant, AttachTarget);
			if (WeaponMesh->GetAttachParent() != FallbackParent)
			{
				WeaponMesh->AttachToComponent(FallbackParent, FAttachmentTransformRules::SnapToTargetNotIncludingScale, NAME_None);
			}
			bUsingFirstPersonHold = FallbackParent != AttachTarget;
			bUsingThirdPersonHold = !bUsingFirstPersonHold;
			WeaponMesh->SetRelativeLocation(bUsingFirstPersonHold ? FirstPersonHoldOffset : ThirdPersonHoldOffset);
			WeaponMesh->SetRelativeRotation(bUsingFirstPersonHold ? FirstPersonHoldRotation : ThirdPersonHoldRotation);
			WeaponMesh->SetRelativeScale3D(bUsingFirstPersonHold ? FirstPersonHoldScale : FVector::OneVector);
		}
	}
}

void AAHWeaponBase::SetLocalPresentationVisible(bool bVisible)
{
	bLocalPresentationVisible = bVisible;
	AAHCombatantCharacter* Combatant = GetCombatantOwner();
	if (!Combatant || !Combatant->IsPlayerControlled())
	{
		return;
	}
	const bool bVisibleNow = bWeaponActive && bVisible;
	if (WeaponMesh)
	{
		WeaponMesh->SetVisibility(bVisibleNow);
	}
	if (CapacitorMesh)
	{
		CapacitorMesh->SetVisibility(bVisibleNow);
	}
}

void AAHWeaponBase::StartFire()
{
	if (!bWeaponActive || bIsReloading || bWantsToFire)
	{
		return;
	}

	bWantsToFire = true;
	FireShot();
	if (RoundsPerMinute > 0.0f)
	{
		GetWorld()->GetTimerManager().SetTimer(FireTimer, this, &AAHWeaponBase::FireShot, 60.0f / RoundsPerMinute, true);
	}
}

void AAHWeaponBase::StopFire()
{
	bWantsToFire = false;
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(FireTimer);
	}
}

void AAHWeaponBase::Reload()
{
	if (!bWeaponActive || bIsReloading || Ammo.Magazine >= Ammo.MagazineCapacity || Ammo.Reserve <= 0)
	{
		return;
	}

	StopFire();
	bIsReloading = true;
	#if !UE_BUILD_SHIPPING
	UE_LOG(LogAshesOfHeaven, Display, TEXT("[Phase3.2][Weapon] reload_start weapon=%s ammo=%d/%d"), *GetName(), Ammo.Magazine, Ammo.Reserve);
	#endif
	if (ReloadSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, ReloadSound, GetActorLocation());
	}
	else if (GetWorld())
	{
		if (UAHAudioSubsystem* Audio = GetWorld()->GetSubsystem<UAHAudioSubsystem>())
		{
			Audio->PlayWorldCue(EAHAudioCue::Reload, GetActorLocation(), 0.75f);
		}
	}
	GetWorld()->GetTimerManager().SetTimer(ReloadTimer, this, &AAHWeaponBase::FinishReload, ReloadDuration, false);
	OnReloadStarted.Broadcast();
}

void AAHWeaponBase::FinishReload()
{
	const int32 Transfer = UAHCombatRulesLibrary::CalculateReloadTransfer(Ammo);
	Ammo.Magazine += Transfer;
	Ammo.Reserve -= Transfer;
	bIsReloading = false;
	#if !UE_BUILD_SHIPPING
	UE_LOG(LogAshesOfHeaven, Display, TEXT("[Phase3.2][Weapon] reload_complete weapon=%s ammo=%d/%d"), *GetName(), Ammo.Magazine, Ammo.Reserve);
	#endif
	OnAmmoChanged.Broadcast(Ammo);
	OnReloaded.Broadcast();
}

void AAHWeaponBase::SetAmmoState(const FAHAmmoState& SavedAmmo)
{
	Ammo = SavedAmmo;
	Ammo.MagazineCapacity = MagazineCapacity;
	Ammo.ReserveCapacity = ReserveCapacity;
	Ammo.Magazine = FMath::Clamp(Ammo.Magazine, 0, MagazineCapacity);
	Ammo.Reserve = FMath::Clamp(Ammo.Reserve, 0, ReserveCapacity);
	bIsReloading = false;
	#if !UE_BUILD_SHIPPING
	UE_LOG(LogAshesOfHeaven, Display, TEXT("[Phase3.2][Weapon] ammo_restore weapon=%s ammo=%d/%d"), *GetName(), Ammo.Magazine, Ammo.Reserve);
	#endif
	OnAmmoChanged.Broadcast(Ammo);
}

void AAHWeaponBase::AddReserveAmmo(int32 Amount)
{
	Ammo.Reserve = FMath::Clamp(Ammo.Reserve + Amount, 0, Ammo.ReserveCapacity);
	#if !UE_BUILD_SHIPPING
	UE_LOG(LogAshesOfHeaven, Display, TEXT("[Phase3.2][Weapon] ammo_pickup weapon=%s delta=%d reserve=%d"), *GetName(), Amount, Ammo.Reserve);
	#endif
	OnAmmoChanged.Broadcast(Ammo);
}

AAHCombatantCharacter* AAHWeaponBase::GetCombatantOwner() const
{
	return Cast<AAHCombatantCharacter>(GetOwner());
}

float AAHWeaponBase::GetDamageAtDistance(float Distance) const
{
	if (FalloffEnd <= FalloffStart || Distance <= FalloffStart)
	{
		return BodyDamage;
	}
	return BodyDamage * FMath::Lerp(1.0f, 0.55f, FMath::Clamp((Distance - FalloffStart) / (FalloffEnd - FalloffStart), 0.0f, 1.0f));
}

void AAHWeaponBase::FireShot()
{
	if (!bWantsToFire || !bWeaponActive || bIsReloading)
	{
		return;
	}

	AAHCombatantCharacter* Combatant = GetCombatantOwner();
	if (!Combatant)
	{
		return;
	}

	if (Ammo.Magazine <= 0)
	{
		StopFire();
		if (EmptySound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, EmptySound, GetActorLocation());
		}
		else if (GetWorld())
		{
			if (UAHAudioSubsystem* Audio = GetWorld()->GetSubsystem<UAHAudioSubsystem>())
			{
				Audio->PlayWorldCue(EAHAudioCue::Empty, GetActorLocation(), 0.8f);
			}
		}
		return;
	}

	const FVector TraceStart = Combatant->GetWeaponTraceOrigin();
	FRotator AimRotation = (Combatant->GetWeaponTargetLocation() - TraceStart).Rotation();
	// The shooter's own aim error rides on top of the weapon's mechanical spread.
	const float Spread = (Combatant->IsAimingDownSights() ? ADSSpreadDegrees : HipSpreadDegrees)
		+ Combatant->GetAimSpreadPenaltyDegrees();
	AimRotation.Yaw += FMath::FRandRange(-Spread, Spread);
	AimRotation.Pitch += FMath::FRandRange(-Spread, Spread);
	const FVector TraceEnd = TraceStart + (AimRotation.Vector() * MaxRange);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(AHRevenantShot), true, Combatant);
	Params.AddIgnoredActor(this);
	FHitResult Hit;
	const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, TraceStart, TraceEnd, ECC_Visibility, Params);
	EAHShotResult Result = EAHShotResult::NoTarget;
	if (bHit && Hit.GetActor())
	{
		// Read before the damage lands: afterwards a fresh kill and an old corpse look the same.
		const AAHCombatantCharacter* Victim = Cast<AAHCombatantCharacter>(Hit.GetActor());
		const bool bLiveHostile = Victim && !Victim->IsCombatantDead() && Combatant->IsHostileTo(Victim);
		const float Damage = GetDamageAtDistance(FVector::Distance(TraceStart, Hit.ImpactPoint));
		UGameplayStatics::ApplyPointDamage(Hit.GetActor(), Damage, AimRotation.Vector(), Hit, Combatant->GetController(), this, nullptr);
		if (bLiveHostile)
		{
			Result = Victim->IsCombatantDead() ? EAHShotResult::Kill
				: Hit.BoneName.ToString().Contains(TEXT("head"), ESearchCase::IgnoreCase) ? EAHShotResult::Headshot
				: EAHShotResult::Hit;
		}
		if (ImpactSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, ImpactSound, Hit.ImpactPoint);
		}
		else if (GetWorld())
		{
			if (UAHAudioSubsystem* Audio = GetWorld()->GetSubsystem<UAHAudioSubsystem>())
			{
				Audio->PlayWorldCue(EAHAudioCue::Impact, Hit.ImpactPoint, 0.65f);
			}
		}
		if (!Victim)
		{
			PlayImpactEffect(Hit);
		}
	}
	if (TracerEffect)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			this, TracerEffect, TraceStart, AimRotation, FVector::OneVector, true, true, ENCPoolMethod::AutoRelease);
	}
	PlayMuzzleFlash();

	--Ammo.Magazine;
	OnAmmoChanged.Broadcast(Ammo);
	OnShot.Broadcast();
	Combatant->ApplyCameraRecoil(VerticalRecoil, HorizontalRecoil);
	Combatant->NotifyWeaponShot(Hit, Result);

	// One sample at 700 rounds a minute turns into a tone. A few percent of drift per round is
	// enough to hear separate shots, and the last rounds climb slightly to warn of a dry magazine.
	const float ShotPitch = FMath::FRandRange(0.97f, 1.03f) + (Ammo.Magazine < 5 ? 0.012f * (5 - Ammo.Magazine) : 0.0f);
	if (ShotSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, ShotSound, GetActorLocation(), FMath::FRandRange(0.94f, 1.0f), ShotPitch);
	}
	else if (GetWorld())
	{
		if (UAHAudioSubsystem* Audio = GetWorld()->GetSubsystem<UAHAudioSubsystem>())
		{
			Audio->PlayWorldCue(EAHAudioCue::Shot, GetActorLocation(), 0.9f, ShotPitch);
		}
	}
	if (bUsingFirstPersonHold)
	{
		// Successive rounds stack a little, then UpdateFirstPersonPose settles it.
		KickAlpha = FMath::Min(KickAlpha + 1.0f, 1.5f);
	}
	else if (WeaponMesh)
	{
		// Kick on top of the rest pose, in the parent's frame, so it reads as muzzle rise no
		// matter how the mesh's own axes sit. Setting the kick as the relative rotation would
		// throw the hold rotation away and snap the weapon back to the mesh's axes each shot.
		const FRotator Kick(-VerticalRecoil * 2.0f, FMath::FRandRange(-HorizontalRecoil, HorizontalRecoil), 0.0f);
		WeaponMesh->SetRelativeRotation(FQuat(Kick) * FQuat(GetRestRotation()));
	}

	MakeNoise(1.0f, Combatant, Combatant->GetActorLocation(), 3000.0f, Combatant->GetFactionName());
	// MakeNoise has no listener in this project - no AI configures a hearing sense - so the
	// stimulus was emitted and dropped on every shot. Notify directly, the same way
	// AAHGrenadeBase notifies ReactToGrenade, so firing from concealment actually costs the
	// player something.
	NotifyNearbyAIOfShot(Combatant, 3000.0f);
}
