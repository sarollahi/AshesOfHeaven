#include "Gameplay/Level/AHSceneryCollision.h"

#include "AshesOfHeaven.h"
#include "CollisionQueryParams.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Gameplay/Level/AHHallShell.h"
#include "PhysicsEngine/BodySetup.h"

namespace AHSceneryCollision
{
	namespace
	{
		const FName PresentationTag(TEXT("Phase4Presentation"));

		// Checked against the authored levels by walking a player-sized body through a rebuilt
		// copy of the layout. Origins are where the authored level puts the piece.
		const FRouteFix RouteFixTable[] = {
			// Erebus: the defensive line had a 40 cm gap in the middle of the road.
			{TEXT("SM_Erebus_Barricade_A"), FVector(-541.6f, -157.8f, -50.0f), FVector(0.0f, -190.0f, 0.0f), false},
			{TEXT("SM_Erebus_SandbagRow_A"), FVector(-600.0f, -220.0f, -50.0f), FVector(0.0f, -170.0f, 0.0f), false},
			{TEXT("SM_Erebus_ArmorBarrier_A"), FVector(-560.0f, 240.0f, -50.0f), FVector(0.0f, 110.0f, 0.0f), false},
			{TEXT("SM_Erebus_GunshipWreck_A"), FVector(2120.0f, -520.0f, -120.0f), FVector(0.0f, -100.0f, 0.0f), false},
			// Transit: a flatbed lay on the checkpoint, and a full-width facade closed the far end.
			{TEXT("SM_Erebus_Wreckage_B"), FVector(3460.2f, -192.8f, -50.0f), FVector(-60.0f, -330.0f, 0.0f), false},
			{TEXT("SM_Erebus_Facade_Broken_A"), FVector(5550.0f, 0.0f, -50.0f), FVector(0.0f, 1480.0f, 0.0f), false},
			// Cathedral: the approach slabs stood 15 m tall in front of the ramp. Sunk until their
			// tops sit under it, they read as the terrace the ramp climbs.
			{TEXT("SM_Erebus_TowerSlab_A"), FVector(12400.0f, 0.0f, 90.0f), FVector(0.0f, 0.0f, -1600.0f), false},
			{TEXT("SM_Erebus_TowerSlab_A"), FVector(12640.0f, 0.0f, 174.0f), FVector(0.0f, 0.0f, -1600.0f), false},
			{TEXT("SM_Erebus_TowerSlab_A"), FVector(12880.0f, 0.0f, 258.0f), FVector(0.0f, 0.0f, -1600.0f), false},
			{TEXT("SM_Erebus_TowerSlab_A"), FVector(13120.0f, 0.0f, 342.0f), FVector(0.0f, 0.0f, -1600.0f), false},
			{TEXT("SM_Erebus_TowerSlab_A"), FVector(13360.0f, 0.0f, 426.0f), FVector(0.0f, 0.0f, -1600.0f), false},
			{TEXT("SM_Erebus_TowerSlab_A"), FVector(13600.0f, 0.0f, 510.0f), FVector(0.0f, 0.0f, -1600.0f), false},
			{TEXT("SM_Erebus_TowerSlab_A"), FVector(13840.0f, 0.0f, 594.0f), FVector(0.0f, 0.0f, -1600.0f), false},
			{TEXT("SM_Erebus_TowerSlab_A"), FVector(14080.0f, 0.0f, 678.0f), FVector(0.0f, 0.0f, -1600.0f), false},
			{TEXT("SM_Erebus_TowerSlab_A"), FVector(14320.0f, 0.0f, 762.0f), FVector(0.0f, 0.0f, -1600.0f), false},
			{TEXT("SM_Erebus_TowerSlab_A"), FVector(14560.0f, 0.0f, 846.0f), FVector(0.0f, 0.0f, -1600.0f), false},
			// The terminal chamber was inside two overlapping fortress masses.
			{TEXT("SM_Erebus_Fortress_A"), FVector(18100.0f, -900.0f, 790.0f), FVector(0.0f, -1300.0f, 0.0f), false},
			{TEXT("SM_Erebus_Fortress_B"), FVector(18100.0f, 900.0f, 790.0f), FVector(0.0f, 1640.0f, 0.0f), false},
			// A 300 m tower stood on the escape route. Its two neighbours still frame the view.
			{TEXT("SM_Erebus_CathedralTower_A"), FVector(20900.0f, 0.0f, 390.0f), FVector::ZeroVector, true},
			{TEXT("SM_Erebus_CathedralTower_C"), FVector(24500.0f, 500.0f, -50.0f), FVector(0.0f, 1500.0f, 0.0f), false},
			{TEXT("SM_Erebus_RuinEdge_A"), FVector(21300.0f, -520.0f, 790.0f), FVector(0.0f, -260.0f, 0.0f), false},
			{TEXT("SM_Erebus_RuinEdge_B"), FVector(21500.0f, 540.0f, 790.0f), FVector(0.0f, 440.0f, 0.0f), false},
			{TEXT("SM_Erebus_RubbleLarge_A"), FVector(21000.0f, 300.0f, 790.0f), FVector(0.0f, 180.0f, 0.0f), false},
		};

