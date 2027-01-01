# Build and install

All commands run from the project root. Set `UE_ROOT` to the installed Unreal Engine 5.8 root when it is not in the script default location. Build outputs are written below `Builds/` and are not source-controlled.

## Windows x64

Requirements: Windows 10/11, Visual Studio/toolchain supported by UE 5.8, and an installed Unreal Engine.

```powershell
$env:UE_ROOT = 'C:\Program Files\Epic Games\UE_5.8'
& .\Scripts\Build-Windows.ps1
```

The Shipping archive contains `AshesOfHeaven.exe` and its packaged files. Run the executable from the archived Windows directory; Unreal Editor is not required. `Scripts/windows/Make-Installer.ps1 <package folder> 0.1.0 <output folder>` puts that directory into an installer; it needs Inno Setup 6.

## macOS Apple Silicon

Requirements: macOS on Apple Silicon, Xcode command-line tools, and UE 5.8. Intel macOS should only be enabled after the installed UE/toolchain is verified for it.

```bash
export UE_ROOT='/Users/Shared/Epic Games/UE_5.8'
./Scripts/Build-Mac.sh
```

The archive contains `AshesOfHeaven.app`. `Scripts/mac/make-installer.sh Builds/macOS/AshesOfHeaven.app 0.1.0 <output folder>` puts it into a disk image. With `AH_SIGN_IDENTITY`, `AH_NOTARY_KEY`, `AH_NOTARY_KEY_ID` and `AH_NOTARY_ISSUER` set it also signs the game and has Apple check it; without them the player has to allow the game once. SM6 and SM5 shaders are cooked: an M2 or newer with macOS 15 gets Nanite and virtual shadow maps, an M1 or macOS 14 falls back to SM5 by itself; see `Config/Mac/MacEngine.ini`. Never put certificates, private keys, or notarization credentials in this repository.

## Linux x86_64

GitHub can build this without a local Unreal install. `.github/workflows/linux-build.yml` runs on every push to its listed branch and uploads `AshesOfHeaven-Linux`. It needs one repository secret, `EPIC_GHCR_TOKEN`: a classic GitHub token with only `read:packages`, from an account that is linked to an Epic Games account and has joined the EpicGames organisation.

```bash
mkdir -p ~/Games/AshesOfHeaven && tar --zstd -xf AshesOfHeaven-Linux.tar.zst -C ~/Games/AshesOfHeaven
~/Games/AshesOfHeaven/play-low-spec.sh
```

`AH_QUALITY=2 ~/Games/AshesOfHeaven/play-low-spec.sh` raises the settings: 0 is the lowest and the default, 3 is full quality. `AshesOfHeaven.sh` starts the game at normal settings. On a Linux machine with UE 5.8 installed, `UE_ROOT=/path/to/UE CLIENT_CONFIG=Development ./Scripts/Build-Linux.sh` makes the same package. SM6 and SM5 shaders are cooked: a modern graphics card gets Nanite and virtual shadow maps, an older one falls back to SM5 by itself; see `Config/Linux/LinuxEngine.ini`.

### Releases

`.github/workflows/release.yml` turns every push to `main` into a release. It builds the finished game (`Shipping`) for Linux with the steps above, runs all tests, puts the game into a `.deb` installer (`Scripts/linux/make-installer.sh`), installs that on a clean Ubuntu computer, starts it there, photographs it and removes it again (`Scripts/ci/try-installer.sh`). At the same time `.github/workflows/windows-build.yml` builds the game for Windows, makes its installer and tries that on a clean Windows computer (`Scripts/ci/Try-WindowsInstaller.ps1`). `.github/workflows/mac-build.yml` does the same for Macs with one of Apple's processors: it makes the disk image, signed with the keys of the environment `apple`, and tries it on a clean Mac (`Scripts/ci/try-mac-installer.sh`). That Mac is a virtual one whose graphics Unreal does not accept, so the game starts there without any: how it looks has to be seen on a real Mac. "Try the Mac installer", started by hand with the number of a release run, tries the disk image of that run again without building the game. Epic has no ready engine for these two, so theirs comes from a private store, which the secret `STORE_TOKEN` may read. Only when all three have passed does the workflow publish `v0.1.<run number>` with the three installers under Releases. When a step fails nothing is published. A push that arrives while the one before is being built takes its place.

