#include "Gameplay/Vehicles/AHManticoreVehicle.h"
#include "AshesOfHeaven.h"
#include "Gameplay/Characters/AHCombatPlayerCharacter.h"
#include "Gameplay/Combat/AHCombatantCharacter.h"
#include "Platform/AHPlatformManagerSubsystem.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Engine/StaticMeshActor.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/StaticMesh.h"
#include "Misc/PackageName.h"

namespace AHManticore
{
	/** Where the four axles are, from the back to the front, and how big a wheel is. */
	constexpr float Axles[] = { -186.0f, -62.0f, 62.0f, 186.0f };
	constexpr float WheelRadius = 48.5f;
}

AAHManticoreVehicle::AAHManticoreVehicle()
{
	PrimaryActorTick.bCanEverTick = true;
	VehicleMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("VehicleMesh"));
	RootComponent = VehicleMesh;
	VehicleMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	VehicleMesh->SetCollisionResponseToAllChannels(ECR_Block);
	VehicleMesh->SetRelativeScale3D(FVector(2.8f, 1.45f, 0.75f));

	// The box is what drives and collides; it is never seen. Everything visible hangs below it, at the
	// size it was modelled in (Scripts/art/ModelManticore.py) and with its wheels on the ground.
	VehicleMesh->SetVisibility(false);
	ModelRoot = CreateDefaultSubobject<USceneComponent>(TEXT("ModelRoot"));
	ModelRoot->SetupAttachment(VehicleMesh);
	ModelRoot->SetUsingAbsoluteScale(true);
	ModelRoot->SetRelativeLocation(FVector(0.0f, 0.0f, -50.0f));

	const auto AddPiece = [this](const TCHAR* Name, const TCHAR* Piece, USceneComponent* Parent, const FVector& Place)
	{
		UStaticMeshComponent* Component = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Component->SetupAttachment(Parent);
		const FString Package = FString::Printf(TEXT("/Game/Ashes/Vehicles/Manticore/SM_Manticore_%s"), Piece);
		if (FPackageName::DoesPackageExist(Package))
		{
			Component->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("%s.SM_Manticore_%s"), *Package, Piece)));
		}
		Component->SetRelativeLocation(Place);
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetCanEverAffectNavigation(false);
		return Component;
	};
	HullArmor = AddPiece(TEXT("HullArmor"), TEXT("Hull"), ModelRoot, FVector::ZeroVector);
	TurretAssembly = AddPiece(TEXT("TurretAssembly"), TEXT("Turret"), HullArmor, FVector(45.0f, 0.0f, 188.0f));
	MountedWeapon = AddPiece(TEXT("MountedWeapon"), TEXT("Gun"), TurretAssembly, FVector(76.0f, 0.0f, 21.0f));
	for (int32 Index = 0; Index < 8; ++Index)
	{
		const FVector Axle(AHManticore::Axles[Index / 2], Index % 2 == 0 ? -104.0f : 104.0f, AHManticore::WheelRadius);
		UStaticMeshComponent* Wheel = AddPiece(*FString::Printf(TEXT("WheelVisual_%d"), Index), TEXT("Wheel"), ModelRoot, Axle);
		Wheel->SetRelativeRotation(FRotator(0.0f, Index % 2 == 0 ? 180.0f : 0.0f, 0.0f));
		WheelVisuals.Add(Wheel);
	}

	// Nobody walks or shoots through the hull. It is not part of the sweep that drives the vehicle, so
	// the way between the wrecks stays as wide as it was.
	HullBlock = CreateDefaultSubobject<UBoxComponent>(TEXT("HullBlock"));
	HullBlock->SetupAttachment(ModelRoot);
	HullBlock->SetRelativeLocation(FVector(0.0f, 0.0f, 120.0f));
	HullBlock->SetBoxExtent(FVector(290.0f, 122.0f, 92.0f));
	HullBlock->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	HullBlock->SetCollisionObjectType(ECC_WorldDynamic);
	HullBlock->SetCollisionResponseToAllChannels(ECR_Block);
	HullBlock->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	HullBlock->SetCanEverAffectNavigation(false);

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 860.0f;
	CameraBoom->SetRelativeLocation(FVector(-10.0f, 0.0f, 260.0f));
	CameraBoom->SetRelativeRotation(FRotator(-12.0f, 0.0f, 0.0f));
	CameraBoom->bUsePawnControlRotation = true;

	VehicleCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("VehicleCamera"));
	VehicleCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	VehicleCamera->bUsePawnControlRotation = false;

	AutoPossessPlayer = EAutoReceiveInput::Disabled;
	Health = MaxHealth;
}

