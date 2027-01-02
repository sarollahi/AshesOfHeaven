#include "Gameplay/Story/AHStoryStage.h"

#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Animation/SkeletalMeshActor.h"
#include "AshesOfHeaven.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Gameplay/Chapter/AHChapterTerminal.h"
#include "Gameplay/Characters/AHSoldierArmor.h"
#include "Gameplay/Combat/AHCombatantCharacter.h"
#include "Gameplay/Level/AHHallShell.h"
#include "Gameplay/Vehicles/AHManticoreVehicle.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "UObject/UObjectIterator.h"

namespace
{
	/** Between the root of the vehicle and the ground its wheels stand on. */
	constexpr double StageVehicleHeight = 37.5;
	/** When the length of a step cannot be read from an animation. */
	constexpr float StageWalkSpeed = 165.0f;

	/** The body, for the people as well as for a guard. */
	USkeletalMeshComponent* GetStageBody(const AActor* Actor)
	{
		const ASkeletalMeshActor* Person = Cast<ASkeletalMeshActor>(Actor);
		return Person ? Person->GetSkeletalMeshComponent() : nullptr;
	}

	void GiveStageRifle(USkeletalMeshComponent& Body)
	{
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Weapons/Rifle/Meshes/SM_Rifle.SM_Rifle"));
		if (!Mesh || !Body.DoesSocketExist(TEXT("HandGrip_R")))
		{
			return;
		}
		UStaticMeshComponent* Rifle = NewObject<UStaticMeshComponent>(Body.GetOwner());
		Rifle->SetupAttachment(&Body, TEXT("HandGrip_R"));
		Rifle->SetStaticMesh(Mesh);
		if (UMaterialInterface* Metal = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ashes/Materials/Instances/MI_HumanMetal_Dark.MI_HumanMetal_Dark")))
		{
			for (int32 Slot = 0; Slot < Rifle->GetNumMaterials(); ++Slot)
			{
				if (UMaterialInstanceDynamic* Finish = Rifle->CreateDynamicMaterialInstance(Slot, Metal))
				{
					// Its stains are placed in the world and would slide over something that is carried.
					Finish->SetScalarParameterValue(TEXT("GrimeAmount"), 0.0f);
					Finish->SetScalarParameterValue(TEXT("WearAmount"), 0.0f);
				}
			}
		}
		Rifle->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Rifle->SetCanEverAffectNavigation(false);
		Rifle->RegisterComponent();
		Body.GetOwner()->AddInstanceComponent(Rifle);
	}
}

AAHStoryStage::AAHStoryStage()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Stage"));
	SetActorEnableCollision(false);
}

AAHStoryStage* AAHStoryStage::Open(UWorld& World, const FString& ShotName, float Seconds)
{
	const FAHShot* Found = AHStoryShots::Find(ShotName);
	if (!Found)
	{
		UE_LOG(LogAshesOfHeaven, Warning, TEXT("[Stage] there is no scene %s"), *ShotName);
		return nullptr;
	}
	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Parameters.ObjectFlags |= RF_Transient;
	AAHStoryStage* Stage = World.SpawnActor<AAHStoryStage>(AAHStoryStage::StaticClass(), FTransform::Identity, Parameters);
	if (Stage)
	{
		Stage->Shot = *Found;
		Stage->Length = Seconds;
		Stage->Build();
	}
	return Stage;
}

