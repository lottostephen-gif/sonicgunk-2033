; Sonicgunk 2033 Windows installer (Inno Setup 6)
;
; Build the app and fetch the instruments first (see README), then:
;   ISCC.exe installer\sonicgunk-2033.iss
;   ISCC.exe /DAppVersion=0.2.0 installer\sonicgunk-2033.iss
;
; Installs per user (no admin prompt) into %LOCALAPPDATA%\Programs\Sonicgunk 2033,
; with the bundled instruments in a Plugins folder next to the app.

#ifndef AppVersion
  #define AppVersion "0.6.0"
#endif

#define AppName   "Sonicgunk 2033"
#define AppExe    "Sonicgunk 2033.exe"
#define BuildDir  "..\build\SonoBus_artefacts\Release\Standalone"
#define RepoUrl   "https://github.com/lottostephen-gif/sonicgunk-2033"

[Setup]
; keep AppId fixed forever: it's how Windows recognises upgrades of this app
AppId={{3705F0B9-0ADB-4B80-AE20-F4B1A0E1E20C}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher=Sonicgunk 2033 contributors
AppPublisherURL={#RepoUrl}
AppSupportURL={#RepoUrl}/issues
AppUpdatesURL={#RepoUrl}/releases
DefaultDirName={autopf}\{#AppName}
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
; always the standard per-user folder: Cardinal's deepest file is ~165 characters
; below the app folder, so deep custom folders hit Windows' 260-character path limit
DisableDirPage=yes
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
WizardStyle=modern
LicenseFile=..\LICENSE
UninstallDisplayIcon={app}\{#AppExe}
UninstallDisplayName={#AppName}
CloseApplications=yes
RestartApplications=no
OutputDir=..\build\installer
OutputBaseFilename=Sonicgunk-2033-{#AppVersion}-Windows-Setup
Compression=lzma2
SolidCompression=yes
LZMANumBlockThreads=4
DiskSpanning=no

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; GroupDescription: "Shortcuts:"

[Files]
Source: "{#BuildDir}\{#AppExe}"; DestDir: "{app}"; Flags: ignoreversion

; bundled instruments (fetched by scripts\fetch-instruments.ps1)
Source: "{#BuildDir}\Plugins\Surge XT.vst3\*"; DestDir: "{app}\Plugins\Surge XT.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#BuildDir}\Plugins\SurgeXTData\*"; DestDir: "{app}\Plugins\SurgeXTData"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#BuildDir}\Plugins\CardinalSynth.vst3\*"; DestDir: "{app}\Plugins\CardinalSynth.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#BuildDir}\Plugins\INSTRUMENTS-LICENSES.txt"; DestDir: "{app}\Plugins"; Flags: ignoreversion

; licenses and credits
Source: "..\LICENSE"; DestDir: "{app}\licenses"; DestName: "Sonicgunk-2033-GPL-3.txt"; Flags: ignoreversion
Source: "..\LICENSE_EXCEPTION"; DestDir: "{app}\licenses"; DestName: "Sonicgunk-2033-GPL-exception.txt"; Flags: ignoreversion
Source: "..\fonts\OFL-Rajdhani.txt"; DestDir: "{app}\licenses"; Flags: ignoreversion
Source: "..\fonts\OFL-ChakraPetch.txt"; DestDir: "{app}\licenses"; Flags: ignoreversion
Source: "..\deps\asiosdk\LICENSE.txt"; DestDir: "{app}\licenses"; DestName: "ASIO-SDK-license.txt"; Flags: ignoreversion
Source: "..\README.md"; DestDir: "{app}"; DestName: "README.md"; Flags: ignoreversion

[InstallDelete]
; replace bundled instruments wholesale on upgrade, so removed files don't linger
Type: filesandordirs; Name: "{app}\Plugins\Surge XT.vst3"
Type: filesandordirs; Name: "{app}\Plugins\SurgeXTData"
Type: filesandordirs; Name: "{app}\Plugins\CardinalSynth.vst3"

[Icons]
Name: "{group}\{#AppName}"; Filename: "{app}\{#AppExe}"
Name: "{group}\Uninstall {#AppName}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppExe}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#AppExe}"; Description: "Start {#AppName} now"; Flags: nowait postinstall skipifsilent

[Code]
const
  // longest path below the app folder among the bundled files (Cardinal), plus a margin
  DeepestBundledPath = 170;
  MaxPath = 259;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  AppDir: String;
begin
  Result := '';
  AppDir := ExpandConstant('{app}');
  if Length(AppDir) + 1 + DeepestBundledPath > MaxPath then
    Result := 'The install folder' + #13#10 + AppDir + #13#10 +
              'is too deep: some bundled instrument files would go past Windows'' 260-character path limit. ' +
              'Please install to a shorter folder (the default one works).';
end;

[UninstallDelete]
; the app's settings in %APPDATA% are left alone, so a reinstall keeps them
Type: dirifempty; Name: "{app}\Plugins"
Type: dirifempty; Name: "{app}"