		// The authored zones were dressed before the halls were modelled around them. What a hall has
		// a better version of, or what hung from a piece that is gone, is taken out or stood elsewhere.
		const TCHAR* const StationHall = TEXT("Halls/Station_Roof");
		const TCHAR* const StationBench = TEXT("Halls/Station_Bench");
		const TCHAR* const CathedralHall = TEXT("Halls/Cathedral_Vault");
		const TCHAR* const CathedralDeck = TEXT("Halls/Cathedral_DeckWide");
		const FHallFix HallFixTable[] = {
			// Station: a flat ceiling at 6 m hid the vault at 12 m.
			{StationHall, TEXT("SM_Erebus_BeamHeavy_A"), FVector(2400.0f, -60.0f, 500.0f), FVector(5700.0f, 60.0f, 650.0f), FVector::ZeroVector, true},
			{StationHall, TEXT("SM_Erebus_StructureFrame_A"), FVector(3400.0f, -60.0f, 400.0f), FVector(3600.0f, 60.0f, 500.0f), FVector::ZeroVector, true},
			{StationHall, TEXT("SM_Erebus_Overhang_A"), FVector(3300.0f, -60.0f, 600.0f), FVector(3480.0f, 60.0f, 700.0f), FVector::ZeroVector, true},
			{StationHall, TEXT("SM_Erebus_Pipe_Large_A"), FVector(2400.0f, -300.0f, 450.0f), FVector(5400.0f, 300.0f, 600.0f), FVector::ZeroVector, true},
			{StationHall, TEXT("SM_Erebus_Pipe_Elbow_A"), FVector(4200.0f, -300.0f, 450.0f), FVector(4320.0f, -200.0f, 600.0f), FVector::ZeroVector, true},
			{StationHall, TEXT("SM_Erebus_PipeSupport_A"), FVector(2600.0f, -300.0f, 380.0f), FVector(5400.0f, -200.0f, 460.0f), FVector::ZeroVector, true},
			// The cables hung to head height over the way through, and the lamp stands had no floor.
			{StationHall, TEXT("SM_Erebus_CableSpan_A"), FVector(2600.0f, -60.0f, 400.0f), FVector(5800.0f, 60.0f, 540.0f), FVector(0.0f, 0.0f, 600.0f), false},
			{StationHall, TEXT("SM_Erebus_WorkLight_A"), FVector(2600.0f, -600.0f, 340.0f), FVector(5300.0f, 600.0f, 420.0f), FVector(0.0f, 0.0f, -402.0f), false},
			// A 6 m control desk and two loose doors stood a metre from the way through.
			{StationHall, TEXT("SM_Erebus_ServiceBay_A"), FVector(3400.0f, -300.0f, -100.0f), FVector(3480.0f, -200.0f, 0.0f), FVector(0.0f, -400.0f, 0.0f), false},
			{StationHall, TEXT("SM_Erebus_PanelBank_A"), FVector(3400.0f, -300.0f, 60.0f), FVector(3480.0f, -200.0f, 160.0f), FVector(0.0f, -400.0f, 0.0f), false},
			{StationHall, TEXT("SM_Erebus_ServiceBay_Destroyed_A"), FVector(4700.0f, 250.0f, -100.0f), FVector(4800.0f, 350.0f, 0.0f), FVector(0.0f, 200.0f, 0.0f), false},
			{StationHall, TEXT("SM_Erebus_IndustrialDoor_A"), FVector(3400.0f, -380.0f, -100.0f), FVector(3520.0f, 380.0f, 0.0f), FVector::ZeroVector, true},
			{StationHall, TEXT("SM_Erebus_UtilityPole_A"), FVector(3450.0f, -800.0f, -100.0f), FVector(3550.0f, -720.0f, 0.0f), FVector::ZeroVector, true},
			// Benches made of a kerb across two crates.
			{StationBench, TEXT("SM_Erebus_Curb_A"), FVector(3200.0f, -420.0f, 20.0f), FVector(3830.0f, 420.0f, 80.0f), FVector::ZeroVector, true},
			{StationBench, TEXT("SM_Erebus_Crate_A"), FVector(3170.0f, -384.0f, -80.0f), FVector(3330.0f, -376.0f, -20.0f), FVector::ZeroVector, true},
			{StationBench, TEXT("SM_Erebus_Crate_A"), FVector(3700.0f, 376.0f, -80.0f), FVector(3860.0f, 384.0f, -20.0f), FVector::ZeroVector, true},
			// Cathedral: beams, slabs and frames 15 to 30 m up hid the vault and the sigil at 40 m.
			{CathedralHall, TEXT("SM_Erebus_BeamHeavy_A"), FVector(14200.0f, -60.0f, 2200.0f), FVector(19800.0f, 60.0f, 2400.0f), FVector::ZeroVector, true},
			{CathedralHall, TEXT("SM_Erebus_Overhang_A"), FVector(14600.0f, -60.0f, 2800.0f), FVector(20300.0f, 60.0f, 3000.0f), FVector::ZeroVector, true},
			{CathedralHall, TEXT("SM_Erebus_StructureFrame_A"), FVector(18000.0f, -60.0f, 2100.0f), FVector(18200.0f, 60.0f, 2300.0f), FVector::ZeroVector, true},
			{CathedralHall, TEXT("SM_Erebus_StructureFrame_B"), FVector(14200.0f, -60.0f, 3300.0f), FVector(18900.0f, 60.0f, 3500.0f), FVector::ZeroVector, true},
			// A 100 m slab hung 3 m over the terminal, with the glyph it was meant to carry inside it.
			{CathedralHall, TEXT("SM_Erebus_TowerSlab_A"), FVector(17500.0f, -350.0f, 1000.0f), FVector(17700.0f, -150.0f, 1200.0f), FVector::ZeroVector, true},
			// The end wall stands where this fin came through.
			{CathedralHall, TEXT("SM_Erebus_Facade_Heavy_A"), FVector(20200.0f, -800.0f, 800.0f), FVector(20400.0f, -600.0f, 960.0f), FVector(660.0f, 0.0f, 0.0f), false},
			// The supports of the old catwalk came up through the walkway that replaces it, and its
			// barriers doubled the parapets of the narrow part. Two stay there as cover.
			{CathedralDeck, TEXT("SM_Erebus_CatwalkSupport_A"), FVector(14100.0f, -340.0f, 600.0f), FVector(19300.0f, 340.0f, 740.0f), FVector::ZeroVector, true},
			{CathedralDeck, TEXT("SM_Erebus_Barricade_A"), FVector(14100.0f, -320.0f, 740.0f), FVector(14200.0f, 320.0f, 840.0f), FVector::ZeroVector, true},
			{CathedralDeck, TEXT("SM_Erebus_Barricade_A"), FVector(14800.0f, 240.0f, 740.0f), FVector(15600.0f, 320.0f, 840.0f), FVector::ZeroVector, true},
			{CathedralDeck, TEXT("SM_Erebus_Barricade_A"), FVector(15500.0f, -320.0f, 740.0f), FVector(17000.0f, -240.0f, 840.0f), FVector::ZeroVector, true},
			{CathedralDeck, TEXT("SM_Erebus_Barricade_A"), FVector(16900.0f, 240.0f, 740.0f), FVector(17000.0f, 320.0f, 840.0f), FVector::ZeroVector, true},
		};

