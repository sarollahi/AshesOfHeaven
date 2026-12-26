#include "Gameplay/Level/AHSceneryStains.h"

#include "Components/DecalComponent.h"
#include "Engine/DecalActor.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"

namespace AHSceneryStains
{
	namespace
	{
		const TCHAR* const SoftStainPackage = TEXT("/Game/Ashes/Materials/M_AHSoftStain");
		const TCHAR* const ScorchName = TEXT("MI_Erebus_Decal_Scorch");
		const TCHAR* const GrimeName = TEXT("MI_Erebus_Decal_Grime");

		UMaterialInterface* LoadSoftStain()
		{
			return FPackageName::DoesPackageExist(SoftStainPackage)
				? LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("%s.M_AHSoftStain"), SoftStainPackage))
				: nullptr;
		}
	}

	bool IsHardEdged(const UDecalComponent* Decal)
	{
		const UMaterialInterface* Material = Decal ? Decal->GetDecalMaterial() : nullptr;
		return Material && Decal->IsVisible() && (Material->GetName() == ScorchName || Material->GetName() == GrimeName);
	}

	FResult Apply(UWorld* World)
	{
		FResult Result;
		if (!World)
		{
			return Result;
		}
		UMaterialInterface* SoftStain = LoadSoftStain();
		for (TActorIterator<ADecalActor> It(World); It; ++It)
		{
			UDecalComponent* Decal = It->GetDecal();
			if (!IsHardEdged(Decal))
			{
				continue;
			}
			if (!SoftStain)
			{
				Decal->SetVisibility(false);
				++Result.Hidden;
				continue;
			}
			const bool bScorch = Decal->GetDecalMaterial()->GetName() == ScorchName;
			UMaterialInstanceDynamic* Stain = UMaterialInstanceDynamic::Create(SoftStain, Decal);
			Stain->SetVectorParameterValue(TEXT("BaseTint"), bScorch ? FLinearColor(0.012f, 0.011f, 0.010f) : FLinearColor(0.045f, 0.041f, 0.036f));
			Stain->SetScalarParameterValue(TEXT("DecalOpacity"), bScorch ? 0.85f : 0.5f);
			Stain->SetScalarParameterValue(TEXT("Roughness"), bScorch ? 0.95f : 0.6f);
			Stain->SetScalarParameterValue(TEXT("Seed"), 0.37f * (Result.Softened % 27));
			Decal->SetDecalMaterial(Stain);
			++Result.Softened;
		}
		return Result;
	}
}
