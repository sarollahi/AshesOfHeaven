#include "CoreMinimal.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/DamageEvents.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Gameplay/Characters/AHVeilPilgrimCharacter.h"
#include "Gameplay/Enemies/AHEnemyDefinition.h"
#include "Gameplay/Combat/AHCorpseManagerSubsystem.h"
#include "Animation/AnimSequenceBase.h"
#include "Engine/HitResult.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/SkeletalBodySetup.h"

namespace AHEnemyDeathTest
{
	/** Highest, lowest and middle of the parts of a body that would touch the ground. */
	struct FBodyExtent
	{
		double Highest = -BIG_NUMBER;
		double Lowest = BIG_NUMBER;
		FVector Middle = FVector::ZeroVector;
		bool bFinite = true;
	};

	FBodyExtent Measure(const USkeletalMeshComponent& Body)
	{
		FBodyExtent Extent;
		int32 Count = 0;
		if (const UPhysicsAsset* Physics = Body.GetPhysicsAsset())
		{
			for (const USkeletalBodySetup* Setup : Physics->SkeletalBodySetups)
			{
				if (!Setup || Body.GetBoneIndex(Setup->BoneName) == INDEX_NONE) continue;
				const FVector Bone = Body.GetBoneLocation(Setup->BoneName);
				Extent.bFinite &= !Bone.ContainsNaN();
				Extent.Highest = FMath::Max(Extent.Highest, Bone.Z);
				Extent.Lowest = FMath::Min(Extent.Lowest, Bone.Z);
				Extent.Middle += Bone;
				++Count;
			}
		}
		Extent.Middle /= FMath::Max(1, Count);
		return Extent;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAHEnemyDeathPhysicsTest, "AshesOfHeaven.Combat.EnemyDeathStaysGrounded",
 EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)
bool FAHEnemyDeathPhysicsTest::RunTest(const FString& Parameters)
{
 const auto Init = UWorld::InitializationValues().InitializeScenes(true).AllowAudioPlayback(false)
  .CreatePhysicsScene(true).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(true);
 UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("DeathPhysicsTest"), nullptr, true, ERHIFeatureLevel::Num, &Init, false);
 GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
 World->InitializeActorsForPlay(FURL());
 World->SetBegunPlay(true);
 World->BeginPlay();
 AActor* Floor = World->SpawnActor<AActor>();
 UBoxComponent* Box = NewObject<UBoxComponent>(Floor);
 Floor->SetRootComponent(Box);
 Box->SetBoxExtent(FVector(10000, 10000, 50));
 Box->SetCollisionProfileName(TEXT("BlockAll"));
 Box->RegisterComponentWithWorld(World);
 Floor->SetActorLocation(FVector(0,0,-50));
 int32 Index = 0;
 for (const TCHAR* Name : {TEXT("Pilgrim"), TEXT("Hound"), TEXT("Spider"), TEXT("Teuthisan")})
 {
  const FString Path = FString::Printf(TEXT("/Game/Ashes/Data/Enemies/DA_Enemy_%s.DA_Enemy_%s"), Name, Name);
  UAHEnemyDefinition* Def = LoadObject<UAHEnemyDefinition>(nullptr, *Path);
  if (!TestNotNull(Path, Def)) continue;
  if (!Def->IsBodyInstalled())
  {
   // Licensed bodies are not in the repository; AHEnemyAssetTests says which may be missing.
   AddInfo(FString::Printf(TEXT("%s has no body in this checkout"), Name));
   continue;
  }
  Def->Visuals.SkeletalMesh.LoadSynchronous();
  auto& Clips = Def->Visuals.Locomotion;
  Clips.Idle.LoadSynchronous(); Clips.Walk.LoadSynchronous(); Clips.Run.LoadSynchronous();
  Clips.Attack.LoadSynchronous(); Clips.Death.LoadSynchronous();
  FActorSpawnParameters Spawn;
  Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
  auto* Enemy = World->SpawnActor<AAHVeilPilgrimCharacter>(FVector(Index++ * 1500, 0, Def->CombatDefaults.CapsuleHalfHeight), FRotator::ZeroRotator, Spawn);
  Enemy->ApplyEnemyDefinition(Def);
  Enemy->bPersistentCorpse = true;
  auto* Body = Enemy->GetMesh();
  Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
  if (const int32 Drool = Body->GetMaterialIndex(TEXT("Hound_02")); Drool != INDEX_NONE)
  {
   TestFalse(TEXT("the hound's drool is hidden, not drawn as solid skin"), Body->IsMaterialSectionShown(Drool, 0));
   TestTrue(TEXT("the hound's hide still shows"), Body->IsMaterialSectionShown(0, 0));
  }
  for (int32 Frame = 0; Frame < 15; ++Frame) World->Tick(LEVELTICK_All, 1.f/60.f);
  const float InitialZ = Body->GetComponentLocation().Z;
  const AHEnemyDeathTest::FBodyExtent Standing = AHEnemyDeathTest::Measure(*Body);
  // One shot through the middle, travelling along +X, the way the player would land it.
  FHitResult Hit;
  Hit.ImpactPoint = Standing.Middle;
  Hit.Location = Standing.Middle;
  Hit.ImpactNormal = FVector::BackwardVector;
  Enemy->TakeDamage(1000000.f, FPointDamageEvent(1000000.f, Hit, FVector::ForwardVector, nullptr), nullptr, nullptr);
  float MaxRise = 0;
  bool bFinite = true;
  auto* Manager = World->GetSubsystem<UAHCorpseManagerSubsystem>();
  for (int32 Frame = 0; Frame < FMath::CeilToInt((Clips.Death.Get()->GetPlayLength() + 4.f) * 60.f); ++Frame)
  {
   ++GFrameCounter;
   World->Tick(LEVELTICK_All, 1.f/60.f);
   Manager->Tick(1.f/60.f);
   bFinite &= !Body->GetComponentLocation().ContainsNaN();
   MaxRise = FMath::Max(MaxRise, float(Body->GetComponentLocation().Z - InitialZ));
  }
  const AHEnemyDeathTest::FBodyExtent Fallen = AHEnemyDeathTest::Measure(*Body);
  AddInfo(FString::Printf(TEXT("%s stood %.0f..%.0f cm, lies %.0f..%.0f cm, moved %.0f cm with the shot"), Name,
   Standing.Lowest, Standing.Highest, Fallen.Lowest, Fallen.Highest, Fallen.Middle.X - Standing.Middle.X));
  TestTrue(FString::Printf(TEXT("%s fall has no broken joints"), Name), Fallen.bFinite);
  TestTrue(FString::Printf(TEXT("%s ends up lying down"), Name), Fallen.Highest < Standing.Highest * 0.6);
  TestTrue(FString::Printf(TEXT("%s rests on the floor, not in it"), Name), Fallen.Lowest > -8.0);
  TestTrue(FString::Printf(TEXT("%s falls the way the shot pushed"), Name), Fallen.Middle.X > Standing.Middle.X + 3.0);
  AddInfo(FString::Printf(TEXT("%s maximum corpse rise: %.1f cm, simulating=%d, final Z=%.1f"), Name, MaxRise, Body->IsSimulatingPhysics(), Body->GetComponentLocation().Z));
  TestTrue(FString::Printf(TEXT("%s corpse does not launch upward"), Name), bFinite && MaxRise < 100.f);
  TestFalse(TEXT("authored death stays out of ragdoll simulation"), Body->IsSimulatingPhysics());
  TestFalse(TEXT("death animation completes before cleanup"), Enemy->IsPlayingDeathAnimation());
  Enemy->Destroy();
 }
 GEngine->DestroyWorldContext(World);
 World->DestroyWorld(false);
 return true;
}
#endif
