; Inno Setup script for Quaker3D_Unreal. Build with make-installer.ps1 (needs the packaged Windows build in ..\..\Quaker3D_Unreal_Build\Windows)
#define AppName "Quaker 3D (Unreal)"
#define AppVersion "0.1"
#define AppExe "Quaker3D_Unreal.exe"

[Setup]
AppId={{B3E7A4D2-7C1F-4F58-9A6E-5D2C8E1F0A47}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher=Quaker
DefaultDirName={autopf}\{#AppName}
DefaultGroupName={#AppName}
UninstallDisplayIcon={app}\{#AppExe}
UninstallDisplayName={#AppName}
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
DisableProgramGroupPage=yes
OutputDir={#GetEnv("TEMP")}\q3dU_iss
OutputBaseFilename=Quaker3D_Unreal-Setup

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"

[Files]
Source: "{#GetEnv("Q3U_BUILD")}\*"; DestDir: "{app}"; Excludes: "*.pdb"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "..\ThirdParty-Rocketbox.txt"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\{#AppName}"; Filename: "{app}\{#AppExe}"
Name: "{group}\Uninstall {#AppName}"; Filename: "{uninstallexe}"
Name: "{group}\Dedicated Server - Co-op"; Filename: "{app}\{#AppExe}"; Parameters: "/Engine/Maps/Entry?listen -dedicated -nullrhi -nosound -nosplash -host=coop -level=1 -public"; Comment: "Runs a co-op game server with no window and no player of its own. Others join over the network. Listed in the online server list."
Name: "{group}\Dedicated Server - Deathmatch"; Filename: "{app}\{#AppExe}"; Parameters: "/Engine/Maps/Entry?listen -dedicated -nullrhi -nosound -nosplash -host=pvp -level=5 -public"; Comment: "Runs a deathmatch server with no window and no player of its own. Listed in the online server list."
Name: "{group}\Dedicated Server - Team Battle"; Filename: "{app}\{#AppExe}"; Parameters: "/Engine/Maps/Entry?listen -dedicated -nullrhi -nosound -nosplash -host=team -public"; Comment: "Runs a Team Battle server (bots fill empty classes) with no window and no player of its own. Listed in the online server list."
Name: "{group}\Stop Dedicated Server (closes all Quaker 3D)"; Filename: "{sys}\taskkill.exe"; Parameters: "/F /IM Quaker3D_Unreal.exe /IM Quaker3D_Unreal-Win64-Shipping.exe"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppExe}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#AppExe}"; Description: "Start {#AppName}"; Flags: nowait postinstall skipifsilent
