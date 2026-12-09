; Pars Ofis Araçları - Inno Setup betiği
; Derleme: iscc /DPayloadDir="D:\ParsOfisAraclari" packaging\installer.iss
; (PayloadDir, windeployqt ile hazırlanmış dağıtım klasörüdür.)

#ifndef PayloadDir
  #error PayloadDir tanimli degil: iscc /DPayloadDir="<dagitim klasoru>" ...
#endif

#ifndef OutputDir
  #define OutputDir "..\dist"
#endif

#define AppName "Pars Ofis Araçları"
#ifndef AppVersion
  #define AppVersion "1.0.1"
#endif
#define AppPublisher "pars-sistem-yonetici"
#define AppExe "ParsOfisAraclari.exe"

[Setup]
AppId={{3E2B8F1A-7C4D-4A9E-B6F2-1D5C8A0E9B47}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher={#AppPublisher}
DefaultDirName={autopf}\Pars Ofis Araçları
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
OutputDir={#OutputDir}
OutputBaseFilename=Pars-Ofis-Araclari-Setup-{#AppVersion}
SetupIconFile=..\resources\app.ico
UninstallDisplayIcon={app}\{#AppExe}
LicenseFile=..\LICENSE
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog

[Languages]
Name: "turkish"; MessagesFile: "compiler:Languages\Turkish.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "{#PayloadDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\{#AppName}"; Filename: "{app}\{#AppExe}"
Name: "{group}\{cm:UninstallProgram,{#AppName}}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppExe}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#AppExe}"; Description: "{cm:LaunchProgram,{#AppName}}"; Flags: nowait postinstall skipifsilent
