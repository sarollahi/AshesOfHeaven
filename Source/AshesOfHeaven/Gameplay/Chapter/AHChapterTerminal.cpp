#include "Gameplay/Chapter/AHChapterTerminal.h"
#include "AshesOfHeaven.h"
#include "Gameplay/WorldState/AHPersistentIdComponent.h"
#include "Gameplay/WorldState/AHWorldStateSubsystem.h"
#include "Components/BoxComponent.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Blueprint/UserWidget.h"
#include "Components/TextBlock.h"
#include "Engine/StaticMesh.h"
#include "Misc/PackageName.h"
#include "UObject/SoftObjectPath.h"

namespace
{
	// As in Scripts/art/ModelTerminal.py: the middle of the glass above the floor, and how far it leans back.
	const FVector TerminalScreen(-6.0, 0.0, 113.0);
	constexpr double TerminalScreenLean = 48.0;
	/** The middle of the block, which is where the actor is, above the floor. */
	constexpr double TerminalMiddle = 88.0;
	const FVector2D TerminalScreenPixels(504.0, 288.0);
	constexpr double TerminalScreenWidth = 84.0;
}

AAHChapterTerminal::AAHChapterTerminal()
{
	PrimaryActorTick.bCanEverTick = false;
	TerminalMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TerminalMesh"));
	RootComponent = TerminalMesh;
	TerminalMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	TerminalMesh->SetCollisionResponseToAllChannels(ECR_Block);
	TerminalWidget = CreateDefaultSubobject<UWidgetComponent>(TEXT("TerminalWidget"));
	TerminalWidget->SetupAttachment(TerminalMesh);
	TerminalWidget->SetWidgetSpace(EWidgetSpace::World);
	TerminalWidget->SetDrawSize(TerminalScreenPixels);
	TerminalWidget->SetBlendMode(EWidgetBlendMode::Transparent);
	// The words are the light of a screen, not ink on it.
	TerminalWidget->SetTintColorAndOpacity(FLinearColor(4.0f, 4.0f, 4.0f, 1.0f));
	TerminalWidget->SetUsingAbsoluteScale(true);
	TerminalWidget->SetRelativeScale3D(FVector(TerminalScreenWidth / TerminalScreenPixels.X));
	TerminalWidget->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	TerminalModel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TerminalModel"));
	TerminalModel->SetupAttachment(TerminalMesh);
	TerminalModel->SetUsingAbsoluteScale(true);
	TerminalModel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TerminalModel->SetCanEverAffectNavigation(false);
	if (FPackageName::DoesPackageExist(TEXT("/Game/Ashes/Environment/Terminal/SM_Failsafe_Terminal")))
	{
		TerminalModel->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Ashes/Environment/Terminal/SM_Failsafe_Terminal.SM_Failsafe_Terminal")));
	}
	ModelBlock = CreateDefaultSubobject<UBoxComponent>(TEXT("ModelBlock"));
	ModelBlock->SetupAttachment(TerminalModel);
	ModelBlock->SetRelativeLocation(FVector(8.0f, 0.0f, 72.0f));
	ModelBlock->SetBoxExtent(FVector(40.0f, 78.0f, 60.0f));
	ModelBlock->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ModelBlock->SetCollisionResponseToAllChannels(ECR_Block);
	ModelBlock->SetCanEverAffectNavigation(false);
	ScreenLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("ScreenLight"));
	ScreenLight->SetupAttachment(TerminalMesh);
	ScreenLight->SetIntensityUnits(ELightUnits::Candelas);
	ScreenLight->SetIntensity(5.0f);
	ScreenLight->SetAttenuationRadius(320.0f);
	ScreenLight->SetSourceRadius(16.0f);
	ScreenLight->SetLightColor(FLinearColor(0.35f, 0.88f, 1.0f));
	ScreenLight->SetCastShadows(false);
	PersistentIdComponent = CreateDefaultSubobject<UAHPersistentIdComponent>(TEXT("PersistentId"));
}

void AAHChapterTerminal::BeginPlay()
{
	Super::BeginPlay();
	PlaceScreen();
	if (TerminalWidget)
	{
		if (UClass* WidgetClass = FSoftClassPath(TEXT("/Game/Ashes/UI/Terminal/WBP_TerminalWorld.WBP_TerminalWorld_C")).TryLoadClass<UUserWidget>())
		{
			TerminalWidget->SetWidgetClass(WidgetClass);
			// CasualtyText held the 11,407,231 figure the level is about and nothing ever read it,
			// so the screen showed the widget's authored placeholder instead.
			TerminalWidget->InitWidget();
			// The authored places are those of a one-line sign; the count takes the upper part of the screen.
			const auto Put = [this](const TCHAR* Name, const FVector2D& Place, const FVector2D& Size)
			{
				UUserWidget* Screen = TerminalWidget->GetUserWidgetObject();
				UWidget* Block = Screen ? Screen->GetWidgetFromName(FName(Name)) : nullptr;
				if (UCanvasPanelSlot* Spot = Block ? Cast<UCanvasPanelSlot>(Block->Slot) : nullptr)
				{
					Spot->SetPosition(Place);
					Spot->SetSize(Size);
				}
				if (UTextBlock* Words = Cast<UTextBlock>(Block))
				{
					Words->SetAutoWrapText(true);
				}
			};
			Put(TEXT("TerminalIntel"), FVector2D(34.0, 26.0), FVector2D(440.0, 170.0));
			Put(TEXT("TerminalStatus"), FVector2D(34.0, 222.0), FVector2D(440.0, 44.0));
			Put(TEXT("TerminalRule"), FVector2D(16.0, 26.0), FVector2D(4.0, 236.0));
			SetScreenText(FName(TEXT("TerminalIntel")), CasualtyText);
		}
	}
	if (UAHWorldStateSubsystem* WorldState = GetWorld()->GetSubsystem<UAHWorldStateSubsystem>())
	{
		WorldState->RegisterSavableActor(this);
	}
}

