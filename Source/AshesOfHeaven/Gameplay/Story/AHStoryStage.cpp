#include "Gameplay/Story/AHStoryStage.h"

#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Animation/SkeletalMeshActor.h"
#include "AshesOfHeaven.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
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
#include "Gameplay/Enemies/AHEnemyDefinition.h"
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

	/** What the game knows about an enemy, or nothing where this copy has no body for it. */
	UAHEnemyDefinition* FindStageCreature(const FString& Name)
	{
		const FString Asset = FString::Printf(TEXT("DA_Enemy_%s"), *Name);
		const FString Package = FString::Printf(TEXT("/Game/Ashes/Data/Enemies/%s"), *Asset);
		UAHEnemyDefinition* Definition = FPackageName::DoesPackageExist(Package) ? LoadObject<UAHEnemyDefinition>(nullptr, *FString::Printf(TEXT("%s.%s"), *Package, *Asset)) : nullptr;
		return Definition && Definition->IsBodyInstalled() ? Definition : nullptr;
	}

	UAnimSequence* FindCreatureMove(const UAHEnemyDefinition& Definition, const FString& Name, float& OutNatural)
	{
		const FAHCreatureAnimationSet Set = Definition.ResolveVisuals(false).Locomotion;
		TSoftObjectPtr<UAnimSequenceBase> Clip = Set.Idle;
		OutNatural = 0.0f;
		if (Name == TEXT("Walk"))
		{
			Clip = Set.Walk;
			OutNatural = Set.WalkReferenceSpeed;
		}
		else if (Name == TEXT("Run"))
		{
			Clip = Set.Run;
			OutNatural = Set.RunReferenceSpeed;
		}
		else if (Name == TEXT("Attack"))
		{
			Clip = Set.Attack;
		}
		else if (Name == TEXT("Death"))
		{
			Clip = Set.Death;
		}
		return Cast<UAnimSequence>(Clip.LoadSynchronous());
	}

	/** The same finish the fights give a body. */
	void PaintStageCreature(USkeletalMeshComponent& Body, const FAHEnemyVisualPayload& Visuals)
	{
		for (int32 Slot = 0; Slot < Visuals.Materials.Num(); ++Slot)
		{
			UMaterialInterface* Material = Visuals.Materials[Slot].LoadSynchronous();
			UMaterialInstanceDynamic* Paint = Material ? Body.CreateDynamicMaterialInstance(Slot, Material) : nullptr;
			if (Paint)
			{
				Paint->SetVectorParameterValue(TEXT("BaseTint"), FLinearColor(0.075f, 0.095f, 0.130f));
				Paint->SetScalarParameterValue(TEXT("Roughness"), 0.55f);
				Paint->SetScalarParameterValue(TEXT("Metallic"), 0.10f);
				Paint->SetScalarParameterValue(TEXT("GrimeAmount"), 0.12f);
				Paint->SetScalarParameterValue(TEXT("WearAmount"), 0.10f);
				Paint->SetScalarParameterValue(TEXT("EdgeVariation"), 0.35f);
			}
		}
		const int32 Drool = Body.GetMaterialIndex(TEXT("Hound_02"));
		for (int32 Level = 0; Drool != INDEX_NONE && Level < Body.GetNumLODs(); ++Level)
		{
			Body.ShowMaterialSection(Drool, INDEX_NONE, false, Level);
		}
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
	DimTheLevel();

	for (const FAHShotActor& Role : Shot.Actors)
	{
		AActor* Actor = SpawnRole(Role);
		Troupe.Add(Actor);
		Grounds.Add(FindGround(Role.At));
		Places.Add(Role.At);
		FTransform Stance = FTransform::Identity;
		const UAHEnemyDefinition* Creature = Role.Role == EAHShotRole::Creature ? FindStageCreature(Role.Mesh) : nullptr;
		UAnimSequence* Move = nullptr;
		UMaterialInstanceDynamic* Eye = nullptr;
		float Speed = Role.Role == EAHShotRole::Vehicle ? FMath::Max(0.0f, Role.Speed) : 0.0f;
		float Rate = 1.0f;
		if (USkeletalMeshComponent* Body = GetStageBody(Actor))
		{
			float Known = 0.0f;
			if (Creature)
			{
				const FAHEnemyVisualPayload Visuals = Creature->ResolveVisuals(false);
				const double Half = Creature->CombatDefaults.CapsuleHalfHeight > 0.0f ? static_cast<double>(Creature->CombatDefaults.CapsuleHalfHeight) : 96.0;
				Stance = Visuals.bOverrideMeshTransform
					? FTransform(Visuals.MeshRotation, Visuals.MeshOffset + FVector(0.0, 0.0, Half), Visuals.MeshScale)
					: FTransform(FRotator(0.0, -90.0, 0.0), FVector::ZeroVector, Visuals.MeshScale);
				Move = FindCreatureMove(*Creature, Role.Animation, Known);
			}
			else
			{
				Move = LoadObject<UAnimSequence>(nullptr, *AHStoryShots::GetAnimation(Role.Animation));
			}
			if (Move)
			{
				// How fast the feet push the ground back. At any other speed they would slide.
				const double Way = Move->ExtractRootMotionFromRange(0.0, static_cast<double>(Move->GetPlayLength()), FAnimExtractContext(0.0, true)).GetTranslation().Size2D();
				float Natural = static_cast<float>(Way) / FMath::Max(0.1f, Move->GetPlayLength());
				if (Creature)
				{
					Natural = Known;
				}
				else if (Natural < 40.0f)
				{
					Natural = Role.Animation.Contains(TEXT("Walk")) ? StageWalkSpeed : Role.Animation.Contains(TEXT("Jog")) ? StageWalkSpeed * 2.2f : 0.0f;
				}
				Speed = Role.Speed < 0.0f ? Natural : Role.Speed;
				Rate = Natural > 0.0f && Speed > 0.0f ? FMath::Clamp(Speed / Natural, 0.4f, 1.6f) : 1.0f;
				Rate *= Role.Tempo * (Creature ? FMath::Max(0.01f, FMath::Abs(Move->RateScale)) : 1.0f);
				if (Role.Animation.EndsWith(TEXT("WalkBack")))
				{
					Speed = -Speed;
				}
				UE_LOG(LogAshesOfHeaven, Display, TEXT("[Stage] %s walks %.0f, plays at %.2f"), *Role.Animation, Natural, Rate);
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
			Eye = Role.Role == EAHShotRole::Person && Slot != INDEX_NONE ? Body->CreateDynamicMaterialInstance(Slot) : nullptr;
			if (Creature && Role.Glow > 0.0f && Body->GetNumMaterials() > 1)
			{
				Eye = Cast<UMaterialInstanceDynamic>(Body->GetMaterial(1));
			}
			if (Role.bRifle)
			{
				GiveStageRifle(*Body);
			}
		}
		Moves.Add(Move);
		Eyes.Add(Eye);
		Speeds.Add(Speed);
		Rates.Add(Rate);
		Stances.Add(Stance);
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
		USpotLightComponent* Beam = Light.Cone > 0.0f ? NewObject<USpotLightComponent>(this) : nullptr;
		UPointLightComponent* Lamp = Beam ? Beam : NewObject<UPointLightComponent>(this);
		if (Beam)
		{
			Beam->SetInnerConeAngle(Light.Inner >= 0.0f ? Light.Inner : Light.Cone * 0.35f);
			Beam->SetOuterConeAngle(Light.Cone);
			Beam->bCastVolumetricShadow = Light.bShadow && Light.Air > 0.5f;
		}
		Lamp->SetupAttachment(RootComponent);
		Lamp->SetMobility(EComponentMobility::Movable);
		Lamp->SetIntensityUnits(ELightUnits::Candelas);
		Lamp->SetIntensity(0.0f);
		Lamp->SetLightColor(Light.Color);
		Lamp->SetAttenuationRadius(Light.Radius);
		Lamp->SetSourceRadius(Light.Source);
		Lamp->SetCastShadows(Light.bShadow);
		// Normally it lights faces, not the air in front of the lens.
		Lamp->SetVolumetricScatteringIntensity(Light.Air);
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

AActor* AAHStoryStage::SpawnRole(const FAHShotActor& Role)
{
	UWorld* World = GetWorld();
	const FVector Feet(Role.At.X, Role.At.Y, FindGround(Role.At));
	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Parameters.ObjectFlags |= RF_Transient;
	if (Role.Role == EAHShotRole::Vehicle)
	{
		AAHManticoreVehicle* Vehicle = World->SpawnActor<AAHManticoreVehicle>(AAHManticoreVehicle::StaticClass(), Feet + FVector(0.0, 0.0, StageVehicleHeight), FRotator(0.0, static_cast<double>(Role.Yaw), 0.0), Parameters);
		if (Vehicle)
		{
			Vehicle->SetActorTickEnabled(false);
			Vehicle->SetActorEnableCollision(false);
			// So that nobody takes it for the one the player drives.
			Vehicle->Tags.Add(FName(TEXT("StoryStage")));
		}
		return Vehicle;
	}

	if (Role.Role == EAHShotRole::Prop)
	{
		const FString Package = FString::Printf(TEXT("/Game/Ashes/%s"), *Role.Mesh);
		UStaticMesh* Mesh = FPackageName::DoesPackageExist(Package) ? LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("%s.%s"), *Package, *FPackageName::GetShortName(Package))) : nullptr;
		AStaticMeshActor* Thing = Mesh ? World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), Feet, FRotator(0.0, static_cast<double>(Role.Yaw), 0.0), Parameters) : nullptr;
		if (Thing)
		{
			Thing->SetMobility(EComponentMobility::Movable);
			Thing->GetStaticMeshComponent()->SetStaticMesh(Mesh);
			Thing->SetActorScale3D(FVector(static_cast<double>(Role.Scale)));
			Thing->SetActorEnableCollision(false);
		}
		return Thing;
	}

	if (Role.Role == EAHShotRole::Creature)
	{
		const UAHEnemyDefinition* Definition = FindStageCreature(Role.Mesh);
		const FAHEnemyVisualPayload Visuals = Definition ? Definition->ResolveVisuals(false) : FAHEnemyVisualPayload();
		USkeletalMesh* Mesh = Visuals.SkeletalMesh.LoadSynchronous();
		if (!Mesh)
		{
			UE_LOG(LogAshesOfHeaven, Warning, TEXT("[Stage] there is no creature %s"), *Role.Mesh);
			return nullptr;
		}
		ASkeletalMeshActor* Beast = World->SpawnActor<ASkeletalMeshActor>(ASkeletalMeshActor::StaticClass(), Feet, FRotator(0.0, static_cast<double>(Role.Yaw), 0.0), Parameters);
		if (USkeletalMeshComponent* Body = GetStageBody(Beast))
		{
			Body->SetMobility(EComponentMobility::Movable);
			Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Body->SetCanEverAffectNavigation(false);
			Body->SetSkeletalMesh(Mesh);
			PaintStageCreature(*Body, Visuals);
			Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
			Body->SetTickableWhenPaused(true);
			Body->SetForcedLOD(1);
			Body->PrestreamTextures(60.0f, true);
		}
		return Beast;
	}

	ASkeletalMeshActor* Person = nullptr;
	const bool bGuard = Role.Role == EAHShotRole::Guard;
	if (!bGuard)
	{
		Person = AHStoryPeople::Spawn(*World, Role.Person, Feet, Role.Yaw, *AHStoryShots::GetAnimation(Role.Animation), Role.Phase);
	}
	const bool bSoldier = bGuard || Role.Person == EAHStoryPerson::Lucian || Role.Person == EAHStoryPerson::Maya;
	if (!Person && bSoldier)
	{
		// A soldier with the helmet on; also stands in for a squad member whose face is missing.
		Person = World->SpawnActor<ASkeletalMeshActor>(ASkeletalMeshActor::StaticClass(), Feet, FRotator(0.0, static_cast<double>(Role.Yaw) - 90.0, 0.0), Parameters);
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
		Person->SetActorScale3D(FVector(static_cast<double>(Role.Scale)));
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
	const FAHShotActor& Role = Shot.Actors[Index];
	AActor* Actor = Troupe[Index];
	const FRotator Heading(0.0, static_cast<double>(Role.Yaw), 0.0);
	// How long this one has been moving.
	const float Since = FMath::Max(0.0f, Time - FMath::Max(0.0f, Role.Start));
	FVector Feet = Role.At + Heading.Vector() * static_cast<double>(Speeds[Index] * Since);
	Feet.Z = Grounds[Index];
	if (FMath::Abs(Speeds[Index]) > 1.0f)
	{
		// The height only ever changes gently, or a walker would hop over every stone.
		const double Ground = FindGround(FVector(Feet.X, Feet.Y, Grounds[Index]));
		Grounds[Index] = Time <= 0.0f ? Ground : FMath::FInterpTo(Grounds[Index], Ground, static_cast<double>(Delta), 9.0);
		Feet.Z = Grounds[Index];
	}
	Places[Index] = Feet;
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
	Feet.Z += static_cast<double>(Role.Lift);
	if (Role.Role == EAHShotRole::Creature)
	{
		const FRotator Turned(static_cast<double>(Role.Pitch), static_cast<double>(Role.Yaw), static_cast<double>(Role.Roll));
		Actor->SetActorTransform(Stances[Index] * FTransform(Turned, Feet, FVector(static_cast<double>(Role.Scale))));
	}
	else
	{
		Actor->SetActorLocation(Feet);
	}
	if (UAnimSequence* Move = Moves[Index])
	{
		if (UAnimSingleNodeInstance* Instance = Body->GetSingleNodeInstance())
		{
			const float End = FMath::Max(0.1f, Move->GetPlayLength());
			const float At = Role.Phase + Since * Rates[Index];
			Instance->SetPosition(Role.bOnce ? FMath::Clamp(At, 0.0f, End - 0.01f) : FMath::Fmod(At, End), false);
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
		Eyes[Index]->SetScalarParameterValue(Role.Role == EAHShotRole::Creature ? FName(TEXT("EmissiveStrength")) : FName(TEXT("Glow")), Glow);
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
		const FVector Hangs = GetLightPlace(Light, FMath::Lerp(Light.At, Light.To, Along));
		Lamps[Index]->SetWorldLocation(Hangs);
		if (Light.Cone > 0.0f)
		{
			Lamps[Index]->SetWorldRotation((GetLightPlace(Light, FMath::Lerp(Light.Look, Light.LookTo, Along)) - Hangs).Rotation());
		}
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
		Followed = Actor && Shot.Actors[Shot.Camera.Follow].Role != EAHShotRole::Creature ? Actor->GetActorLocation() : Places[Shot.Camera.Follow];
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
	if (Shot.Grade.Exposure > 0.0f)
	{
		// Darkness that stays dark: the eye does not get used to it.
		Look.bOverride_AutoExposureMinBrightness = true;
		Look.AutoExposureMinBrightness = Shot.Grade.Exposure;
		Look.bOverride_AutoExposureMaxBrightness = true;
		Look.AutoExposureMaxBrightness = Shot.Grade.Exposure;
	}
	if (Shot.Grade.Bloom >= 0.0f)
	{
		Look.bOverride_BloomIntensity = true;
		Look.BloomIntensity = Shot.Grade.Bloom;
	}
}

FVector AAHStoryStage::GetLightPlace(const FAHShotLight& Light, const FVector& Offset) const
{
	return Light.On != INDEX_NONE
		? Places[Light.On] + FRotator(0.0, static_cast<double>(Shot.Actors[Light.On].Yaw), 0.0).RotateVector(Offset) : Offset;
}

void AAHStoryStage::DimTheLevel()
{
	if (!Shot.Grade.bSet)
	{
		return;
	}
	for (TObjectIterator<ULightComponentBase> It; It; ++It)
	{
		ULightComponentBase* Light = *It;
		if (Light->GetWorld() != GetWorld() || !Light->IsRegistered() || Light->GetOwner() == this)
		{
			continue;
		}
		USkyLightComponent* Sky = Cast<USkyLightComponent>(Light);
		ULightComponent* Lamp = Cast<ULightComponent>(Light);
		const float Share = Sky || Light->IsA<UDirectionalLightComponent>() ? Shot.Grade.Sky : Shot.Grade.Lamps;
		FDimmed& Was = Dimmed.AddDefaulted_GetRef();
		Was.Light = Light;
		Was.Intensity = Light->Intensity;
		Was.bVisible = Light->GetVisibleFlag();
		if (Sky)
		{
			Sky->SetIntensity(Was.Intensity * Share);
		}
		else if (Lamp)
		{
			Lamp->SetIntensity(Was.Intensity * Share);
			// Some lamps flicker and would set their own brightness again.
			if (Share <= 0.0f)
			{
				Lamp->SetVisibility(false);
			}
		}
	}
	for (TObjectIterator<UExponentialHeightFogComponent> It; It; ++It)
	{
		if (It->GetWorld() == GetWorld() && It->IsRegistered())
		{
			// The numbers of AAHChapterOneDirector.
			It->SetFogDensity(0.012f * Shot.Grade.Fog);
			It->SetSecondFogDensity(0.02f * Shot.Grade.Fog);
			It->SetFogInscatteringColor(FLinearColor(0.42f, 0.44f, 0.49f) * Shot.Grade.Sky);
			It->SetStartDistance(0.0f);
		}
	}
	UE_LOG(LogAshesOfHeaven, Display, TEXT("[Stage] %s dims %d lights, sky %.2f lamps %.2f"), *Shot.Name, Dimmed.Num(), Shot.Grade.Sky, Shot.Grade.Lamps);
}

void AAHStoryStage::LightTheLevel()
{
	for (const FDimmed& Was : Dimmed)
	{
		if (USkyLightComponent* Sky = Cast<USkyLightComponent>(Was.Light.Get()))
		{
			Sky->SetIntensity(Was.Intensity);
		}
		else if (ULightComponent* Lamp = Cast<ULightComponent>(Was.Light.Get()))
		{
			Lamp->SetIntensity(Was.Intensity);
			Lamp->SetVisibility(Was.bVisible);
		}
	}
	if (!Dimmed.IsEmpty())
	{
		for (TObjectIterator<UExponentialHeightFogComponent> It; It; ++It)
		{
			if (It->GetWorld() == GetWorld() && It->IsRegistered())
			{
				It->SetFogDensity(0.012f);
				It->SetSecondFogDensity(0.02f);
				It->SetFogInscatteringColor(FLinearColor(0.42f, 0.44f, 0.49f));
				It->SetStartDistance(600.0f);
			}
		}
	}
	Dimmed.Reset();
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
	LightTheLevel();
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
