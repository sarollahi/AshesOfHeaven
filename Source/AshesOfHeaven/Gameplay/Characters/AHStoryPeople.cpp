#include "Gameplay/Characters/AHStoryPeople.h"

#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Animation/SkeletalMeshActor.h"
#include "AshesOfHeaven.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Gameplay/Chapter/AHDialogueSubsystem.h"
#include "Gameplay/Characters/AHSoldierArmor.h"
#include "Misc/PackageName.h"

namespace
{
	struct FStoryPersonEntry
	{
		const TCHAR* Name;
		/** As the dialogue calls them. */
		const TCHAR* Speaker;
		bool bArmor;
	};

	// In the order of EAHStoryPerson.
	const FStoryPersonEntry StoryPersons[] = {
		{TEXT("Lucian"), TEXT("LUCIAN"), true},
		{TEXT("Maya"), TEXT("MAYA"), true},
		{TEXT("Sael"), TEXT("SAEL"), false},
		{TEXT("Ivo"), TEXT("IVO"), false},
		{TEXT("Survivor"), TEXT("SURVIVOR"), false},
		{TEXT("WalkerMan"), TEXT(""), false},
		{TEXT("WalkerWoman"), TEXT(""), false},
	};

	FString GetStoryPersonPackage(const FStoryPersonEntry& Entry)
	{
		return FString::Printf(TEXT("/Game/Ashes/Characters/People/%s/SKM_%s"), Entry.Name, Entry.Name);
	}

	/** The same number between 0 and 1 for the same moment of the same face. */
	float FaceChance(int32 Index, int32 Seed)
	{
		return FMath::Frac(FMath::Sin(static_cast<float>(Index) * 12.9898f + static_cast<float>(Seed) * 78.233f) * 43758.547f);
	}
}

const TCHAR* AHStoryPeople::GetName(EAHStoryPerson Person)
{
	return StoryPersons[static_cast<int32>(Person)].Name;
}

TArray<FSoftObjectPath> AHStoryPeople::GetAssetPaths()
{
	TArray<FSoftObjectPath> Paths;
	for (const FStoryPersonEntry& Entry : StoryPersons)
	{
		const FString Package = GetStoryPersonPackage(Entry);
		if (FPackageName::DoesPackageExist(Package))
		{
			Paths.Add(FSoftObjectPath(FString::Printf(TEXT("%s.SKM_%s"), *Package, Entry.Name)));
		}
	}
	return Paths;
}

bool AHStoryPeople::Become(USkeletalMeshComponent& Body, EAHStoryPerson Person, const FAHSoldierArmorLook* Worn)
{
	const FStoryPersonEntry& Entry = StoryPersons[static_cast<int32>(Person)];
	const FString Package = GetStoryPersonPackage(Entry);
	USkeletalMesh* Mesh = FPackageName::DoesPackageExist(Package)
		? Cast<USkeletalMesh>(FSoftObjectPath(FString::Printf(TEXT("%s.SKM_%s"), *Package, Entry.Name)).TryLoad()) : nullptr;
	if (!Mesh)
	{
		UE_LOG(LogAshesOfHeaven, Warning, TEXT("[Story] no face for %s in this build"), Entry.Name);
		return false;
	}
	Body.EmptyOverrideMaterials();
	Body.SetSkeletalMesh(Mesh, false);
	// Our own Lucian and Maya are modelled in their armour; only a body without plates gets the field armour.
	if (Entry.bArmor && Body.GetMaterialIndex(TEXT("Plates")) == INDEX_NONE)
	{
		FAHSoldierArmorLook Look;
		if (Worn)
		{
			Look = *Worn;
		}
		else if (Person == EAHStoryPerson::Maya)
		{
			Look.Plate = FLinearColor(0.110f, 0.120f, 0.130f);
		}
		Look.bHelmet = false;
		Look.bOwnBody = true;
		AHSoldierArmor::Wear(Body, Look);
	}
	if (AActor* Owner = Body.GetOwner(); Owner && !Owner->FindComponentByClass<UAHFaceComponent>())
	{
		UAHFaceComponent* Face = NewObject<UAHFaceComponent>(Owner);
		Face->Speaker = Entry.Speaker[0] != 0 ? FName(Entry.Speaker) : NAME_None;
		Face->Seed = static_cast<int32>(Person);
		Face->RegisterComponent();
		Owner->AddInstanceComponent(Face);
	}
	return true;
}