void AAHChapterTerminal::PlaceScreen()
{
	const bool bModelled = TerminalModel->GetStaticMesh() != nullptr;
	// The block still stops bodies and answers to the player's hand.
	TerminalMesh->SetVisibility(!bModelled);
	ModelBlock->SetCollisionEnabled(bModelled ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	const FVector Floor = GetActorLocation() - FVector(0.0, 0.0, TerminalMiddle);
	const FRotator Facing = GetActorRotation();
	TerminalModel->SetWorldLocationAndRotation(Floor, Facing);
	// It is used from the side of -X. Without the model the words are on the front of the block.
	const FRotator Lean = bModelled ? FRotator(TerminalScreenLean, 180.0, 0.0) : FRotator(0.0, 180.0, 0.0);
	const FVector Glass = bModelled ? TerminalScreen + Lean.Vector() * 3.0 : FVector(-37.0, 0.0, 120.0);
	TerminalWidget->SetWorldLocationAndRotation(Floor + Facing.RotateVector(Glass), Facing.Quaternion() * Lean.Quaternion());
	ScreenLight->SetWorldLocation(Floor + Facing.RotateVector(Glass + Lean.Vector() * 28.0));
}

bool AAHChapterTerminal::SetScreenText(FName WidgetName, const FText& Value)
{
	UUserWidget* Screen = TerminalWidget ? TerminalWidget->GetUserWidgetObject() : nullptr;
	UTextBlock* Block = Screen ? Cast<UTextBlock>(Screen->GetWidgetFromName(WidgetName)) : nullptr;
	if (!Block)
	{
		UE_LOG(LogAshesOfHeaven, Warning, TEXT("[Phase3.2][Terminal] missing screen text block=%s"), *WidgetName.ToString());
		return false;
	}
	Block->SetText(Value);
	return true;
}

void AAHChapterTerminal::Interact_Implementation(AActor* Interactor)
{
	if (bConfirmed)
	{
		return;
	}
	if (!bInspected)
	{
		bInspected = true;
		MarkWorldStateDirty();
		return;
	}

	bConfirmed = true;
	SetScreenText(FName(TEXT("TerminalStatus")), ConfirmationText);
	MarkWorldStateDirty();
	OnConfirmed.Broadcast();
}

FText AAHChapterTerminal::GetInteractionPrompt_Implementation() const
{
	if (bConfirmed)
	{
		return FText::GetEmpty();
	}
	return bInspected
		? NSLOCTEXT("AshesOfHeaven", "ConfirmFailsafePrompt", "E — CONFIRM FAILSAFE")
		: NSLOCTEXT("AshesOfHeaven", "InspectTerminalPrompt", "E — INSPECT TERMINAL");
}

float AAHChapterTerminal::GetInteractionPriority_Implementation() const
{
	return bConfirmed ? 0.0f : 0.60f;
}

float AAHChapterTerminal::GetObjectiveInteractionPriority_Implementation() const
{
	return bConfirmed ? 0.0f : 1.0f;
}

void AAHChapterTerminal::SetPersistentId(const FGuid& PersistentId)
{
	PersistentIdComponent->SetPersistentId(PersistentId);
}

FGuid AAHChapterTerminal::GetPersistentId_Implementation() const
{
	return PersistentIdComponent ? PersistentIdComponent->GetPersistentId() : FGuid();
}

bool AAHChapterTerminal::CaptureWorldState_Implementation(TArray<uint8>& OutPayload) const
{
	const uint8 Flags = (bInspected ? 1u : 0u) | (bConfirmed ? 2u : 0u);
	OutPayload = { Flags };
	return true;
}

bool AAHChapterTerminal::RestoreWorldState_Implementation(const TArray<uint8>& Payload, int32 SavedStateVersion)
{
	if (Payload.Num() != 1 || SavedStateVersion < 0 || SavedStateVersion > GetWorldStateVersion_Implementation())
	{
		return false;
	}
	if (SavedStateVersion == 0)
	{
		// Version 0 stored only the confirmed bit. Confirmed implies the inspection step.
		bConfirmed = Payload[0] != 0;
		bInspected = bConfirmed;
	}
	else
	{
		bInspected = (Payload[0] & 1u) != 0;
		bConfirmed = (Payload[0] & 2u) != 0;
	}
	return true;
}

void AAHChapterTerminal::OnWorldStateRestored_Implementation()
{
	SetScreenText(FName(TEXT("TerminalIntel")), CasualtyText);
	SetScreenText(FName(TEXT("TerminalStatus")), bConfirmed ? ConfirmationText
		: NSLOCTEXT("AshesOfHeaven", "TerminalAwaitingAuthorization", "AWAITING AUTHORIZATION"));
}

void AAHChapterTerminal::MarkWorldStateDirty()
{
	if (UAHWorldStateSubsystem* WorldState = GetWorld()->GetSubsystem<UAHWorldStateSubsystem>())
	{
		WorldState->MarkActorDirty(this);
	}
}