void AAHStoryStage::Build()
{
	UWorld* World = GetWorld();
	bPausedWorld = World->IsPaused();
	WorldTime = World->TimeSeconds;
	if (bPausedWorld)
	{
		// Without this a picture taken in the pause keeps the history of the one before the scene.
		World->bIsCameraMoveableWhenPaused = true;
	}
	HideTheGame();
	for (TActorIterator<AAHHallShell> It(World); It; ++It)
	{
		It->Watch(GetPlace());
		Halls = *It;
	}

	for (const FAHShotActor& Performer : Shot.Actors)
	{
		AActor* Actor = SpawnRole(Performer);
		Troupe.Add(Actor);
		Grounds.Add(FindGround(Performer.At));
		UAnimSequence* Move = nullptr;
		UMaterialInstanceDynamic* Eye = nullptr;
		float Speed = Performer.Role == EAHShotRole::Vehicle ? FMath::Max(0.0f, Performer.Speed) : 0.0f;
		float Rate = 1.0f;
		if (USkeletalMeshComponent* Body = GetStageBody(Actor))
		{
			Move = LoadObject<UAnimSequence>(nullptr, *AHStoryShots::GetAnimation(Performer.Animation));
			if (Move)
			{
				// How fast the feet push the ground back. At any other speed they would slide.
				const double Way = Move->ExtractRootMotionFromRange(0.0, static_cast<double>(Move->GetPlayLength()), FAnimExtractContext(0.0, true)).GetTranslation().Size2D();
				float Natural = static_cast<float>(Way) / FMath::Max(0.1f, Move->GetPlayLength());
				if (Natural < 40.0f)
				{
					Natural = Performer.Animation.Contains(TEXT("Walk")) ? StageWalkSpeed : Performer.Animation.Contains(TEXT("Jog")) ? StageWalkSpeed * 2.2f : 0.0f;
				}
				Speed = Performer.Speed < 0.0f ? Natural : Performer.Speed;
				Rate = Natural > 0.0f && Speed > 0.0f ? FMath::Clamp(Speed / Natural, 0.4f, 1.6f) : 1.0f;
				UE_LOG(LogAshesOfHeaven, Display, TEXT("[Stage] %s walks %.0f, plays at %.2f"), *Performer.Animation, Natural, Rate);
				if (!Move->bEnableRootMotion && !Move->bForceRootLock)
				{
					Move->bForceRootLock = true;
					HeldRoots.Add(Move);
				}
				Body->PlayAnimation(Move, true);
				if (UAnimSingleNodeInstance* Instance = Body->GetSingleNodeInstance())
				{
					Instance->SetRootMotionMode(ERootMotionMode::IgnoreRootMotion);
					Instance->SetPlaying(false);
				}
			}
			const int32 Slot = Body->GetMaterialIndex(TEXT("Eyes"));
			Eye = Performer.Role == EAHShotRole::Person && Slot != INDEX_NONE ? Body->CreateDynamicMaterialInstance(Slot) : nullptr;
			if (Performer.bRifle)
			{
				GiveStageRifle(*Body);
			}
		}
		Moves.Add(Move);
		Eyes.Add(Eye);
		Speeds.Add(Speed);
		Rates.Add(Rate);
		if (Actor)
		{
			TArray<UMeshComponent*> Meshes;
			Actor->GetComponents(Meshes);
			for (UMeshComponent* Mesh : Meshes)
			{
				// A face is nearer here than anything the game ever shows of a person.
				Mesh->PrestreamTextures(Length + 2.0f, true);
				Mesh->bForceMipStreaming = true;
			}
		}
	}

	for (const FAHShotLight& Light : Shot.Lights)
	{
		UPointLightComponent* Lamp = NewObject<UPointLightComponent>(this);
		Lamp->SetupAttachment(RootComponent);
		Lamp->SetMobility(EComponentMobility::Movable);
		Lamp->SetIntensityUnits(ELightUnits::Candelas);
		Lamp->SetIntensity(0.0f);
		Lamp->SetLightColor(Light.Color);
		Lamp->SetAttenuationRadius(Light.Radius);
		Lamp->SetSourceRadius(Light.Source);
		Lamp->SetCastShadows(Light.bShadow);
		// It lights faces, not the air in front of the lens.
		Lamp->SetVolumetricScatteringIntensity(0.15f);
		Lamp->SetWorldLocation(Light.At);
		Lamp->RegisterComponent();
		Lamps.Add(Lamp);
	}
	Started.Init(false, Shot.Effects.Num());
	Advance(0.0f, 0.0f);
	int32 Played = 0;
	for (const AActor* Actor : Troupe)
	{
		Played += Actor ? 1 : 0;
	}
	ReportHiddenFaces();
	UE_LOG(LogAshesOfHeaven, Display, TEXT("[Stage] %s cast=%d of %d lights=%d hidden=%d paused=%s"), *Shot.Name, Played, Shot.Actors.Num(), Lamps.Num(), Hidden.Num(), bPausedWorld ? TEXT("true") : TEXT("false"));
}