void AAHManticoreVehicle::BeginPlay()
{
	Super::BeginPlay();
	Health = FMath::Clamp(Health, 0.0f, MaxHealth);
}

void AAHManticoreVehicle::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bDestroyed || !Driver.IsValid())
	{
		return;
	}

	const float TargetSpeed = Throttle * MaxSpeed;
	const float Rate = FMath::Abs(TargetSpeed) > FMath::Abs(CurrentSpeed) ? Acceleration : BrakeStrength;
	CurrentSpeed = FMath::FInterpTo(CurrentSpeed, TargetSpeed, DeltaSeconds, Rate / FMath::Max(1.0f, MaxSpeed));
	const float SpeedRatio = FMath::Clamp(FMath::Abs(CurrentSpeed) / MaxSpeed, 0.0f, 1.0f);
	AddActorWorldRotation(FRotator(0.0f, Steering * TurnRate * SpeedRatio * DeltaSeconds, 0.0f));

	const FVector DesiredLocation = GetActorLocation() + GetActorForwardVector() * CurrentSpeed * DeltaSeconds;
	SetActorLocation(DesiredLocation, true);
	SuspensionCompression = FMath::Sin(GetWorld()->GetTimeSeconds() * 9.0f) * SpeedRatio * 2.2f;
	const FRotator View = GetControlRotation();
	PoseModel(DeltaSeconds, CurrentSpeed, Steering, FRotator::NormalizeAxis(View.Yaw - GetActorRotation().Yaw), FRotator::NormalizeAxis(View.Pitch) + 6.0f);
	PresentationEventTime -= DeltaSeconds;
	if (PresentationEventTime <= 0.0f)
	{
		PresentationEventTime = 0.10f;
		OnPresentationStateChanged.Broadcast();
	}
}

void AAHManticoreVehicle::PoseModel(float DeltaSeconds, float Speed, float Turn, float AimYaw, float AimPitch)
{
	// Pulling away lifts the nose and braking dips it.
	const float Push = DeltaSeconds > UE_SMALL_NUMBER ? FMath::Clamp((Speed - LastSpeed) / DeltaSeconds / 1400.0f, -1.0f, 1.0f) : 0.0f;
	LastSpeed = Speed;
	Lean = FMath::FInterpTo(Lean, Push * 1.6f, DeltaSeconds, 4.0f);
	HullArmor->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, SuspensionCompression), FRotator(Lean, 0.0f, 0.0f));

	WheelRoll = FMath::Fmod(WheelRoll + FMath::RadiansToDegrees(Speed * DeltaSeconds / AHManticore::WheelRadius), 360.0f);
	WheelTurn = FMath::FInterpTo(WheelTurn, Turn * 17.0f, DeltaSeconds, 7.0f);
	for (int32 Index = 0; Index < WheelVisuals.Num(); ++Index)
	{
		const bool bLeft = Index % 2 == 0;
		// The front two axles steer, the second a little less than the first.
		const float Steer = Index / 2 == 3 ? WheelTurn : Index / 2 == 2 ? WheelTurn * 0.6f : 0.0f;
		// The wheels on the left stand the other way round, so they roll the other way too.
		WheelVisuals[Index]->SetRelativeRotation(FRotator(bLeft ? WheelRoll : -WheelRoll, Steer + (bLeft ? 180.0f : 0.0f), 0.0f));
	}

	TurretYaw = FMath::FixedTurn(TurretYaw, AimYaw, 110.0f * DeltaSeconds);
	TurretAssembly->SetRelativeRotation(FRotator(0.0f, TurretYaw, 0.0f));
	MountedWeapon->SetRelativeRotation(FRotator(FMath::Clamp(AimPitch, -8.0f, 24.0f), 0.0f, 0.0f));
}

