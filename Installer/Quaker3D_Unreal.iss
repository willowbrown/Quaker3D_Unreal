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

[Icons]
Name: "{group}\{#AppName}"; Filename: "{app}\{#AppExe}"
Name: "{group}\Uninstall {#AppName}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppExe}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#AppExe}"; Description: "Start {#AppName}"; Flags: nowait postinstall skipifsilent
