# Installs the game on this computer, starts it from its shortcut, photographs it and removes it
# again. Meant for a clean GitHub runner.
# Usage: Try-WindowsInstaller.ps1 <installer> <output folder> [-StandIn]
# -StandIn: the installer holds a small program instead of the game, so only the installing is tried.
param(
    [Parameter(Mandatory)][string]$Installer,
    [Parameter(Mandatory)][string]$Output,
    [switch]$StandIn
)
$ErrorActionPreference = 'Stop'
$Output = (New-Item -ItemType Directory -Force $Output).FullName
$Installer = (Resolve-Path $Installer).Path
$folder = "$env:ProgramFiles\Ashes of Heaven"
$menu = "$env:ProgramData\Microsoft\Windows\Start Menu\Programs"

function Install-Game {
    $setup = Start-Process $Installer -ArgumentList '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART', '/TASKS=desktop', "/LOG=`"$Output\install.log`"" -Wait -PassThru
    if ($setup.ExitCode -ne 0) { Get-Content "$Output\install.log" -Tail 20; throw "The installer ended with code $($setup.ExitCode)." }
}
function Stop-Game { Get-Process AshesOfHeaven* -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue }

Install-Game
$shell = New-Object -ComObject WScript.Shell
$links = "$menu\Ashes of Heaven.lnk", "$menu\Ashes of Heaven (low graphics).lnk", "$env:PUBLIC\Desktop\Ashes of Heaven.lnk"
foreach ($link in $links) {
    if (-not (Test-Path $link)) { throw "$link is not installed." }
    $target = $shell.CreateShortcut($link).TargetPath
    if (-not (Test-Path $target)) { throw "$link starts $target, which does not exist." }
}
$low = $shell.CreateShortcut($links[1]).Arguments
if ($low -notmatch 'dx11' -or $low -notmatch 'AntiAliasingMethod=2$') { throw "The options for low graphics are cut off: $low" }
if (Get-ChildItem $folder -Recurse -Include *.pdb, Manifest_*.txt) { throw 'Files for programmers are in the installer.' }

# A newer installer takes away what the new version no longer has.
$old = "$folder\AshesOfHeaven\left over.txt"
Set-Content $old 'from an older version'
Install-Game
if (Test-Path $old) { throw 'Installing over an older version leaves its files behind.' }

if ($StandIn) {
    $game = Start-Process $links[0] -PassThru
    if (-not $game.WaitForExit(20000)) { $game.Kill(); throw 'The program behind the shortcut did not end.' }
} else {
    Start-Process "$folder\AshesOfHeaven.exe" -ArgumentList "$low -AllowSoftwareRendering -nosound"
    Add-Type -AssemblyName System.Windows.Forms, System.Drawing
    $colours = 0
    $end = (Get-Date).AddMinutes(8)
    while ((Get-Date) -lt $end -and $colours -lt 2000) {
        Start-Sleep -Seconds 10
        if (-not (Get-Process AshesOfHeaven* -ErrorAction SilentlyContinue)) { throw 'The installed game stopped by itself.' }
        $size = [Windows.Forms.Screen]::PrimaryScreen.Bounds
        $picture = [Drawing.Bitmap]::new($size.Width, $size.Height)
        $pen = [Drawing.Graphics]::FromImage($picture)
        $pen.CopyFromScreen(0, 0, 0, 0, $picture.Size)
        $seen = [Collections.Generic.HashSet[int]]::new()
        for ($y = 0; $y -lt $size.Height; $y += 3) { for ($x = 0; $x -lt $size.Width; $x += 3) { $null = $seen.Add($picture.GetPixel($x, $y).ToArgb()) } }
        $colours = $seen.Count
        $picture.Save("$Output\installed-game.png")
        $pen.Dispose(); $picture.Dispose()
    }
    if ($colours -lt 2000) { throw "The installed game showed no picture within eight minutes ($colours colours)." }
    # It has to go on running, too.
    Start-Sleep -Seconds 30
    if (-not (Get-Process AshesOfHeaven* -ErrorAction SilentlyContinue)) { throw 'The installed game stopped after its first picture.' }
    Stop-Game
    Start-Sleep -Seconds 3
    if (-not (Test-Path "$env:LOCALAPPDATA\AshesOfHeaven\Saved")) { throw 'The game keeps no settings in the folder of the player.' }
}

$remove = Start-Process "$folder\unins000.exe" -ArgumentList '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART' -Wait -PassThru
if ($remove.ExitCode -ne 0) { throw "Removing the game ended with code $($remove.ExitCode)." }
Start-Sleep -Seconds 5
$left = @($links + $folder | Where-Object { Test-Path $_ })
if ($left) { throw "Removing the game leaves this behind: $($left -join ', ')" }
'Installed, installed again over it, started and removed.'
