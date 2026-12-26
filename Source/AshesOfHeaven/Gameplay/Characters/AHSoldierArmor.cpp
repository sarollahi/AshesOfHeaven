#include "Gameplay/Characters/AHSoldierArmor.h"

#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"

namespace
{
	struct FArmorPiece
	{
		const TCHAR* Name;
		const TCHAR* Bone;
		/** Small pieces stop drawing where they are only a few pixels tall. */
		float DrawDistance;
	};

	const FArmorPiece ArmorPieces[] = {
		{ TEXT("Helmet"), TEXT("head"), 0.0f },
		{ TEXT("Chest"), TEXT("spine_05"), 0.0f },
		{ TEXT("Back"), TEXT("spine_05"), 0.0f },
		{ TEXT("Pack"), TEXT("spine_05"), 0.0f },
		{ TEXT("Abdomen"), TEXT("spine_02"), 7000.0f },
		{ TEXT("Belt"), TEXT("pelvis"), 7000.0f },
		{ TEXT("ShoulderL"), TEXT("upperarm_l"), 0.0f },
		{ TEXT("ShoulderR"), TEXT("upperarm_r"), 0.0f },
		{ TEXT("ForearmL"), TEXT("lowerarm_l"), 7000.0f },
		{ TEXT("ForearmR"), TEXT("lowerarm_r"), 7000.0f },
		{ TEXT("ThighL"), TEXT("thigh_l"), 0.0f },
		{ TEXT("ThighR"), TEXT("thigh_r"), 0.0f },
		{ TEXT("ShinL"), TEXT("calf_l"), 0.0f },
		{ TEXT("ShinR"), TEXT("calf_r"), 0.0f },
		{ TEXT("BootL"), TEXT("foot_l"), 5000.0f },
		{ TEXT("BootR"), TEXT("foot_r"), 5000.0f },
	};

	const FName ArmorComponentTag(TEXT("SoldierArmor"));
	/** The one plain surface that is compiled for skinned bodies as well as for props. */
	const TCHAR* const ArmorMaterialPath = TEXT("/Game/Ashes/Materials/M_HumanMetal.M_HumanMetal");

	FString GetArmorPiecePackage(const FArmorPiece& Piece)
	{
		return FString::Printf(TEXT("/Game/Ashes/Characters/Soldier/SM_Soldier_%s"), Piece.Name);
	}

	/** The surface stains are placed in the world, so on something that moves they are turned off. */
	UMaterialInstanceDynamic* MakeArmorFinish(UObject* Owner, UMaterialInterface* Master, const FLinearColor& Tint, float Roughness, float Metallic)
	{
		UMaterialInstanceDynamic* Finish = UMaterialInstanceDynamic::Create(Master, Owner);
		if (Finish)
		{
			Finish->SetVectorParameterValue(TEXT("BaseTint"), Tint);
			Finish->SetScalarParameterValue(TEXT("Roughness"), Roughness);
			Finish->SetScalarParameterValue(TEXT("Metallic"), Metallic);
			Finish->SetScalarParameterValue(TEXT("GrimeAmount"), 0.0f);
			Finish->SetScalarParameterValue(TEXT("WearAmount"), 0.0f);
		}
		return Finish;
	}
}

TArray<FSoftObjectPath> AHSoldierArmor::GetAssetPaths()
{
	TArray<FSoftObjectPath> Paths;
	for (const FArmorPiece& Piece : ArmorPieces)
	{
		const FString Package = GetArmorPiecePackage(Piece);
		if (FPackageName::DoesPackageExist(Package))
		{
			Paths.Add(FSoftObjectPath(FString::Printf(TEXT("%s.SM_Soldier_%s"), *Package, Piece.Name)));
		}
	}
	if (!Paths.IsEmpty())
	{
		Paths.Add(FSoftObjectPath(ArmorMaterialPath));
	}
	return Paths;
}

int32 AHSoldierArmor::Wear(USkeletalMeshComponent& Body, const FAHSoldierArmorLook& Look)
{
	AActor* Owner = Body.GetOwner();
	if (!Owner || !Body.GetSkeletalMeshAsset())
	{
		return 0;
	}
	if (const int32 Worn = Owner->GetComponentsByTag(UStaticMeshComponent::StaticClass(), ArmorComponentTag).Num())
	{
		return Worn;
	}
	UMaterialInterface* Master = Cast<UMaterialInterface>(FSoftObjectPath(ArmorMaterialPath).TryLoad());
	if (!Master)
	{
		return 0;
	}

	// In the order of the material slots Scripts/art/ModelSoldierArmor.py gives every piece.
	UMaterialInterface* const Finishes[] = {
		MakeArmorFinish(Owner, Master, Look.Plate, 0.50f, 0.25f),
		MakeArmorFinish(Owner, Master, Look.Trim, 0.45f, 0.50f),
		MakeArmorFinish(Owner, Master, Look.Visor, 0.12f, 0.95f),
		MakeArmorFinish(Owner, Master, Look.Cloth, 0.90f, 0.0f),
	};
	UMaterialInterface* const Suit = MakeArmorFinish(Owner, Master, Look.Suit, 0.80f, 0.0f);

	int32 Worn = 0;
	for (const FArmorPiece& Piece : ArmorPieces)
	{
		if ((!Look.bFieldPack && FCString::Strcmp(Piece.Name, TEXT("Pack")) == 0)
			|| (!Look.bHelmet && FCString::Strcmp(Piece.Name, TEXT("Helmet")) == 0))
		{
			continue;
		}
		const FString Package = GetArmorPiecePackage(Piece);
		if (Body.GetBoneIndex(Piece.Bone) == INDEX_NONE || !FPackageName::DoesPackageExist(Package))
		{
			continue;
		}
		UStaticMesh* Mesh = Cast<UStaticMesh>(FSoftObjectPath(FString::Printf(TEXT("%s.SM_Soldier_%s"), *Package, Piece.Name)).TryLoad());
		if (!Mesh)
		{
			continue;
		}

		UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(Owner);
		Component->ComponentTags.Add(ArmorComponentTag);
		Component->SetupAttachment(&Body, Piece.Bone);
		Component->SetStaticMesh(Mesh);
		for (int32 Slot = 0; Slot < FMath::Min<int32>(Component->GetNumMaterials(), UE_ARRAY_COUNT(Finishes)); ++Slot)
		{
			Component->SetMaterial(Slot, Finishes[Slot]);
		}
		// Shots, sight checks and loot all use the body underneath.
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetGenerateOverlapEvents(false);
		Component->SetCanEverAffectNavigation(false);
		Component->bReceivesDecals = false;
		Component->LightingChannels = Body.LightingChannels;
		Component->SetOwnerNoSee(Body.bOwnerNoSee);
		Component->bCastHiddenShadow = Body.bCastHiddenShadow;
		Component->SetCullDistance(Piece.DrawDistance);
		Component->RegisterComponent();
		Owner->AddInstanceComponent(Component);
		++Worn;
	}
	if (Worn > 0 && Suit && !Look.bOwnBody)
	{
		for (int32 Slot = 0; Slot < Body.GetNumMaterials(); ++Slot)
		{
			Body.SetMaterial(Slot, Suit);
		}
	}
	return Worn;
}