void AAHManticoreVehicle::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	UAHPlatformManagerSubsystem* Platform = UAHPlatformManagerSubsystem::Get(this);
	if (!EnhancedInput || !Platform)
	{
		return;
	}

	EnhancedInput->BindAction(Platform->GetMoveAction(), ETriggerEvent::Triggered, this, &AAHManticoreVehicle::HandleMoveInput);
	EnhancedInput->BindAction(Platform->GetMoveAction(), ETriggerEvent::Completed, this, &AAHManticoreVehicle::HandleMoveInput);
	EnhancedInput->BindAction(Platform->GetLookAction(), ETriggerEvent::Triggered, this, &AAHManticoreVehicle::HandleLookInput);
	EnhancedInput->BindAction(Platform->GetMouseLookAction(), ETriggerEvent::Triggered, this, &AAHManticoreVehicle::HandleLookInput);
	EnhancedInput->BindAction(Platform->GetFireAction(), ETriggerEvent::Started, this, &AAHManticoreVehicle::HandleFireStarted);
	EnhancedInput->BindAction(Platform->GetVehicleExitAction(), ETriggerEvent::Started, this, &AAHManticoreVehicle::HandleExitStarted);
	EnhancedInput->BindAction(Platform->GetVehicleSwitchSeatAction(), ETriggerEvent::Started, this, &AAHManticoreVehicle::HandleSeatSwitchStarted);
}

float AAHManticoreVehicle::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (bDestroyed)
	{
		return 0.0f;
	}
	Health = FMath::Max(0.0f, Health - FMath::Max(0.0f, DamageAmount));
	if (Health <= 0.0f)
	{
		DestroyVehicle();
	}
	return DamageAmount;
}

void AAHManticoreVehicle::Interact_Implementation(AActor* Interactor)
{
	if (bDestroyed)
	{
		return;
	}
	if (Driver.IsValid())
	{
		ExitVehicle();
	}
	else if (AAHCombatPlayerCharacter* Player = Cast<AAHCombatPlayerCharacter>(Interactor))
	{
		EnterVehicle(Player);
	}
}

FText AAHManticoreVehicle::GetInteractionPrompt_Implementation() const
{
	if (bDestroyed || bParked)
	{
		return FText::GetEmpty();
	}
	return Driver.IsValid()
		? NSLOCTEXT("AshesOfHeaven", "ExitManticorePrompt", "E — EXIT MANTICORE")
		: NSLOCTEXT("AshesOfHeaven", "EnterManticorePrompt", "E — ENTER MANTICORE");
}

float AAHManticoreVehicle::GetInteractionPriority_Implementation() const
{
	return bDestroyed ? 0.0f : 0.55f;
}

bool AAHManticoreVehicle::EnterVehicle(AAHCombatPlayerCharacter* Player)
{
	if (!Player || Driver.IsValid() || bDestroyed || bParked)
	{
		return false;
	}
	AController* PlayerController = Player->GetController();
	if (!PlayerController)
	{
		return false;
	}

	Driver = Player;
	Player->SetActorHiddenInGame(true);
	Player->SetActorEnableCollision(false);
	Player->SetActorLocation(GetActorLocation() + FVector(0.0f, 0.0f, 90.0f));
	PlayerController->Possess(this);
	#if !UE_BUILD_SHIPPING
	UE_LOG(LogAshesOfHeaven, Display, TEXT("[Phase3.2][Manticore] enter driver=%s location=%s"), *GetNameSafe(Player), *GetActorLocation().ToCompactString());
	#endif
	OnDriverEntered.Broadcast(Player);
	return true;
}

void AAHManticoreVehicle::ExitVehicle()
{
	AAHCombatPlayerCharacter* Player = Driver.Get();
	// Possession moved the controller to this vehicle; the hidden character has none.
	AController* PlayerController = GetController();
	if (!Player || !PlayerController)
	{
		Driver.Reset();
		return;
	}

	Player->SetActorLocation(GetActorLocation() - GetActorRightVector() * 215.0f + FVector(0.0f, 0.0f, 100.0f));
	Player->SetActorHiddenInGame(false);
	Player->SetActorEnableCollision(true);
	Driver.Reset();
	CurrentSpeed = Throttle = Steering = 0.0f;
	PlayerController->Possess(Player);
	#if !UE_BUILD_SHIPPING
	UE_LOG(LogAshesOfHeaven, Display, TEXT("[Phase3.2][Manticore] exit driver=%s location=%s"), *GetNameSafe(Player), *GetActorLocation().ToCompactString());
	#endif
	OnDriverExited.Broadcast(Player);
}

