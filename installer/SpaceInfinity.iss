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
AppPublisher=Orbital Trance
AppPublisherURL=https://orbitaltrance.com
AppSupportURL=https://orbitaltrance.com
AppCopyright=Orbital Trance
VersionInfoCompany=Orbital Trance
VersionInfoDescription=SPACE INFINITY synthesiser setup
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
WizardSizePercent=115
SetupIconFile=Assets\InfinitySetup.ico
UninstallDisplayIcon={commonappdata}\Orbital Audio\SPACE INFINITY\Uninstall\InfinitySetup.ico
WizardImageFile=Assets\WizardSidebar.bmp
WizardSmallImageFile=Assets\WizardHeader.bmp
WizardImageStretch=yes
WizardImageBackColor=$16100A
DisableWelcomePage=no
DisableFinishedPage=no
InfoBeforeFile=Assets\BeforeInstall.txt
CloseApplications=no

[Messages]
WelcomeLabel1=SPACE INFINITY
WelcomeLabel2=The Orbital Trance synthesiser.%n%n400 factory sounds for trance, hard trance and Makina, ready inside the instrument.%n%nClose FL Studio and any other audio applications before continuing.
FinishedHeadingLabel=Your next idea starts here.
FinishedLabel=SPACE INFINITY is installed.%n%nOpen your DAW, rescan its VST3 plug-ins and load SPACE INFINITY. The 400-sound library is available automatically; no preset import is needed.

[Files]
Source: "Assets\InfinitySetup.ico"; DestDir: "{commonappdata}\Orbital Audio\SPACE INFINITY\Uninstall"; Flags: ignoreversion
Source: "..\native-vst3\Samples\THIRD_PARTY_SAMPLES.md"; DestDir: "{app}\SPACE INFINITY.vst3\Contents\Resources\Licenses"; Flags: ignoreversion
Source: "..\native-vst3\Samples\CC0-1.0.txt"; DestDir: "{app}\SPACE INFINITY.vst3\Contents\Resources\Licenses"; Flags: ignoreversion
Source: "..\native-vst3\Assets\Fonts\OFL.txt"; DestDir: "{app}\Licenses"; DestName: "Barlow-OFL.txt"; Flags: ignoreversion
Source: "..\native-vst3\Assets\Fonts\BarlowCondensed-OFL.txt"; DestDir: "{app}\Licenses"; Flags: ignoreversion
Source: "..\native-vst3\Assets\Fonts\IBMPlexMono-OFL.txt"; DestDir: "{app}\Licenses"; Flags: ignoreversion
Source: "{#Vst3Bundle}\*"; DestDir: "{app}\SPACE INFINITY.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