void AAHStoryStage::ReportHiddenFaces() const
{
	const FVector From = GetPlace();
	FCollisionQueryParams Query(SCENE_QUERY_STAT(AHStoryStageSight), true, this);
	for (int32 Index = 0; Index < Troupe.Num(); ++Index)
	{
		FHitResult Hit;
		if (Troupe[Index] && Shot.Actors[Index].Role == EAHShotRole::Person
			&& GetWorld()->LineTraceSingleByObjectType(Hit, From, Troupe[Index]->GetActorLocation() + FVector(0.0, 0.0, 160.0), FCollisionObjectQueryParams(ECC_WorldStatic), Query))
		{
			UE_LOG(LogAshesOfHeaven, Display, TEXT("[Stage] %s: %s stands behind %s, %.0f in front of the camera"), *Shot.Name, AHStoryPeople::GetName(Shot.Actors[Index].Person), *GetNameSafe(Hit.GetActor()), Hit.Distance);
		}
	}
}

AActor* AAHStoryStage::SpawnRole(const FAHShotActor& Performer)
{
	UWorld* World = GetWorld();
	const FVector Feet(Performer.At.X, Performer.At.Y, FindGround(Performer.At));
	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Parameters.ObjectFlags |= RF_Transient;
	if (Performer.Role == EAHShotRole::Vehicle)
	{
		AAHManticoreVehicle* Vehicle = World->SpawnActor<AAHManticoreVehicle>(AAHManticoreVehicle::StaticClass(), Feet + FVector(0.0, 0.0, StageVehicleHeight), FRotator(0.0, static_cast<double>(Performer.Yaw), 0.0), Parameters);
		if (Vehicle)
		{
			Vehicle->SetActorTickEnabled(false);
			Vehicle->SetActorEnableCollision(false);
			// So that nobody takes it for the one the player drives.
			Vehicle->Tags.Add(FName(TEXT("StoryStage")));
		}
		return Vehicle;
	}

	if (Performer.Role == EAHShotRole::Prop)
	{
		const FString Package = FString::Printf(TEXT("/Game/Ashes/%s"), *Performer.Mesh);
		UStaticMesh* Mesh = FPackageName::DoesPackageExist(Package) ? LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("%s.%s"), *Package, *FPackageName::GetShortName(Package))) : nullptr;
		AStaticMeshActor* Thing = Mesh ? World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), Feet, FRotator(0.0, static_cast<double>(Performer.Yaw), 0.0), Parameters) : nullptr;
		if (Thing)
		{
			Thing->SetMobility(EComponentMobility::Movable);
			Thing->GetStaticMeshComponent()->SetStaticMesh(Mesh);
			Thing->SetActorScale3D(FVector(static_cast<double>(Performer.Scale)));
			Thing->SetActorEnableCollision(false);
		}
		return Thing;
	}

	ASkeletalMeshActor* Person = nullptr;
	const bool bGuard = Performer.Role == EAHShotRole::Guard;
	if (!bGuard)
	{
		Person = AHStoryPeople::Spawn(*World, Performer.Person, Feet, Performer.Yaw, *AHStoryShots::GetAnimation(Performer.Animation), Performer.Phase);
	}
	const bool bSoldier = bGuard || Performer.Person == EAHStoryPerson::Lucian || Performer.Person == EAHStoryPerson::Maya;
	if (!Person && bSoldier)
	{
		// A soldier with the helmet on; also stands in for a squad member whose face is missing.
		Person = World->SpawnActor<ASkeletalMeshActor>(ASkeletalMeshActor::StaticClass(), Feet, FRotator(0.0, static_cast<double>(Performer.Yaw) - 90.0, 0.0), Parameters);
		USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
		if (USkeletalMeshComponent* Body = GetStageBody(Person); Body && Mesh)
		{
			Body->SetMobility(EComponentMobility::Movable);
			Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Body->SetCanEverAffectNavigation(false);
			Body->SetSkeletalMesh(Mesh);
			AHSoldierArmor::Wear(*Body);
		}
	}
	if (USkeletalMeshComponent* Body = GetStageBody(Person))
	{
		Person->SetActorScale3D(FVector(static_cast<double>(Performer.Scale)));
		Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		Body->SetTickableWhenPaused(true);
		Body->SetForcedLOD(1);
		// Faces fill the picture, and a blurred one at the start of a scene is what people remember.
		Body->PrestreamTextures(60.0f, true);
	}
	return Person;
}