		// The narrow catwalk had handrails 90 cm either side of the centre line on a deck three
		// metres wide, so the body walked through the rails. The full-width deck replaces it.
		const TCHAR* const RemovedCathedralMesh = TEXT("SM_Erebus_Catwalk_A");
		// The chamber's plain floor made an 18 cm step in the deck and buried the foot of everything
		// standing on it. The modelled walkway takes its place, level with the deck.
		const TCHAR* const CoveredCathedralMesh = TEXT("SM_Erebus_GroundSlab_A");

		const FKitPiece DressingTable[] = {
			// Close the strip between the trench walls and the edge of the level.
			{TEXT("SM_Erebus_BlastWall_A"), FVector(-980.0f, 1225.0f, -50.0f), FRotator(0.0f, 90.0f, 0.0f), FVector(1.05f, 1.0f, 1.2f)},
			{TEXT("SM_Erebus_BlastWall_B"), FVector(-1000.0f, 1680.0f, -50.0f), FRotator(0.0f, 86.0f, 0.0f), FVector(1.1f, 1.0f, 1.2f)},
			{TEXT("SM_Erebus_BlastWall_A"), FVector(-900.0f, -1190.0f, -50.0f), FRotator(0.0f, 94.0f, 0.0f), FVector(0.8f, 1.0f, 1.2f)},
			// Battlefield: cover off the vehicle lane, in the order the player meets it.
			{TEXT("SM_Erebus_SandbagRow_A"), FVector(6150.0f, -560.0f, -50.0f), FRotator(0.0f, 82.0f, 0.0f), FVector(1.2f, 1.2f, 1.0f)},
			{TEXT("SM_Erebus_ArmorBarrier_A"), FVector(6220.0f, 600.0f, -50.0f), FRotator(0.0f, 172.0f, 0.0f), FVector(1.0f, 1.0f, 1.0f)},
			{TEXT("SM_Erebus_RubbleBerm_A"), FVector(6450.0f, 1250.0f, -56.0f), FRotator(0.0f, 7.0f, 0.0f), FVector(1.0f, 1.2f, 1.1f)},
			{TEXT("SM_Erebus_Barricade_A"), FVector(6900.0f, 640.0f, -50.0f), FRotator(0.0f, 10.0f, 0.0f), FVector(1.2f, 1.2f, 1.2f)},
			{TEXT("SM_Erebus_Wreckage_A"), FVector(7200.0f, -820.0f, -50.0f), FRotator(0.0f, 34.0f, 0.0f), FVector(1.25f, 1.25f, 1.25f)},
			{TEXT("SM_Erebus_BlastWall_B"), FVector(7450.0f, 600.0f, -50.0f), FRotator(0.0f, 84.0f, 0.0f), FVector(1.0f, 1.0f, 0.7f)},
			{TEXT("SM_Erebus_TankHulk_A"), FVector(7650.0f, -1420.0f, -50.0f), FRotator(0.0f, 152.0f, 0.0f), FVector(1.0f, 1.0f, 1.0f)},
			{TEXT("SM_Erebus_TankTrap_A"), FVector(7950.0f, 500.0f, -50.0f), FRotator(0.0f, 24.0f, 0.0f), FVector(0.9f, 0.9f, 0.9f)},
			{TEXT("SM_Erebus_TankTrap_A"), FVector(8120.0f, -560.0f, -50.0f), FRotator(0.0f, -40.0f, 0.0f), FVector(0.9f, 0.9f, 0.9f)},
			{TEXT("SM_Erebus_SandbagRow_A"), FVector(8450.0f, 560.0f, -50.0f), FRotator(0.0f, 96.0f, 0.0f), FVector(1.2f, 1.2f, 1.0f)},
			{TEXT("SM_Erebus_ArmorBarrier_A"), FVector(8850.0f, -520.0f, -50.0f), FRotator(0.0f, 8.0f, 0.0f), FVector(1.0f, 1.0f, 1.0f)},
			{TEXT("SM_Erebus_TruckWreck_A"), FVector(9500.0f, 1180.0f, -50.0f), FRotator(0.0f, -24.0f, 0.0f), FVector(1.0f, 1.0f, 1.0f)},
			{TEXT("SM_Erebus_Barricade_A"), FVector(9250.0f, 480.0f, -50.0f), FRotator(0.0f, -6.0f, 0.0f), FVector(1.2f, 1.2f, 1.2f)},
			{TEXT("SM_Erebus_BlastWall_A"), FVector(9800.0f, -560.0f, -50.0f), FRotator(0.0f, 92.0f, 0.0f), FVector(1.0f, 1.0f, 0.7f)},
			{TEXT("SM_Erebus_Wreckage_B"), FVector(10150.0f, 640.0f, -50.0f), FRotator(0.0f, 62.0f, 0.0f), FVector(1.2f, 1.2f, 1.2f)},
			{TEXT("SM_Erebus_ArtilleryGun_A"), FVector(10500.0f, -1050.0f, -50.0f), FRotator(0.0f, 196.0f, 0.0f), FVector(1.0f, 1.0f, 1.0f)},
			{TEXT("SM_Erebus_SandbagRow_A"), FVector(10600.0f, -560.0f, -50.0f), FRotator(0.0f, 88.0f, 0.0f), FVector(1.2f, 1.2f, 1.0f)},
			{TEXT("SM_Erebus_BunkerWall_A"), FVector(10750.0f, 760.0f, -50.0f), FRotator(0.0f, 84.0f, 0.0f), FVector(1.0f, 1.0f, 0.9f)},
			{TEXT("SM_Erebus_RubbleBerm_A"), FVector(10050.0f, 1560.0f, -56.0f), FRotator(0.0f, -8.0f, 0.0f), FVector(1.0f, 1.2f, 1.2f)},
			{TEXT("SM_Erebus_DebrisField_B"), FVector(8300.0f, 1350.0f, -70.0f), FRotator(0.0f, 20.0f, 0.0f), FVector(1.0f, 1.0f, 0.8f)},
			{TEXT("SM_Erebus_DebrisField_A"), FVector(9900.0f, 100.0f, -100.0f), FRotator(0.0f, 75.0f, 0.0f), FVector(1.3f, 1.3f, 0.7f)},
			{TEXT("SM_Erebus_UtilityPole_A"), FVector(6800.0f, -1000.0f, -50.0f), FRotator(4.0f, 88.0f, 0.0f), FVector(1.0f, 1.0f, 1.0f)},
			{TEXT("SM_Erebus_UtilityPole_A"), FVector(8800.0f, 1050.0f, -50.0f), FRotator(-6.0f, 92.0f, 0.0f), FVector(1.0f, 1.0f, 1.0f)},
			{TEXT("SM_Erebus_StreetLamp_Bent_A"), FVector(10950.0f, 480.0f, -50.0f), FRotator(0.0f, 200.0f, 0.0f), FVector(1.0f, 1.0f, 1.0f)},
			// Ruins along both edges, so the field ends in buildings.
			{TEXT("SM_Erebus_RuinBlock_A"), FVector(6350.0f, 1960.0f, -50.0f), FRotator(0.0f, 6.0f, 0.0f), FVector(1.1f, 1.0f, 1.0f)},
			{TEXT("SM_Erebus_RuinedFacade_A"), FVector(7120.0f, 1880.0f, -50.0f), FRotator(0.0f, -5.0f, 0.0f), FVector(1.0f, 1.0f, 1.2f)},
			{TEXT("SM_Erebus_StructureFrame_A"), FVector(9500.0f, 1960.0f, -50.0f), FRotator(0.0f, 4.0f, 0.0f), FVector(1.0f, 1.0f, 1.2f)},
			{TEXT("SM_Erebus_RuinBlock_B"), FVector(10500.0f, 2050.0f, -50.0f), FRotator(0.0f, 18.0f, 0.0f), FVector(1.2f, 1.0f, 0.9f)},
			{TEXT("SM_Erebus_RuinBlock_A"), FVector(11300.0f, 1950.0f, -50.0f), FRotator(0.0f, -8.0f, 0.0f), FVector(1.1f, 1.0f, 1.1f)},
			{TEXT("SM_Erebus_RuinBlock_A"), FVector(6500.0f, -2000.0f, -50.0f), FRotator(0.0f, 184.0f, 0.0f), FVector(1.1f, 1.0f, 1.0f)},
			{TEXT("SM_Erebus_RuinedFacade_B"), FVector(7450.0f, -1900.0f, -50.0f), FRotator(0.0f, 5.0f, 0.0f), FVector(1.1f, 1.0f, 1.0f)},
			{TEXT("SM_Erebus_RuinBlock_B"), FVector(10500.0f, -2000.0f, -50.0f), FRotator(0.0f, 12.0f, 0.0f), FVector(1.2f, 1.0f, 0.9f)},
			{TEXT("SM_Erebus_RuinBlock_A"), FVector(11300.0f, -1950.0f, -50.0f), FRotator(0.0f, 176.0f, 0.0f), FVector(1.1f, 1.0f, 1.0f)},
			// Veil monoliths either side of the ramp close the gap into the void under the Cathedral.
			{TEXT("SM_Erebus_Monolith_A"), FVector(11980.0f, 860.0f, -90.0f), FRotator(0.0f, 4.0f, 0.0f), FVector(1.0f, 1.15f, 1.1f)},
			{TEXT("SM_Erebus_Monolith_A"), FVector(12040.0f, 1660.0f, -90.0f), FRotator(0.0f, -7.0f, 0.0f), FVector(1.0f, 1.15f, 1.4f)},
			{TEXT("SM_Erebus_Monolith_A"), FVector(11980.0f, -860.0f, -90.0f), FRotator(0.0f, 176.0f, 0.0f), FVector(1.0f, 1.15f, 1.1f)},
			{TEXT("SM_Erebus_Monolith_A"), FVector(12040.0f, -1660.0f, -90.0f), FRotator(0.0f, 187.0f, 0.0f), FVector(1.0f, 1.15f, 1.4f)},
		};

