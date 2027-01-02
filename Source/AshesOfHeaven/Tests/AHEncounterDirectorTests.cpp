#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Gameplay/Characters/AHVeilPilgrimCharacter.h"
#include "Gameplay/Encounters/AHEncounterDirectorSubsystem.h"
#include "Gameplay/Enemies/AHEncounterDefinition.h"
#include "Gameplay/Enemies/AHEnemyDefinition.h"
#include "Platform/AHPlatformSaveSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "EnvironmentQuery/EnvQuery.h"
#include "EnvironmentQuery/EnvQueryOption.h"
#include "EnvironmentQuery/Generators/EnvQueryGenerator_ProjectedPoints.h"
#include "EnvironmentQuery/Tests/EnvQueryTest_Overlap.h"
#include "EnvironmentQuery/Tests/EnvQueryTest_Pathfinding.h"
#include "Navigation/NavFilter_AIControllerDefault.h"

namespace
{
	FPrimaryAssetId ArchetypeId(const TCHAR* Name)
	{
		return AHEnemyAssets::EnemyId(FName(Name));
	}

	UAHEnemyDefinition* MakeArchetype(const TCHAR* Name, float Cost)
	{
		UAHEnemyDefinition* Archetype = NewObject<UAHEnemyDefinition>();
		Archetype->EnemyId = FName(Name);
		Archetype->CombatClass = AAHVeilPilgrimCharacter::StaticClass();
		Archetype->Difficulty.ThreatCost = Cost;
		return Archetype;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAHEncounterDeterministicSelectionTest, "AshesOfHeaven.EncounterDirector.DeterministicSelection", EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)
bool FAHEncounterDeterministicSelectionTest::RunTest(const FString& Parameters)
{
	const FPrimaryAssetId PilgrimId = ArchetypeId(TEXT("Pilgrim"));
	const FPrimaryAssetId SpiderId = ArchetypeId(TEXT("Spider"));
	TArray<FAHEncounterEnemyPoolEntry> Pool;
	Pool.Add({PilgrimId, 1.0f, 1.0f, 0, 0, 1.0f, 1.0f});
	Pool.Add({SpiderId, 3.0f, 1.0f, 0, 0, 1.0f, 1.0f});
	TMap<FPrimaryAssetId, TObjectPtr<UAHEnemyDefinition>> Archetypes;
	Archetypes.Add(PilgrimId, MakeArchetype(TEXT("Pilgrim"), 1.0f));
	Archetypes.Add(SpiderId, MakeArchetype(TEXT("Spider"), 1.0f));
	TMap<FPrimaryAssetId, int32> Counts;
	FRandomStream First(81421);
	FRandomStream Second(81421);
	for (int32 Draw = 0; Draw < 32; ++Draw)
	{
		const int32 A = UAHEncounterDirectorSubsystem::SelectWeightedPoolEntry(Pool, Archetypes, Counts, 0, EAHEncounterDifficulty::Soldier, 20.0f, 0.0f, 20.0f, First);
		const int32 B = UAHEncounterDirectorSubsystem::SelectWeightedPoolEntry(Pool, Archetypes, Counts, 0, EAHEncounterDifficulty::Soldier, 20.0f, 0.0f, 20.0f, Second);
		TestEqual(TEXT("same seed produces the same composition draw"), A, B);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAHEncounterCreditCalculationTest, "AshesOfHeaven.EncounterDirector.SpawnCreditCalculation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)
bool FAHEncounterCreditCalculationTest::RunTest(const FString& Parameters)
{
	UAHEnemyDefinition* Archetype = MakeArchetype(TEXT("Pilgrim"), 2.0f);
	FAHEncounterEnemyPoolEntry Entry;
	Entry.SpawnCostOverride = -1.0f;
	TestEqual(TEXT("archetype cost is used by default"), UAHEncounterDirectorSubsystem::CalculateSpawnCost(Entry, Archetype), 2.0f);
	Entry.SpawnCostOverride = 1.25f;
	TestEqual(TEXT("encounter cost override wins"), UAHEncounterDirectorSubsystem::CalculateSpawnCost(Entry, Archetype), 1.25f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAHEncounterWeightingTest, "AshesOfHeaven.EncounterDirector.Weighting", EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)
bool FAHEncounterWeightingTest::RunTest(const FString& Parameters)
{
	const FPrimaryAssetId PilgrimId = ArchetypeId(TEXT("Pilgrim"));
	const FPrimaryAssetId SpiderId = ArchetypeId(TEXT("Spider"));
	TArray<FAHEncounterEnemyPoolEntry> Pool;
	Pool.Add({PilgrimId, 1.0f, 1.0f, 0, 0, 1.0f, 1.0f});
	Pool.Add({SpiderId, 9.0f, 1.0f, 0, 0, 1.1f, 1.25f});
	TMap<FPrimaryAssetId, TObjectPtr<UAHEnemyDefinition>> Archetypes;
	Archetypes.Add(PilgrimId, MakeArchetype(TEXT("Pilgrim"), 1.0f));
	Archetypes.Add(SpiderId, MakeArchetype(TEXT("Spider"), 1.0f));
	TMap<FPrimaryAssetId, int32> Counts;
	FRandomStream Stream(77);
	int32 SpiderDraws = 0;
	for (int32 Draw = 0; Draw < 200; ++Draw)
	{
		SpiderDraws += UAHEncounterDirectorSubsystem::SelectWeightedPoolEntry(Pool, Archetypes, Counts, 0, EAHEncounterDifficulty::Soldier, 10.0f, 0.0f, 10.0f, Stream) == 1 ? 1 : 0;
	}
	TestTrue(TEXT("higher authored weight dominates deterministic samples"), SpiderDraws > 150);
	TestTrue(TEXT("Veteran Spider modifier increases effective weight"), UAHEncounterDirectorSubsystem::CalculateEffectiveWeight(Pool[1], EAHEncounterDifficulty::Veteran) > Pool[1].Weight);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAHEncounterBudgetGateTest, "AshesOfHeaven.EncounterDirector.NoOverBudgetSpawn", EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)
bool FAHEncounterBudgetGateTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("affordable spawn is admitted"), UAHEncounterDirectorSubsystem::CanSpend(4.0f, 12.0f, 16.0f, 4.0f));
	TestFalse(TEXT("insufficient credits reject spawn"), UAHEncounterDirectorSubsystem::CanSpend(3.9f, 8.0f, 16.0f, 4.0f));
	TestFalse(TEXT("lifetime budget rejects spawn"), UAHEncounterDirectorSubsystem::CanSpend(10.0f, 13.0f, 16.0f, 4.0f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAHEncounterActiveCapTest, "AshesOfHeaven.EncounterDirector.MaximumActiveEnemies", EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)
bool FAHEncounterActiveCapTest::RunTest(const FString& Parameters)
{
	UAHEncounterDefinition* Definition = NewObject<UAHEncounterDefinition>();
	Definition->MaximumActiveEnemies = 8;
	Definition->MobileMaximumActiveEnemies = 5;
	FAHEncounterDifficultyModifier Modifier;
	Modifier.MaximumActiveEnemyDelta = 2;
	TestEqual(TEXT("desktop encounter cap includes difficulty pressure"), UAHEncounterDirectorSubsystem::CalculateActiveEnemyCap(*Definition, Modifier, 24, false), 10);
	TestEqual(TEXT("global platform cap remains authoritative"), UAHEncounterDirectorSubsystem::CalculateActiveEnemyCap(*Definition, Modifier, 6, false), 6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAHEncounterPhaseTransitionTest, "AshesOfHeaven.EncounterDirector.PhaseTransition", EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)
bool FAHEncounterPhaseTransitionTest::RunTest(const FString& Parameters)
{
	TestFalse(TEXT("three of five does not arm half-force reinforcement"), UAHEncounterDirectorSubsystem::ShouldTriggerForceRemaining(3, 5, 0.5f));
	TestTrue(TEXT("two of five arms half-force reinforcement"), UAHEncounterDirectorSubsystem::ShouldTriggerForceRemaining(2, 5, 0.5f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAHEncounterCheckpointRestoreTest, "AshesOfHeaven.EncounterDirector.CheckpointRestoration", EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)
bool FAHEncounterCheckpointRestoreTest::RunTest(const FString& Parameters)
{
	UAHSaveGame* Save = NewObject<UAHSaveGame>();
	Save->CombatState.bValid = true;
	FAHEncounterCheckpointState& Encounter = Save->CombatState.EncounterState;
	Encounter.bValid = true;
	Encounter.EncounterId = FName(TEXT("Erebus_DefensiveLine"));
	Encounter.PhaseIndex = 1;
	Encounter.DeterministicSeed = 71337;
	Encounter.RandomDrawCountAtPhaseStart = 9;
	Encounter.TotalSpentBeforePhase = 8.0f;
	Encounter.ScriptedTriggers.Add(FName(TEXT("WestLaneOpened")));
	TArray<uint8> Bytes;
	TestTrue(TEXT("encounter checkpoint serializes"), UGameplayStatics::SaveGameToMemory(Save, Bytes));
	const UAHSaveGame* Loaded = Cast<UAHSaveGame>(UGameplayStatics::LoadGameFromMemory(Bytes));
	TestNotNull(TEXT("encounter checkpoint deserializes"), Loaded);
	if (Loaded)
	{
		TestEqual(TEXT("phase survives restore"), Loaded->CombatState.EncounterState.PhaseIndex, 1);
		TestEqual(TEXT("seed survives restore"), Loaded->CombatState.EncounterState.DeterministicSeed, 71337);
		TestEqual(TEXT("spent budget survives restore"), Loaded->CombatState.EncounterState.TotalSpentBeforePhase, 8.0f);
		TestTrue(TEXT("scripted trigger state survives restore"), Loaded->CombatState.EncounterState.ScriptedTriggers.Contains(FName(TEXT("WestLaneOpened"))));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAHEncounterInvalidEQSTest, "AshesOfHeaven.EncounterDirector.InvalidEQSResult", EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)
bool FAHEncounterInvalidEQSTest::RunTest(const FString& Parameters)
{
	TestFalse(TEXT("failed EQS is rejected"), UAHEncounterDirectorSubsystem::IsQueryResultUsable(false, 4));
	TestFalse(TEXT("empty EQS is rejected"), UAHEncounterDirectorSubsystem::IsQueryResultUsable(true, 0));
	TestTrue(TEXT("successful non-empty EQS is usable"), UAHEncounterDirectorSubsystem::IsQueryResultUsable(true, 1));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAHEncounterUnavailableAssetTest, "AshesOfHeaven.EncounterDirector.UnavailableAsset", EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)
bool FAHEncounterUnavailableAssetTest::RunTest(const FString& Parameters)
{
	TestFalse(TEXT("missing archetype is unavailable"), UAHEncounterDirectorSubsystem::IsArchetypeAvailable(nullptr));
	UAHEnemyDefinition* MissingClass = NewObject<UAHEnemyDefinition>();
	TestFalse(TEXT("archetype without combatant class is unavailable"), UAHEncounterDirectorSubsystem::IsArchetypeAvailable(MissingClass));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAHEncounterDifficultyTest, "AshesOfHeaven.EncounterDirector.DifficultyModifier", EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)
bool FAHEncounterDifficultyTest::RunTest(const FString& Parameters)
{
	UAHEncounterDefinition* Definition = NewObject<UAHEncounterDefinition>();
	FAHEncounterDifficultyModifier Veteran;
	Veteran.Difficulty = EAHEncounterDifficulty::Veteran;
	Veteran.TacticalBudgetMultiplier = 1.15f;
	Veteran.ReinforcementDelayMultiplier = 0.9f;
	Veteran.AISophisticationMultiplier = 1.1f;
	Definition->DifficultyModifiers.Add(Veteran);
	const FAHEncounterDifficultyModifier& Resolved = Definition->GetDifficultyModifier(EAHEncounterDifficulty::Veteran);
	TestEqual(TEXT("Veteran adds fifteen percent tactical budget"), Resolved.TacticalBudgetMultiplier, 1.15f);
	TestTrue(TEXT("Veteran reinforces sooner"), Resolved.ReinforcementDelayMultiplier < 1.0f);
	TestTrue(TEXT("Veteran raises AI sophistication"), Resolved.AISophisticationMultiplier > 1.0f);
	TestEqual(TEXT("Damnation save value resolves without health scaling"), UAHEncounterDirectorSubsystem::DifficultyFromSaveValue(3), EAHEncounterDifficulty::Damnation);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAHEncounterPlatformCapTest, "AshesOfHeaven.EncounterDirector.PlatformAICap", EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)
bool FAHEncounterPlatformCapTest::RunTest(const FString& Parameters)
{
	UAHEncounterDefinition* Definition = NewObject<UAHEncounterDefinition>();
	Definition->MaximumActiveEnemies = 9;
	Definition->MobileMaximumActiveEnemies = 5;
	FAHEncounterDifficultyModifier Modifier;
	TestEqual(TEXT("desktop receives authored battlefield population"), UAHEncounterDirectorSubsystem::CalculateActiveEnemyCap(*Definition, Modifier, 24, false), 9);
	TestEqual(TEXT("mobile sequences the same encounter through five active AI"), UAHEncounterDirectorSubsystem::CalculateActiveEnemyCap(*Definition, Modifier, 16, true), 5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAHEncounterCompletionTest, "AshesOfHeaven.EncounterDirector.EncounterCompletion", EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)
bool FAHEncounterCompletionTest::RunTest(const FString& Parameters)
{
	UAHEncounterDefinition* Definition = NewObject<UAHEncounterDefinition>();
	Definition->CompletionRule = EAHEncounterCompletionRule::AllPhasesAndEnemiesDefeated;
	Definition->Phases.SetNum(2);
	TSet<FName> Scripts;
	TestFalse(TEXT("non-final phase cannot complete"), UAHEncounterDirectorSubsystem::ShouldCompleteEncounter(*Definition, 0, true, 0, false, Scripts));
	TestFalse(TEXT("living enemies block completion"), UAHEncounterDirectorSubsystem::ShouldCompleteEncounter(*Definition, 1, true, 1, false, Scripts));
	TestTrue(TEXT("final dispatched phase with no living enemies completes"), UAHEncounterDirectorSubsystem::ShouldCompleteEncounter(*Definition, 1, true, 0, false, Scripts));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAHEncounterStandingPlaceTest, "AshesOfHeaven.EncounterDirector.StandsOnTheSolidGround", EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)
bool FAHEncounterStandingPlaceTest::RunTest(const FString& Parameters)
{
	const UWorld::InitializationValues Initialization = UWorld::InitializationValues()
		.InitializeScenes(true)
		.AllowAudioPlayback(false)
		.RequiresHitProxies(false)
		.CreatePhysicsScene(true)
		.CreateNavigation(false)
		.CreateAISystem(false)
		.ShouldSimulatePhysics(false)
		.EnableTraceCollision(true)
		.SetTransactional(false)
		.CreateFXSystem(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, FName(TEXT("AHStandingPlaceTestWorld")), nullptr, true, ERHIFeatureLevel::Num, &Initialization, false);
	if (!TestNotNull(TEXT("A world to stand in"), World))
	{
		return false;
	}
	World->InitializeActorsForPlay(FURL());
	const auto AddBlock = [World](const FVector& Center, const FVector& Size)
	{
		AActor* Block = World->SpawnActor<AActor>();
		UBoxComponent* Box = NewObject<UBoxComponent>(Block);
		Block->SetRootComponent(Box);
		Box->SetBoxExtent(Size * 0.5f);
		Box->SetCollisionProfileName(TEXT("BlockAll"));
		Box->SetRelativeLocation(Center);
		Box->RegisterComponentWithWorld(World);
	};
	// The street of level 1: the floor navigation is built from, and the pavement 22 cm above it.
	AddBlock(FVector(0.0f, 0.0f, -100.0f), FVector(4000.0f, 4000.0f, 100.0f));
	AddBlock(FVector(0.0f, 0.0f, -38.0f), FVector(2000.0f, 2000.0f, 20.0f));
	AddBlock(FVector(600.0f, 0.0f, 100.0f), FVector(200.0f, 200.0f, 300.0f));
	constexpr float NavigationHeight = -40.0f;

	TestTrue(TEXT("A body placed at the height of the navigation point is in the pavement"),
		World->OverlapBlockingTestByChannel(FVector(0.0f, 0.0f, NavigationHeight + 96.0f), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(42.0f, 96.0f)));
	FVector Center;
	TestTrue(TEXT("There is a place to stand on the pavement"), UAHEncounterDirectorSubsystem::FindStandingPlace(*World, FVector(0.0f, 0.0f, NavigationHeight), nullptr, Center));
	TestTrue(*FString::Printf(TEXT("The body stands on top of the pavement (middle at %.1f)"), Center.Z), FMath::IsNearlyEqual(Center.Z, -28.0 + 96.0 + 2.0, 1.5));
	TestFalse(TEXT("It is not in the pavement"),
		World->OverlapBlockingTestByChannel(Center, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(42.0f, 96.0f)));
	TestTrue(TEXT("There is a place to stand beside the pavement"), UAHEncounterDirectorSubsystem::FindStandingPlace(*World, FVector(1500.0f, 0.0f, NavigationHeight), nullptr, Center));
	TestTrue(*FString::Printf(TEXT("The body stands on the floor there (middle at %.1f)"), Center.Z), FMath::IsNearlyEqual(Center.Z, -50.0 + 96.0 + 2.0, 1.5));
	TestFalse(TEXT("Nobody is put inside a wall"), UAHEncounterDirectorSubsystem::FindStandingPlace(*World, FVector(600.0f, 0.0f, NavigationHeight), nullptr, Center));
	TestFalse(TEXT("Nobody is put where there is no ground"), UAHEncounterDirectorSubsystem::FindStandingPlace(*World, FVector(6000.0f, 0.0f, NavigationHeight), nullptr, Center));
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAHEncounterPlacementQueryTest, "AshesOfHeaven.EncounterDirector.PlacementQueryLeavesFreeSpaceToTheBody", EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)
bool FAHEncounterPlacementQueryTest::RunTest(const FString& Parameters)
{
	const UAHEncounterDefinition* DefensiveLine = LoadObject<UAHEncounterDefinition>(nullptr, TEXT("/Game/Ashes/Data/Encounters/DA_Encounter_DefensiveLine.DA_Encounter_DefensiveLine"));
	const UEnvQuery* Authored = DefensiveLine ? DefensiveLine->SpawnQuery.Get() : nullptr;
	if (!TestNotNull(TEXT("Defensive Line has a spawn query"), Authored))
	{
		return false;
	}
	const auto CountTests = [](const UEnvQuery& Query, const UClass* Class)
	{
		int32 Count = 0;
		for (const UEnvQueryOption* Option : Query.GetOptions())
		{
			for (const UEnvQueryTest* Test : Option->Tests)
			{
				Count += Test && Test->IsA(Class) ? 1 : 0;
			}
		}
		return Count;
	};
	const int32 AuthoredOverlaps = CountTests(*Authored, UEnvQueryTest_Overlap::StaticClass());
	const UEnvQuery* Placement = UAHEncounterDirectorSubsystem::MakePlacementQuery(*Authored, GetTransientPackage());
	if (!TestNotNull(TEXT("A placement query is made"), Placement))
	{
		return false;
	}
	TestEqual(TEXT("It searches the same places"), Placement->GetOptions().Num(), Authored->GetOptions().Num());
	TestEqual(TEXT("It puts no box on the navigation point"), CountTests(*Placement, UEnvQueryTest_Overlap::StaticClass()), 0);
	TestTrue(TEXT("It still asks for a way to the player"), CountTests(*Placement, UEnvQueryTest_Pathfinding::StaticClass()) > 0);
	TestEqual(TEXT("The authored query is left as it was"), CountTests(*Authored, UEnvQueryTest_Overlap::StaticClass()), AuthoredOverlaps);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAHEncounterAssetManifestTest, "AshesOfHeaven.EncounterDirector.AuthoredAssetManifest", EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)
bool FAHEncounterAssetManifestTest::RunTest(const FString& Parameters)
{
	TestNotNull(TEXT("Erebus opening definition exists"), LoadObject<UAHEncounterDefinition>(nullptr, TEXT("/Game/Ashes/Data/Encounters/DA_Encounter_ErebusOpening.DA_Encounter_ErebusOpening")));
	UAHEncounterDefinition* DefensiveLine = LoadObject<UAHEncounterDefinition>(nullptr, TEXT("/Game/Ashes/Data/Encounters/DA_Encounter_DefensiveLine.DA_Encounter_DefensiveLine"));
	TestNotNull(TEXT("Defensive Line definition exists"), DefensiveLine);
	TestNotNull(TEXT("Cathedral approach definition exists"), LoadObject<UAHEncounterDefinition>(nullptr, TEXT("/Game/Ashes/Data/Encounters/DA_Encounter_CathedralApproach.DA_Encounter_CathedralApproach")));
	if (DefensiveLine)
	{
		TestEqual(TEXT("Defensive Line is the migrated encounter ID"), DefensiveLine->EncounterId, FName(TEXT("Erebus_DefensiveLine")));
		// 19.5: raised from 18.0 when the Teuthisan restored the heavy boss slot the Warden
		// vacated - the opening purse grew by 1.5 to afford the 4.0 boss on top of the line that
		// had absorbed the Warden's split threat. The number is asserted so the budget cannot
		// drift silently.
		TestEqual(TEXT("Defensive Line owns its authored tactical budget"), DefensiveLine->EnemyBudget, 19.5f);
		TestEqual(TEXT("Defensive Line has two authored phases"), DefensiveLine->Phases.Num(), 2);
		TestNotNull(TEXT("Defensive Line has an EQS spawn query"), DefensiveLine->SpawnQuery.Get());
		if (const UEnvQuery* Query = DefensiveLine->SpawnQuery.Get())
		{
			// Encounter queries run around a player pawn. The template's AI-controller
			// meta filter ensures and stalls generation when that pawn owns the query.
			for (const UEnvQueryOption* Option : Query->GetOptions())
			{
				const UEnvQueryGenerator_ProjectedPoints* Generator = Option
					? Cast<UEnvQueryGenerator_ProjectedPoints>(Option->Generator) : nullptr;
				if (Generator && Generator->ProjectionData.NavigationFilter)
				{
					TestFalse(TEXT("Player-owned spawn projection accepts a non-AI querier"),
						Generator->ProjectionData.NavigationFilter->IsChildOf(UNavFilter_AIControllerDefault::StaticClass()));
				}
			}
		}
		TestFalse(TEXT("Defensive Line spawn regions are explicitly bounded"), DefensiveLine->AllowedSpawnRegions.IsEmpty());

		// The opening purse has to cover the whole authored opening or a fixed slot is silently
		// skipped: 3 Pilgrim (3.0) + 2 Hound (3.0) + the boss Teuthisan (4.0) = 10.0.
		TestEqual(TEXT("Defensive Line opens with its whole authored composition affordable"),
			DefensiveLine->StartingCredits, 10.0f);

		// The spawn-placement contract, asserted because nothing else observes it: these two
		// values are the whole reason enemies used to appear a few metres away instead of being
		// visible at range. TryResolveSafeSpawnLocation is private and untested, so a silent
		// drift back to 700/HiddenFromPlayer would restore the pop-in with a green suite.
		TestEqual(TEXT("Defensive Line spawns no closer than the plan-ahead distance"),
			DefensiveLine->MinimumDistanceFromPlayer, 2200.0f);
		TestEqual(TEXT("Defensive Line no longer forces spawns out of the player's sight"),
			DefensiveLine->LOSRestriction, EAHEncounterLOSRule::Any);
		// The EQS grid is generated around the player, so this half-extent is a hard ceiling on
		// how far any body can ever be placed. It must exceed the spawn floor or nothing spawns.
		const float* RoamBoxSize = DefensiveLine->SpawnQueryFloatParams.Find(FName(TEXT("RoamBoxSize")));
		TestNotNull(TEXT("Defensive Line authors the EQS grid extent"), RoamBoxSize);
		if (RoamBoxSize)
		{
			TestTrue(TEXT("The EQS grid reaches past the spawn floor"),
				*RoamBoxSize > DefensiveLine->MinimumDistanceFromPlayer);
		}

		// Every archetype the game ships appears somewhere in this encounter's prediction set,
		// which is both the streaming manifest and the roster the player actually meets.
		TArray<FPrimaryAssetId> Predicted;
		DefensiveLine->GetPredictedEnemySet(Predicted);
		for (const TCHAR* ArchetypeName : { TEXT("Pilgrim"), TEXT("Hound"), TEXT("Spider"), TEXT("Teuthisan") })
		{
			TestTrue(*FString::Printf(TEXT("Defensive Line can field %s"), ArchetypeName),
				Predicted.Contains(AHEnemyAssets::EnemyId(FName(ArchetypeName))));
		}
	}
	return true;
}

#endif