ASkeletalMeshActor* AHStoryPeople::Spawn(UWorld& World, EAHStoryPerson Person, const FVector& Feet, float Yaw, const TCHAR* Animation, float AnimationAt)
{
	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Parameters.ObjectFlags |= RF_Transient;
	// A mannequin looks along its own Y.
	ASkeletalMeshActor* Actor = World.SpawnActor<ASkeletalMeshActor>(ASkeletalMeshActor::StaticClass(), Feet, FRotator(0.0, static_cast<double>(Yaw) - 90.0, 0.0), Parameters);
	USkeletalMeshComponent* Body = Actor ? Actor->GetSkeletalMeshComponent() : nullptr;
	if (!Body)
	{
		return nullptr;
	}
	Body->SetMobility(EComponentMobility::Movable);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetCanEverAffectNavigation(false);
	if (!Become(*Body, Person))
	{
		Actor->Destroy();
		return nullptr;
	}
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	if (UAnimSequence* Sequence = LoadObject<UAnimSequence>(nullptr, Animation))
	{
		Body->PlayAnimation(Sequence, true);
		if (UAnimSingleNodeInstance* Instance = Body->GetSingleNodeInstance())
		{
			// Whoever walks is moved by the scene, not by the animation.
			Instance->SetRootMotionMode(ERootMotionMode::IgnoreRootMotion);
			Instance->SetPosition(FMath::Fmod(AnimationAt, FMath::Max(0.1f, Sequence->GetPlayLength())), false);
		}
	}
	return Actor;
}

FAHFace AHStoryPeople::GetWaiting(float Time, int32 Seed)
{
	FAHFace Face;
	// A blink every three seconds or so, and now and then two.
	constexpr float Every = 3.1f;
	const int32 Turn = FMath::FloorToInt(Time / Every);
	const float At = 0.4f + FaceChance(Turn, Seed) * (Every - 1.0f);
	const auto Lid = [](float Since)
	{
		return Since < 0.0f || Since > 0.24f ? 0.0f : Since < 0.08f ? Since / 0.08f : 1.0f - (Since - 0.08f) / 0.16f;
	};
	const float Local = Time - static_cast<float>(Turn) * Every;
	Face.Blink = Lid(Local - At);
	if (FaceChance(Turn, Seed + 17) > 0.72f)
	{
		Face.Blink = FMath::Max(Face.Blink, Lid(Local - At - 0.30f));
	}
	// The eyes jump to a new place, they do not glide there.
	constexpr float Look = 1.35f;
	const int32 Glance = FMath::FloorToInt(Time / Look);
	const float Arrived = FMath::Clamp((Time - static_cast<float>(Glance) * Look) / 0.06f, 0.0f, 1.0f);
	const auto Place = [Seed](int32 Index, int32 Kind) { return (FaceChance(Index, Seed + Kind) - 0.5f) * 0.44f; };
	Face.LookSide = FMath::Lerp(Place(Glance - 1, 31), Place(Glance, 31), Arrived);
	Face.LookUp = FMath::Lerp(Place(Glance - 1, 47), Place(Glance, 47), Arrived) * 0.5f;
	Face.BrowsWorry = 0.10f + 0.08f * FMath::Sin(Time * 0.37f + static_cast<float>(Seed));
	return Face;
}