		const FVector RouteTable[] = {
			FVector(-1400.0f, 0.0f, -50.0f), FVector(-600.0f, 0.0f, -50.0f), FVector(1050.0f, 0.0f, -50.0f),
			FVector(3150.0f, 0.0f, -50.0f), FVector(5000.0f, 0.0f, -50.0f), FVector(7200.0f, 0.0f, -50.0f),
			FVector(11400.0f, 0.0f, -50.0f), FVector(14000.0f, 0.0f, 790.0f), FVector(17800.0f, 0.0f, 790.0f),
			FVector(18100.0f, 130.0f, 790.0f), FVector(18400.0f, 0.0f, 790.0f), FVector(24400.0f, 0.0f, 790.0f)};
	}

	TConstArrayView<FRouteFix> GetRouteFixes() { return MakeArrayView(RouteFixTable); }
	TConstArrayView<FHallFix> GetHallFixes() { return MakeArrayView(HallFixTable); }
	TConstArrayView<FKitPiece> GetDressing() { return MakeArrayView(DressingTable); }
	TConstArrayView<FVector> GetRoute() { return MakeArrayView(RouteTable); }

	bool IsWalkThrough(const FString& MeshName)
	{
		static const TCHAR* const Soft[] = {
			TEXT("Banner"), TEXT("CableSpan"), TEXT("Puddle"), TEXT("DebrisField"), TEXT("CraterPatch"), TEXT("MudBase")};
		for (const TCHAR* Name : Soft)
		{
			if (MeshName.Contains(Name))
			{
				return true;
			}
		}
		return false;
	}