void AAHManticoreVehicle::ParkForArrival()
{
	ExitVehicle();
	bParked = true;
	CurrentSpeed = Throttle = Steering = 0.0f;
}

void AAHManticoreVehicle::FireMountedWeapon()
{
	if (bDestroyed || !Driver.IsValid() || !VehicleCamera)
	{
		return;
	}
	const FVector Start = VehicleCamera->GetComponentLocation();
	const FVector End = Start + VehicleCamera->GetForwardVector() * 5000.0f;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(AHManticoreGun), true, this);
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params) && Hit.GetActor())
	{
		UGameplayStatics::ApplyDamage(Hit.GetActor(), 55.0f, GetController(), this, nullptr);
		if (AStaticMeshActor* Barricade = Cast<AStaticMeshActor>(Hit.GetActor()))
		{
			// Floors and the Cathedral ramp are static meshes too. Only authored
			// breakable barricades may be removed by the mounted weapon.
			if (Barricade->ActorHasTag(TEXT("ManticoreBreakable"))) Barricade->Destroy();
		}
	}
}

void AAHManticoreVehicle::SetMobileThrottle(float Value)
{
	Throttle = FMath::Clamp(Value, -1.0f, 1.0f);
}

void AAHManticoreVehicle::SetMobileSteering(float Value)
{
	Steering = FMath::Clamp(Value, -1.0f, 1.0f);
}

FAHVehicleState AAHManticoreVehicle::GetVehicleState() const
{
	FAHVehicleState State;
	State.bSpawned = true;
	State.bDestroyed = bDestroyed;
	State.bOccupied = Driver.IsValid();
	State.Health = Health;
	State.Location = GetActorLocation();
	State.Rotation = GetActorRotation();
	return State;
}

void AAHManticoreVehicle::RestoreVehicleState(const FAHVehicleState& State)
{
	SetActorLocationAndRotation(State.Location, State.Rotation, false, nullptr, ETeleportType::TeleportPhysics);
	Health = FMath::Clamp(State.Health, 0.0f, MaxHealth);
	bDestroyed = State.bDestroyed;
	SetActorHiddenInGame(false);
	#if !UE_BUILD_SHIPPING
	UE_LOG(LogAshesOfHeaven, Display, TEXT("[Phase3.2][Manticore] restore location=%s health=%0.1f destroyed=%s"), *State.Location.ToCompactString(), State.Health, State.bDestroyed ? TEXT("true") : TEXT("false"));
	#endif
}

void AAHManticoreVehicle::HandleMoveInput(const FInputActionValue& Value)
{
	const FVector2D Movement = Value.Get<FVector2D>();
	Throttle = FMath::Clamp(Movement.Y, -1.0f, 1.0f);
	Steering = FMath::Clamp(Movement.X, -1.0f, 1.0f);
}

void AAHManticoreVehicle::HandleLookInput(const FInputActionValue& Value)
{
	const FVector2D Look = Value.Get<FVector2D>();
	AddControllerYawInput(Look.X);
	AddControllerPitchInput(Look.Y * UAHPlatformManagerSubsystem::GetLookPitchSign());
}

void AAHManticoreVehicle::HandleFireStarted()
{
	FireMountedWeapon();
}

void AAHManticoreVehicle::HandleExitStarted()
{
	ExitVehicle();
}

void AAHManticoreVehicle::HandleSeatSwitchStarted()
{
	// The greybox supports the driver/gunner capability from the same seat.
	FireMountedWeapon();
}

void AAHManticoreVehicle::DestroyVehicle()
{
	if (bDestroyed)
	{
		return;
	}
	bDestroyed = true;
	Throttle = 0.0f;
	CurrentSpeed = 0.0f;
	if (Driver.IsValid())
	{
		ExitVehicle();
	}
	#if !UE_BUILD_SHIPPING
	UE_LOG(LogAshesOfHeaven, Warning, TEXT("[Phase3.2][Manticore] destroyed"));
	#endif
	OnVehicleDestroyed.Broadcast();
}
