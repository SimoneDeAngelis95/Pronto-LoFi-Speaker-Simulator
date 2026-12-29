[Setup]
AppId=com.simonedeangelis.pronto.vst3
AppName=Pronto
AppPublisher=Simone De Angelis
AppVersion={#Version}
VersionInfoVersion={#Version}.0
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
DefaultDirName={commonpf64}\Pronto
DisableDirPage=yes
DisableProgramGroupPage=yes
LicenseFile=..\LICENSE
OutputDir=..\dist
OutputBaseFilename=Pronto-{#Version}-Windows-x64
Compression=lzma2
SolidCompression=yes
PrivilegesRequired=admin

[Files]
Source: "..\build\release\Pronto_artefacts\Release\VST3\Pronto.vst3\*"; DestDir: "{commoncf64}\VST3\Pronto.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