Started by hand from the Actions page, the workflow does the same without publishing; the installers are then among the run's artifacts. To make one for Linux from a package on this computer: `Scripts/linux/make-installer.sh <package folder> 0.1.0 <output folder>`.

The Linux installer puts the game into `/opt/ashes-of-heaven` with two menu entries, the second for low graphics. Saves and settings are in `~/.config/Epic/AshesOfHeaven/Saved` and stay when the game is updated or removed. A Shipping build ignores the engine's `-dpcvars` switch, so the game reads it itself (`UAHPlatformManagerSubsystem::ApplyStartSettings`).

## Android ARM64

Requirements: Android SDK/NDK versions selected by the installed UE 5.8 Android toolchain, `adb`, and `ANDROID_HOME` or `ANDROID_SDK_ROOT`.

```bash
export UE_ROOT='/Users/Shared/Epic Games/UE_5.8'
export ANDROID_SDK_ROOT="$ANDROID_HOME"
./Scripts/Build-Android.sh
adb install -r Builds/Android/**/AshesOfHeaven-arm64.apk
```

The normal run produces an ARM64 testing APK. For a store/distribution run, configure the secure Android keystore in the Unreal project/build environment and set `AH_ANDROID_AAB=1` and `ANDROID_KEYSTORE`; the distribution archive is staged under `Builds/Android/AAB`. Keystore passwords and store credentials must be injected by CI secrets, never committed.

## iOS/iPadOS

Requirements: macOS, Xcode, UE 5.8 iOS toolchain, a valid Apple signing identity, provisioning profile, and team configuration for a signed IPA.

```bash
export UE_ROOT='/Users/Shared/Epic Games/UE_5.8'
./Scripts/Build-iOS.sh
```

For a signed distribution build, provide the external environment and rerun:

```bash
export AH_IOS_DISTRIBUTION=1
export AH_IOS_TEAM_ID='YOUR_TEAM_ID'
export AH_IOS_PROVISIONING_PROFILE='YOUR_PROFILE_NAME'
./Scripts/Build-iOS.sh
```

Install development builds through Xcode or `devicectl`; distribute signed builds through TestFlight/App Store. The current project intentionally does not contain Apple certificates, private keys, profiles, or team secrets.

## Validation and CI entry point

```bash
./Scripts/Validate-CrossPlatform.sh
```

After compiling an Editor target, the combat subsystem verification commandlet can be run headlessly:

```bash
"$UE_ROOT/Engine/Binaries/Mac/UnrealEditor-Cmd" AshesOfHeaven.uproject \
  -run=AHCombatVerificationCommandlet -unattended -nop4 -nosplash -nullrhi -nosound
```

It checks health damage, armor absorption timing, ammo/reload transfer, grenade inventory, objective transitions, checkpoint serialization, and faction hostility. Restart the editor before running it if the editor has an older hot-reloaded project module loaded.

The current verification run covers 15 checks, including the combat/checkpoint checks, the complete 21-stage Chapter One graph, the 17-objective Chapter One chain, countdown/narrative state, and `AshesOfHeaven.Presentation.AssetManifest`.

To run the complete project automation suite after compiling the Editor target:

```bash
"$UE_ROOT/Engine/Binaries/Mac/UnrealEditor-Cmd" AshesOfHeaven.uproject \
  -ExecCmds="Automation RunTests AshesOfHeaven;Quit" \
  -TestExit="Automation Test Queue Empty" -unattended -nop4 -nosplash \
  -nullrhi -nosound -stdout -FullStdOutLogOutput
```

On 2026-08-22 this returned 16 discovered tests, 16 successes, and exit code 0. The packaged Mac smoke command is:

```bash
./Builds/macOS/AshesOfHeaven.app/Contents/MacOS/AshesOfHeaven-Mac-Shipping \
  -windowed -ResX=1024 -ResY=576 -nosound
```

This was verified without Null RHI as a process-level normal-renderer launch. It is not a substitute for human interaction testing.

An Unreal-equipped runner should invoke the platform script for its host platform, then run automated tests and archive the output. CI must keep Windows, macOS, Android, and iOS jobs separate because Unreal/SDK/signing toolchains are not interchangeable.
