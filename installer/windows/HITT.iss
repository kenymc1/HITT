; Inno Setup script for HITT (Windows 10/11, 64-bit).
; Build: iscc /DMyVersion=0.4.1 /DBuildDir=C:\path\to\build installer\windows\HITT.iss

#ifndef MyVersion
  #define MyVersion "0.4.1"
#endif
#ifndef BuildDir
  #define BuildDir "..\..\build"
#endif
#define Art BuildDir + "\HITT_artefacts\Release"

[Setup]
AppId={{6F1D2A44-9C3B-4E8A-B7D1-48A1E2C9F001}
AppName=HITT
AppVersion={#MyVersion}
AppPublisher=McEastland Media Group
DefaultDirName={autopf}\McEastland Media Group\HITT
DefaultGroupName=HITT
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
OutputDir={#BuildDir}\installer
OutputBaseFilename=HITT-{#MyVersion}-windows
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName=HITT
SetupIconFile=hitt.ico
UninstallDisplayIcon={app}\HITT.exe

[Types]
Name: "full"; Description: "VST3 plugin and standalone app"
Name: "custom"; Description: "Choose what to install"; Flags: iscustom

[Components]
Name: "vst3"; Description: "HITT VST3 plugin (for Ableton Live)"; Types: full custom; Flags: fixed
Name: "app";  Description: "HITT standalone app"; Types: full

[Files]
; VST3 bundles go in the shared VST3 folder every DAW scans: C:\Program Files\Common Files\VST3
Source: "{#Art}\VST3\HITT.vst3\*"; DestDir: "{commoncf64}\VST3\HITT.vst3"; Components: vst3; Flags: recursesubdirs ignoreversion
Source: "{#Art}\Standalone\HITT.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion

[Icons]
Name: "{group}\HITT"; Filename: "{app}\HITT.exe"; Components: app
Name: "{group}\Uninstall HITT"; Filename: "{uninstallexe}"

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\HITT.vst3"
