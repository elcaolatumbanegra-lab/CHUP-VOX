; Instalador Windows (Inno Setup 6). Compilar después de generar el VST3.
[Setup]
AppName=CHUP VOZ
AppVersion=1.0.0
AppPublisher=Gil Audio
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DefaultGroupName=CHUP VOZ
OutputDir=..\dist
OutputBaseFilename=CHUPVOZ-1.0.0-Windows-x64
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
Uninstallable=yes
UninstallFilesDir={commonappdata}\CHUP VOZ

[Files]
Source: "..\build\ChupVoz_artefacts\Release\VST3\CHUP VOZ.vst3\*"; DestDir: "{commoncf64}\VST3\CHUP VOZ.vst3"; Flags: recursesubdirs ignoreversion