void AAHStoryStage::HideTheGame()
{
	TSet<AActor*> Seen;
	const auto Hide = [this, &Seen](AActor* Actor)
	{
		TArray<AActor*> Carried;
		Actor->GetAttachedActors(Carried, true, true);
		Carried.Add(Actor);
		for (AActor* Part : Carried)
		{
			bool bAlready = false;
			Seen.Add(Part, &bAlready);
			if (!bAlready && !Part->IsHidden())
			{
				Part->SetActorHiddenInGame(true);
				Hidden.Add(Part);
			}
		}
	};
	for (TActorIterator<APawn> It(GetWorld()); It; ++It)
	{
		// Whoever has fallen in the fight stays on the ground. The rest would stand frozen in the picture.
		const AAHCombatantCharacter* Fighter = Cast<AAHCombatantCharacter>(*It);
		if (!Fighter || !Fighter->IsCombatantDead() || Fighter->IsPlayerControlled())
		{
			Hide(*It);
		}
	}
	for (TActorIterator<AAHChapterTerminal> It(GetWorld()); It; ++It)
	{
		// The scene has one of its own, because the game puts this one up late.
		Hide(*It);
	}
	static const FName Figures[] = {FName(TEXT("MayaSerrin")), FName(TEXT("OtherLucian")), FName(TEXT("LucianPresentDay")), FName(TEXT("MayaPresentDay"))};
	for (TActorIterator<ASkeletalMeshActor> It(GetWorld()); It; ++It)
	{
		for (const FName& Figure : Figures)
		{
			if (It->ActorHasTag(Figure))
			{
				Hide(*It);
			}
		}
	}
}

double AAHStoryStage::FindGround(const FVector& At) const
{
	FCollisionQueryParams Query(SCENE_QUERY_STAT(AHStoryStage), true, this);
	FHitResult Hit;
	return GetWorld()->LineTraceSingleByObjectType(Hit, At + FVector(0.0, 0.0, 95.0), At - FVector(0.0, 0.0, 260.0), FCollisionObjectQueryParams(ECC_WorldStatic), Query)
		? Hit.ImpactPoint.Z : At.Z;
}

