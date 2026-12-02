; NexGen by OCR Audio - Windows installer (Inno Setup 6)
;
; Build:  iscc /DAppVersion=0.5.0 /DSourceDir=..\..\dist\Windows installer\windows\NexGen.iss
; (the builder's "Build Windows installer" button and the cloud build do this for you)
;
; SourceDir must contain:  NexGen.vst3\ and NexGen.exe  (the sound bank ships separately)

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef SourceDir
  #define SourceDir "..\..\dist\Windows"
#endif
#ifndef OutputDir
  #define OutputDir "..\..\dist\Installers"
#endif

[Setup]
; Never change this AppId: Windows uses it to recognise upgrades of the same product.
AppId={{9E1DD11A-B052-4BF7-8AFC-A610D148B354}
AppName=NexGen
AppVersion={#AppVersion}
AppVerName=NexGen {#AppVersion}
AppPublisher=OCR Audio
AppCopyright=Copyright (C) OCR Audio
VersionInfoVersion={#AppVersion}
VersionInfoCompany=OCR Audio
VersionInfoDescription=NexGen installer
DefaultDirName={autopf}\OCR Audio\NexGen
DefaultGroupName=OCR Audio\NexGen
DisableProgramGroupPage=yes
OutputDir={#OutputDir}
OutputBaseFilename=NexGen-{#AppVersion}-Windows-Setup
SetupIconFile=nexgen.ico
UninstallDisplayIcon={app}\NexGen.exe
UninstallDisplayName=NexGen by OCR Audio
WizardStyle=modern
WizardImageFile=wizard_large.bmp,wizard_large_2x.bmp
WizardSmallImageFile=wizard_small.bmp,wizard_small_2x.bmp
Compression=lzma2/fast
SolidCompression=no
PrivilegesRequired=admin
ArchitecturesAllowed=x64
ArchitecturesInstallIn64BitMode=x64
CloseApplications=yes

[Messages]
WelcomeLabel1=Welcome to NexGen by OCR Audio
WelcomeLabel2=This will install NexGen {#AppVersion} - the PCM sound module for dark trap, drill and boom bap.%n%nThe VST3 plugin (with its full sound bank built in) goes into the standard VST3 folder, so FL Studio, Ableton Live, Cubase, Studio One, Reaper and Bitwig find it automatically.%n%nPlease close your DAW before continuing.

[Types]
Name: "full";   Description: "Full installation (recommended)"
Name: "custom"; Description: "Custom installation"; Flags: iscustom

[Components]
Name: "vst3";       Description: "VST3 plugin  (C:\Program Files\Common Files\VST3)"; Types: full custom; Flags: fixed
Name: "standalone"; Description: "Standalone app (use NexGen without a DAW)";       Types: full

[Files]
; Plugins only - the sound bank is a separate download, installed from inside NexGen (BANK > Install bank file)
Source: "{#SourceDir}\NexGen.vst3\*"; DestDir: "{commoncf64}\VST3\NexGen.vst3"; Components: vst3; Excludes: "NexGen.ngbank"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#SourceDir}\NexGen.exe";    DestDir: "{app}";                          Components: standalone; Flags: ignoreversion

[Icons]
Name: "{group}\NexGen";           Filename: "{app}\NexGen.exe"; Components: standalone
Name: "{group}\Uninstall NexGen"; Filename: "{uninstallexe}"

[Run]
Filename: "{app}\NexGen.exe"; Description: "Open the NexGen standalone app now"; Components: standalone; Flags: nowait postinstall skipifsilent unchecked

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\NexGen.vst3"