void AHStoryPeople::Speak(FAHFace& Face, float Time, float Strength)
{
	// Syllables come about five times a second; no two are open equally wide.
	const float Beat = Time * 5.2f;
	const int32 Syllable = FMath::FloorToInt(Beat);
	const float Open = FMath::Sin((Beat - static_cast<float>(Syllable)) * UE_PI);
	const float Wide = 0.25f + 0.75f * FaceChance(Syllable, 5);
	Face.JawOpen += 0.34f * Open * Wide * Strength;
	Face.Round += 0.45f * Open * FMath::Max(0.0f, FaceChance(Syllable, 9) - 0.55f) * 2.0f * Strength;
	Face.Press += (1.0f - Open) * 0.25f * (FaceChance(Syllable, 13) > 0.7f ? 1.0f : 0.0f) * Strength;
	Face.BrowsWorry += 0.12f * FMath::Sin(Time * 2.3f) * Strength;
}

void AHStoryPeople::Show(USkeletalMeshComponent& Body, const FAHFace& Face)
{
	const auto Set = [&Body](const TCHAR* Name, float Value) { Body.SetMorphTarget(FName(Name), Value, false); };
	Set(TEXT("Blink"), FMath::Clamp(Face.Blink, 0.0f, 1.0f));
	Set(TEXT("Wide"), FMath::Clamp(Face.Wide, 0.0f, 1.0f));
	Set(TEXT("BrowsDown"), FMath::Clamp(Face.BrowsDown, 0.0f, 1.0f));
	Set(TEXT("BrowsWorry"), FMath::Clamp(Face.BrowsWorry, 0.0f, 1.0f));
	Set(TEXT("JawOpen"), FMath::Clamp(Face.JawOpen, 0.0f, 1.0f));
	Set(TEXT("Smile"), FMath::Clamp(Face.Smile, 0.0f, 1.0f));
	Set(TEXT("Frown"), FMath::Clamp(Face.Frown, 0.0f, 1.0f));
	Set(TEXT("Press"), FMath::Clamp(Face.Press, 0.0f, 1.0f));
	Set(TEXT("Round"), FMath::Clamp(Face.Round, 0.0f, 1.0f));
	Set(TEXT("LookSide"), FMath::Clamp(Face.LookSide, -1.0f, 1.0f));
	Set(TEXT("LookUp"), FMath::Clamp(Face.LookUp, -1.0f, 1.0f));
}

UAHFaceComponent::UAHFaceComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	PrimaryComponentTick.bTickEvenWhenPaused = true;
}

void UAHFaceComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	USkeletalMeshComponent* Body = GetOwner() ? GetOwner()->FindComponentByClass<USkeletalMeshComponent>() : nullptr;
	if (!Body)
	{
		return;
	}
	Time += DeltaTime;
	const UAHDialogueSubsystem* Dialogue = GetWorld()->GetSubsystem<UAHDialogueSubsystem>();
	const bool bSpeaks = Speaker != NAME_None && Dialogue && Dialogue->HasActiveDialogue() && !Dialogue->IsHeld()
		&& !GetWorld()->IsPaused() && Dialogue->GetCurrentSpeaker() == Speaker;
	Speaking = FMath::FInterpTo(Speaking, bSpeaks ? 1.0f : 0.0f, DeltaTime, 9.0f);

	FAHFace Face = AHStoryPeople::GetWaiting(Time, Seed);
	Face.Blink = FMath::Max(Face.Blink, Mood.Blink);
	Face.Wide += Mood.Wide;
	Face.BrowsDown += Mood.BrowsDown;
	Face.BrowsWorry += Mood.BrowsWorry;
	Face.JawOpen += Mood.JawOpen;
	Face.Smile += Mood.Smile;
	Face.Frown += Mood.Frown;
	Face.Press += Mood.Press;
	Face.Round += Mood.Round;
	Face.LookSide += Mood.LookSide;
	Face.LookUp += Mood.LookUp;
	if (Speaking > 0.01f)
	{
		AHStoryPeople::Speak(Face, Time, Speaking);
	}
	AHStoryPeople::Show(*Body, Face);
}