	bool MakeSolid(UStaticMeshComponent* Component)
	{
		if (!Component || !Component->GetStaticMesh() || !Component->GetStaticMesh()->GetBodySetup())
		{
			return false;
		}
		UBodySetup* Body = Component->GetStaticMesh()->GetBodySetup();
		// The kit was authored without collision shapes, but its triangles are cooked. Using them
		// for movement as well as bullets keeps doorways open and makes a wall exactly its picture.
		if (Body->AggGeom.GetElementCount() == 0)
		{
			Body->CollisionTraceFlag = CTF_UseComplexAsSimple;
		}
		Component->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		Component->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Component->SetCanEverAffectNavigation(true);
		Component->RecreatePhysicsState();
		return true;
	}

	FResult Apply(UWorld* World)
	{
		FResult Result;
		if (!World)
		{
			return Result;
		}
		const bool bHasWalkway = AAHHallShell::IsInstalled(CathedralDeck);
		TArray<const FHallFix*> HallFixes;
		for (const FHallFix& Candidate : HallFixTable)
		{
			if (AAHHallShell::IsInstalled(Candidate.Hall))
			{
				HallFixes.Add(&Candidate);
			}
		}
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(PresentationTag))
			{
				continue;
			}
			TInlineComponentArray<UStaticMeshComponent*> Components;
			It->GetComponents(Components);
			for (UStaticMeshComponent* Component : Components)
			{
				if (!Component || !Component->GetStaticMesh() || !Component->IsVisible())
				{
					continue;
				}
				const FString MeshName = Component->GetStaticMesh()->GetName();
				const FVector Origin = Component->GetComponentLocation();
				const FRouteFix* Fix = nullptr;
				for (const FRouteFix& Candidate : RouteFixTable)
				{
					if (MeshName == Candidate.Mesh && FVector::DistSquared(Origin, Candidate.Origin) < FMath::Square(45.0))
					{
						Fix = &Candidate;
						break;
					}
				}
				const bool bReplaced = Origin.Z > 700.0f && FMath::Abs(Origin.Y) < 50.0f
					&& (MeshName == RemovedCathedralMesh || (bHasWalkway && MeshName == CoveredCathedralMesh));
				const FHallFix* const* Found = HallFixes.FindByPredicate([&MeshName, &Origin](const FHallFix* Candidate)
				{
					return MeshName == Candidate->Mesh && FBox(Candidate->Min, Candidate->Max).IsInsideOrOn(Origin);
				});
				const FHallFix* const HallFix = Found ? *Found : nullptr;
				if ((Fix && Fix->bRemove) || (HallFix && HallFix->bRemove) || bReplaced)
				{
					Component->SetVisibility(false);
					Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
					++Result.Removed;
					continue;
				}
				if (Fix || HallFix)
				{
					Component->SetMobility(EComponentMobility::Movable);
					Component->SetWorldLocation(Origin + (Fix ? Fix->Offset : HallFix->Offset));
					++Result.Moved;
				}
				const FBox Bounds = Component->Bounds.GetBox();
				if (Bounds.Min.Y <= 2300.0 && Bounds.Max.Y >= -2300.0 && !IsWalkThrough(MeshName))
				{
					Result.Solid += MakeSolid(Component) ? 1 : 0;
				}
				else if (Bounds.Min.Y < 4300.0 && Bounds.Max.Y > -4300.0 && !MeshName.Contains(TEXT("Banner")) && !MeshName.Contains(TEXT("CableSpan")))
				{
					// Mud, grit and the buildings behind the walls stop nothing, but the map is
					// drawn by tracing the level and has to find them. The skyline is left out.
					Component->SetCollisionObjectType(ECC_WorldStatic);
					Component->SetCollisionResponseToAllChannels(ECR_Ignore);
					Component->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
				}
			}
		}
		return Result;
	}

	void FindRouteObstructions(UWorld* World, TArray<UStaticMeshComponent*>& OutComponents)
	{
		OutComponents.Reset();
		if (!World)
		{
			return;
		}
		// Knee to head, 1.2 m wide: anything in here stops a body or snags it. Below the knee is
		// a step the movement component climbs by itself.
		const FCollisionShape Body = FCollisionShape::MakeBox(FVector(50.0f, 60.0f, 68.0f));
		const TConstArrayView<FVector> Route = GetRoute();
		for (int32 Index = 1; Index < Route.Num(); ++Index)
		{
			const FVector From = Route[Index - 1];
			const FVector To = Route[Index];
			const FQuat Facing = FRotationMatrix::MakeFromX((To - From).GetSafeNormal2D()).ToQuat();
			const int32 Steps = FMath::CeilToInt(FVector::Dist2D(From, To) / 90.0);
			for (int32 Step = 0; Step <= Steps; ++Step)
			{
				const FVector Floor = FMath::Lerp(From, To, static_cast<double>(Step) / FMath::Max(1, Steps));
				TArray<FOverlapResult> Overlaps;
				World->OverlapMultiByObjectType(Overlaps, Floor + FVector(0.0f, 0.0f, 124.0f), Facing,
					FCollisionObjectQueryParams(ECC_WorldStatic), Body);
				for (const FOverlapResult& Overlap : Overlaps)
				{
					UStaticMeshComponent* Component = Cast<UStaticMeshComponent>(Overlap.GetComponent());
					if (Component && Component->GetOwner() && Component->GetOwner()->ActorHasTag(PresentationTag)
						&& Component->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block)
					{
						OutComponents.AddUnique(Component);
					}
				}
			}
		}
	}
}