void AAHStoryStage::Place(int32 Index, float Time, float Delta)
{
	const FAHShotActor& Performer = Shot.Actors[Index];
	AActor* Actor = Troupe[Index];
	const FRotator Heading(0.0, static_cast<double>(Performer.Yaw), 0.0);
	FVector Feet = Performer.At + Heading.Vector() * static_cast<double>(Speeds[Index] * Time);
	Feet.Z = Grounds[Index];
	if (Speeds[Index] > 1.0f)
	{
		// The height only ever changes gently, or a walker would hop over every stone.
		const double Ground = FindGround(FVector(Feet.X, Feet.Y, Grounds[Index]));
		Grounds[Index] = Time <= 0.0f ? Ground : FMath::FInterpTo(Grounds[Index], Ground, static_cast<double>(Delta), 9.0);
		Feet.Z = Grounds[Index];
	}
	if (AAHManticoreVehicle* Vehicle = Cast<AAHManticoreVehicle>(Actor))
	{
		FRotator Stand = Heading;
		if (Speeds[Index] > 1.0f)
		{
			const FVector Axle = Heading.Vector() * 180.0;
			const double Front = FindGround(Feet + Axle);
			const double Back = FindGround(Feet - Axle);
			const double Pitch = FMath::RadiansToDegrees(FMath::Atan2(Front - Back, 360.0));
			Stand.Pitch = Time <= 0.0f ? Pitch : FMath::FInterpTo(Vehicle->GetActorRotation().Pitch, Pitch, static_cast<double>(Delta), 5.0);
			Stand.Roll = static_cast<double>(FMath::Sin(Time * 5.3f) * 0.5f);
			Feet.Z += static_cast<double>(FMath::Sin(Time * 8.7f) * 1.2f);
		}
		Vehicle->SetActorLocationAndRotation(Feet + FVector(0.0, 0.0, StageVehicleHeight), Stand);
		Vehicle->PoseModel(Delta, Speeds[Index], FMath::Sin(Time * 0.8f) * 0.12f, FMath::Sin(Time * 0.5f + 0.6f) * 24.0f, 3.0f);
		return;
	}

	USkeletalMeshComponent* Body = GetStageBody(Actor);
	if (!Body)
	{
		return;
	}
	Actor->SetActorLocation(Feet);
	if (UAnimSequence* Move = Moves[Index])
	{
		if (UAnimSingleNodeInstance* Instance = Body->GetSingleNodeInstance())
		{
			Instance->SetPosition(FMath::Fmod(Performer.Phase + Time * Rates[Index], FMath::Max(0.1f, Move->GetPlayLength())), false);
		}
	}
	FAHFace Mood;
	float Glow = 0.0f;
	Shot.GetMood(Index, Time, Mood, Glow);
	if (UAHFaceComponent* Face = Actor->FindComponentByClass<UAHFaceComponent>())
	{
		Face->Mood = Mood;
	}
	if (Eyes[Index])
	{
		Eyes[Index]->SetScalarParameterValue(TEXT("Glow"), Glow);
	}
}

void AAHStoryStage::Advance(float Time, float Delta)
{
	Now = Time;
	for (int32 Index = 0; Index < Troupe.Num(); ++Index)
	{
		if (Troupe[Index])
		{
			Place(Index, Time, Delta);
		}
	}
	const double Along = static_cast<double>(FMath::Clamp(Time / FMath::Max(0.1f, Length), 0.0f, 1.0f));
	for (int32 Index = 0; Index < Lamps.Num(); ++Index)
	{
		const FAHShotLight& Light = Shot.Lights[Index];
		Lamps[Index]->SetIntensity(Light.Candela * FAHShot::GetLevel(Light, Time, Index));
		Lamps[Index]->SetWorldLocation(FMath::Lerp(Light.At, Light.To, Along));
	}
	for (int32 Index = 0; Index < Shot.Effects.Num(); ++Index)
	{
		const FAHShotEffect& Effect = Shot.Effects[Index];
		if (Started[Index] || Time < Effect.Start)
		{
			continue;
		}
		Started[Index] = true;
		const FString Package = FString::Printf(TEXT("/Game/Ashes/VFX/%s"), *Effect.Name);
		UNiagaraSystem* System = FPackageName::DoesPackageExist(Package) ? LoadObject<UNiagaraSystem>(nullptr, *FString::Printf(TEXT("%s.%s"), *Package, *Effect.Name)) : nullptr;
		if (!System)
		{
			UE_LOG(LogAshesOfHeaven, Warning, TEXT("[Stage] no effect %s"), *Effect.Name);
			continue;
		}
		if (UNiagaraComponent* Smoke = UNiagaraFunctionLibrary::SpawnSystemAttached(System, RootComponent, NAME_None, Effect.At, FRotator::ZeroRotator, EAttachLocation::KeepWorldPosition, false, true, ENCPoolMethod::None, false))
		{
			Smoke->SetWorldScale3D(FVector(static_cast<double>(Effect.Scale)));
			if (Effect.Warm > 0.0f)
			{
				Smoke->AdvanceSimulation(FMath::CeilToInt(Effect.Warm * 10.0f), 0.1f);
			}
		}
	}
	if (bPausedWorld && Delta > 0.0f)
	{
		// Materials read this clock, and it stands still in the pause.
		GetWorld()->TimeSeconds += static_cast<double>(Delta);
		AdvanceEffects(Delta);
	}
}

