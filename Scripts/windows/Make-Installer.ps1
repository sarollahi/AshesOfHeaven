# Puts a packaged Windows game into an installer.
# Usage: Make-Installer.ps1 <package folder> <version> <output folder>
# Prints the path of the installer. Needs Inno Setup 6.
param(
    [Parameter(Mandatory)][string]$Package,
    [Parameter(Mandatory)][string]$Version,
    [Parameter(Mandatory)][string]$Output
)
$ErrorActionPreference = 'Stop'
if ($Version -notmatch '^\d+(\.\d+)+$') { throw "'$Version' is not a version like 0.1.12." }
if (-not (Test-Path "$Package\AshesOfHeaven.exe")) { throw "No packaged game in $Package." }
$compiler = "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe"
if (-not (Test-Path $compiler)) { throw "Inno Setup 6 is not installed: https://jrsoftware.org/isinfo.php" }

$Package = (Resolve-Path $Package).Path
$Output = (New-Item -ItemType Directory -Force $Output).FullName
$icon = (Resolve-Path "$PSScriptRoot\..\..\Build\Windows\Application.ico").Path
$notice = (Resolve-Path "$PSScriptRoot\..\..\Build\NOTICE.txt").Path
& $compiler /Qp "/DVersion=$Version" "/DPackage=$Package" "/DOutput=$Output" "/DIcon=$icon" "/DNotice=$notice" "$PSScriptRoot\ashes-of-heaven.iss" | Out-Host
if ($LASTEXITCODE -ne 0) { throw "Inno Setup failed with code $LASTEXITCODE." }
"$Output\AshesOfHeaven-$Version-Windows.exe"
