# Ashes of Heaven

Cross-platform military science-fiction FPS built with Unreal Engine 5.8.

The current proving ground is Erebus, a compact combat vertical slice: first-person movement, sprint/crouch/mantle traversal, the M91 Revenant rifle, ADS/reload/melee/grenades, health and armor, Veil Pilgrim enemies, human allies, objective-driven encounters, checkpoints, death/restart, HUD feedback, audio/VFX hooks, and mobile touch paths. The project also includes shared platform services for Windows, macOS, Android, and iOS, including lifecycle handling, runtime quality settings, save support, and platform-aware input/UI behavior.

## Project layout

- `Source/AshesOfHeaven/` — gameplay and shared platform systems
- `Content/Combat/L_Erebus_CombatPrototype.umap` — authored entry map for the Erebus slice
- `Config/` — cross-platform device profiles, scalability, and project settings
- `Build/` — platform packaging resources and entitlements
- `Scripts/` — Windows, macOS, Android, iOS, and validation scripts
- `Docs/` — platform matrix, performance budgets, controls, streaming, and build notes

## Requirements

- Unreal Engine 5.8.0
- Platform SDKs and signing credentials for the targets you intend to package

## Install

Windows 10 and 11: download the `.exe` file of the newest [release](https://github.com/sarollahi/AshesOfHeaven/releases) and open it. It is not signed, so Windows may warn first: choose "More info", then "Run anyway". The game needs a graphics card with DirectX 12.

Macs with an M1 or a newer processor and macOS 14 or newer: download the `.dmg` file of the newest [release](https://github.com/sarollahi/AshesOfHeaven/releases), open it and drag the game onto Applications.

Ubuntu, Kubuntu and Debian: download the `.deb` file of the newest [release](https://github.com/sarollahi/AshesOfHeaven/releases) and open it with the software centre, or run `sudo apt install ./ashes-of-heaven_*_amd64.deb` next to it. The game needs a graphics card with Vulkan. Older computers start "Ashes of Heaven (low graphics)" from the menu.

## Build and validation

Run the platform-specific script from the `Scripts/` directory, or use `Scripts/Validate-CrossPlatform.sh` for a source/configuration validation pass. On macOS, `Scripts/Build-Mac.sh` creates a signed-for-local-run Shipping archive at `Builds/macOS/AshesOfHeaven.app`. See [`Docs/BUILD_AND_INSTALL.md`](Docs/BUILD_AND_INSTALL.md) for setup details, [`Docs/IMPLEMENTATION_STATUS.md`](Docs/IMPLEMENTATION_STATUS.md) for the Phase 2 handoff, and [`Docs/PLATFORM_MATRIX.md`](Docs/PLATFORM_MATRIX.md) for target coverage.

The editor startup map and packaged game default map are both `/Game/ChapterOne/L_ChapterOne_Greybox`. Despite its historical asset name, it streams the authored Erebus, Transit and Cathedral presentation levels and runs **FOR A WHILE**, the first campaign chapter. The front end and pause menu include a mission briefing and squad context. See [the presentation pass](Docs/PROFESSIONAL_PRESENTATION_PASS.md) for changes and remaining production work. Development-only console commands include `AIDebug`, `ObjectiveDebug`, `ReloadCheckpoint`, `RestartEncounter`, `KillAllEnemies`, `SpawnPilgrim`, and `TeleportToEncounter`.

Generated Unreal output and packaged builds are intentionally excluded from version control. Keep signing material local and provide it through the platform toolchain when packaging.
