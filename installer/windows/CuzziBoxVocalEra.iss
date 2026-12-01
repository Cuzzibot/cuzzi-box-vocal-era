; Cuzzi Box Vocal Era - Inno Setup 6 script (scaffolding: not run, not signed)
; Build: iscc /DSourceDir="build\CuzziBoxVocalEra_artefacts\Release" /DAppVersion=0.1.0 installer\windows\CuzziBoxVocalEra.iss

#ifndef AppVersion
  #define AppVersion "0.1.0"
#endif
#ifndef SourceDir
  #define SourceDir "..\..\build\CuzziBoxVocalEra_artefacts\Release"
#endif
#define AppName "Cuzzi Box Vocal Era"
#define Company "Cuzzi Box"

[Setup]
; keep this AppId fixed for every release so upgrades replace the old install
AppId={{6B0E8B1C-4F2A-4C47-9E9B-2C7A1D3E5F60}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher={#Company}
DefaultDirName={commonpf64}\{#Company}\{#AppName}
DefaultGroupName={#Company}
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
OutputDir=..\..\installer-out
OutputBaseFilename=CuzziBox-VocalEra-{#AppVersion}-Windows-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
LicenseFile=..\EULA-PLACEHOLDER.txt
UninstallDisplayName={#AppName}

[Types]
Name: "full"; Description: "VST3 + Standalone + manual"
Name: "custom"; Description: "Choose components"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3 plug-in (Common Files\VST3)"; Types: full custom; Flags: fixed
Name: "standalone"; Description: "Standalone app"; Types: full
Name: "manual"; Description: "User manual (PDF)"; Types: full

[Files]
; the .vst3 is a bundle folder on Windows: copy it recursively
Source: "{#SourceDir}\VST3\{#AppName}.vst3\*"; DestDir: "{commoncf64}\VST3\{#AppName}.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#SourceDir}\Standalone\{#AppName}.exe"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion skipifsourcedoesntexist
Source: "..\..\docs\CuzziBox-VocalEra-Manual.pdf"; DestDir: "{app}"; Components: manual; Flags: ignoreversion

[Icons]
Name: "{group}\{#AppName}"; Filename: "{app}\{#AppName}.exe"; Components: standalone
Name: "{group}\{#AppName} Manual"; Filename: "{app}\CuzziBox-VocalEra-Manual.pdf"; Components: manual

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\{#AppName}.vst3"
; user presets in Documents\Cuzzi Box are deliberately left alone