FVector AAHStoryStage::GetPlace() const
{
	return Shot.Camera.From + (Shot.Camera.bRide && Shot.Actors.IsValidIndex(Shot.Camera.Follow) ? Shot.Actors[Shot.Camera.Follow].At : FVector::ZeroVector);
}

void AAHStoryStage::AdvanceEffects(float Delta) const
{
	const FVector Place = GetPlace();
	// The fires of the level burn on. What is far away is not worth the time.
	constexpr double Reach = 6500.0;
	for (TObjectIterator<UNiagaraComponent> It; It; ++It)
	{
		UNiagaraComponent* Smoke = *It;
		if (Smoke->GetWorld() == GetWorld() && Smoke->IsRegistered() && Smoke->IsActive() && Smoke->IsVisible()
			&& FVector::DistSquared(Smoke->GetComponentLocation(), Place) < Reach * Reach)
		{
			Smoke->AdvanceSimulation(1, FMath::Min(Delta, 0.1f));
			Smoke->MarkRenderDynamicDataDirty();
		}
	}
}

void AAHStoryStage::Film(ACameraActor& Camera) const
{
	FVector Followed = FVector::ZeroVector;
	if (Shot.Camera.Follow != INDEX_NONE)
	{
		const AActor* Actor = Troupe[Shot.Camera.Follow];
		Followed = Actor ? Actor->GetActorLocation() : Shot.Actors[Shot.Camera.Follow].At;
	}
	FVector Location;
	FRotator Rotation;
	float Lens = 40.0f;
	float Focus = 0.0f;
	Shot.GetView(Now, Length, Followed, Location, Rotation, Lens, Focus);
	Camera.SetActorLocationAndRotation(Location, Rotation);
	UCameraComponent* Component = Camera.GetCameraComponent();
	Component->SetFieldOfView(Lens);
	FPostProcessSettings& Look = Component->PostProcessSettings;
	Component->SetPostProcessBlendWeight(1.0f);
	Look.bOverride_AutoExposureBias = true;
	Look.AutoExposureBias = Shot.Camera.Bias;
	if (Shot.Camera.Stop > 0.0f)
	{
		// What is behind them goes soft, as through the lens of a film camera.
		Look.bOverride_DepthOfFieldFstop = true;
		Look.DepthOfFieldFstop = Shot.Camera.Stop;
		Look.bOverride_DepthOfFieldSensorWidth = true;
		Look.DepthOfFieldSensorWidth = 36.0f;
		Look.bOverride_DepthOfFieldFocalDistance = true;
		Look.DepthOfFieldFocalDistance = Focus;
	}
}

void AAHStoryStage::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	for (UAnimSequence* Held : HeldRoots)
	{
		if (Held)
		{
			Held->bForceRootLock = false;
		}
	}
	HeldRoots.Reset();
	for (AActor* Actor : Troupe)
	{
		if (Actor && EndPlayReason == EEndPlayReason::Destroyed)
		{
			Actor->Destroy();
		}
	}
	Troupe.Reset();
	for (const TWeakObjectPtr<AActor>& Actor : Hidden)
	{
		if (Actor.IsValid())
		{
			Actor->SetActorHiddenInGame(false);
		}
	}
	Hidden.Reset();
	if (Halls.IsValid() && EndPlayReason == EEndPlayReason::Destroyed)
	{
		Halls->StopWatching();
	}
	if (bPausedWorld && GetWorld())
	{
		GetWorld()->TimeSeconds = WorldTime;
		GetWorld()->bIsCameraMoveableWhenPaused = false;
	}
	Super::EndPlay(EndPlayReason);
}
