[Setup]
AppId={{67EC8E80-22F9-4BAD-AFCA-12834DA0791C}
AppName=Globe
AppVersion={#AppVersion}
DefaultDirName={autopf}\Globe
DefaultGroupName=Globe
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputBaseFilename=globe-setup-{#AppVersion}
SetupIconFile={#SourceDir}\globe.ico
UninstallDisplayIcon={app}\Globe.exe
WizardStyle=modern
Compression=lzma2
SolidCompression=yes

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "pl"; MessagesFile: "compiler:Languages\Polish.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs

[Icons]
Name: "{group}\Globe"; Filename: "{app}\Globe.exe"; WorkingDir: "{app}"
Name: "{autodesktop}\Globe"; Filename: "{app}\Globe.exe"; WorkingDir: "{app}"; Tasks: desktopicon

[Run]
Filename: "{app}\Globe.exe"; WorkingDir: "{app}"; Description: "{cm:LaunchProgram,Globe}"; Flags: nowait postinstall skipifsilent
