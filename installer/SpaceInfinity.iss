#ifndef Vst3Bundle
  #error Pass /DVst3Bundle=<absolute path to the compiled SPACE INFINITY.vst3 folder>
#endif
#ifndef ReleaseDir
  #error Pass /DReleaseDir=<absolute output directory>
#endif
#ifndef InfinityVersion
  #error Pass /DInfinityVersion=<version from native-vst3/CMakeLists.txt>
#endif

[Setup]
AppId=OrbitalAudio.SpaceInfinity.VST3
AppName=SPACE INFINITY
AppVersion={#InfinityVersion}
AppPublisher=Orbital Audio
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DisableProgramGroupPage=yes
UninstallFilesDir={commonappdata}\Orbital Audio\SPACE INFINITY\Uninstall
OutputDir={#ReleaseDir}
OutputBaseFilename=SPACE_INFINITY_{#InfinityVersion}_Windows_x64_Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
CloseApplications=no

[Files]
Source: "..\native-vst3\Assets\Fonts\OFL.txt"; DestDir: "{app}\Licenses"; DestName: "Barlow-OFL.txt"; Flags: ignoreversion
Source: "..\native-vst3\Assets\Fonts\BarlowCondensed-OFL.txt"; DestDir: "{app}\Licenses"; Flags: ignoreversion
Source: "..\native-vst3\Assets\Fonts\IBMPlexMono-OFL.txt"; DestDir: "{app}\Licenses"; Flags: ignoreversion
Source: "{#Vst3Bundle}\*"; DestDir: "{app}\SPACE INFINITY.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
