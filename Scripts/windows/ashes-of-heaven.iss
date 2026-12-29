; The installer for Windows. Make-Installer.ps1 calls this with the version and the folders.
#define Page "https://github.com/sarollahi/AshesOfHeaven"
; Everything down, on DirectX 11, as Scripts/linux/play-low-spec.sh does it on Linux.
#define Low "-dx11 -windowed -ResX=1280 -ResY=720 -dpcvars=sg.ResolutionQuality=60,sg.ViewDistanceQuality=0,sg.AntiAliasingQuality=0,sg.ShadowQuality=0,sg.GlobalIlluminationQuality=0,sg.ReflectionQuality=0,sg.PostProcessQuality=0,sg.TextureQuality=0,sg.EffectsQuality=0,sg.FoliageQuality=0,sg.ShadingQuality=0,r.AntiAliasingMethod=2"

[Setup]
; Never change this: it is how a newer installer finds the older version.
AppId={{103A7834-1D5B-4E4C-BC68-634AA92A0514}
AppName=Ashes of Heaven
AppVersion={#Version}
AppPublisher=sarollahi
AppPublisherURL={#Page}
AppSupportURL={#Page}/issues
AppUpdatesURL={#Page}/releases
AppCopyright=Ashes of Heaven uses Unreal® Engine. Unreal® is a trademark or registered trademark of Epic Games, Inc. in the United States of America and elsewhere.
DefaultDirName={autopf}\Ashes of Heaven
DisableProgramGroupPage=yes
DisableWelcomePage=no
UninstallDisplayName=Ashes of Heaven
UninstallDisplayIcon={app}\AshesOfHeaven.exe
SetupIconFile={#Icon}
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.19045
CloseApplications=yes
; The content of the game is packed already, so the strongest setting would only take longer.
Compression=lzma2/normal
SolidCompression=no
OutputDir={#Output}
OutputBaseFilename=AshesOfHeaven-{#Version}-Windows

[Tasks]
Name: desktop; Description: "Put a shortcut on the desktop"

[InstallDelete]
; Files of the older version that the new one no longer has.
Type: filesandordirs; Name: "{app}\AshesOfHeaven"; Check: IsUpdate
Type: filesandordirs; Name: "{app}\Engine"; Check: IsUpdate

[Files]
Source: "{#Package}\*"; DestDir: "{app}"; Excludes: "\Manifest_*.txt,*.pdb,\AshesOfHeaven\Saved"; Flags: recursesubdirs createallsubdirs ignoreversion
Source: "{#Notice}"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\Ashes of Heaven"; Filename: "{app}\AshesOfHeaven.exe"; Comment: "Lead the survivors out of Erebus"
Name: "{autoprograms}\Ashes of Heaven (low graphics)"; Filename: "{app}\AshesOfHeaven.exe"; Parameters: "{#Low}"; Comment: "For older graphics cards"
Name: "{autodesktop}\Ashes of Heaven"; Filename: "{app}\AshesOfHeaven.exe"; Tasks: desktop

[Run]
; Microsoft's libraries and DirectX, which the game cannot start without. It does nothing when they are there.
Filename: "{app}\Engine\Extras\Redist\en-us\UEPrereqSetup_x64.exe"; Parameters: "/install /quiet /norestart"; StatusMsg: "Installing what the game needs from Microsoft..."; Flags: skipifdoesntexist
Filename: "{app}\Engine\Extras\Redist\en-us\vc_redist.x64.exe"; Parameters: "/install /quiet /norestart"; StatusMsg: "Installing what the game needs from Microsoft..."; Flags: skipifdoesntexist
Filename: "{app}\AshesOfHeaven.exe"; Description: "Start Ashes of Heaven"; Flags: nowait postinstall skipifsilent

[Code]
{ Someone may choose a folder that is already in use, and its files are not ours to delete. }
function IsUpdate: Boolean;
begin
  Result := FileExists(ExpandConstant('{app}\AshesOfHeaven.exe'));
end;
