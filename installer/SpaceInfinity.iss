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
; Keep this identity stable: upgrades update the same installed application.
AppName=Infinity
AppVersion={#InfinityVersion}
AppPublisher=Orbital Trance
AppPublisherURL=https://orbitaltrance.com
AppSupportURL=https://orbitaltrance.com
AppCopyright=Orbital Trance
VersionInfoCompany=Orbital Trance
VersionInfoDescription=Infinity synthesiser setup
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
RestartApplications=no

[Messages]
WelcomeLabel1=INFINITY
WelcomeLabel2=The Orbital Trance synthesiser.%n%n60 new factory sounds for trance, Makina and expressive instruments, ready inside the instrument.%n%nSetup replaces the previous installed version and removes its obsolete plug-in files. Your saved presets, samples and projects are kept.%n%nClose FL Studio and any other audio applications before continuing.
FinishedHeadingLabel=Your next idea starts here.
FinishedLabel=Infinity is installed.%n%nOpen your DAW, rescan its VST3 plug-ins and load Infinity. Your factory presets, including the pads and drones, are available automatically. Use Load Bank in the preset browser to add other Infinity bank ZIPs.

[InstallDelete]
; Delete only the managed plug-in bundle, never its parent VST3 directory or
; any user data. This removes resources and binaries dropped by a newer build.
Type: filesandordirs; Name: "{app}\SPACE INFINITY.vst3"

[Files]
Source: "Assets\InfinitySetup.ico"; DestDir: "{commonappdata}\Orbital Audio\SPACE INFINITY\Uninstall"; Flags: ignoreversion
Source: "..\native-vst3\Samples\THIRD_PARTY_SAMPLES.md"; DestDir: "{app}\SPACE INFINITY.vst3\Contents\Resources\Licenses"; Flags: ignoreversion
Source: "..\native-vst3\Samples\CC0-1.0.txt"; DestDir: "{app}\SPACE INFINITY.vst3\Contents\Resources\Licenses"; Flags: ignoreversion
Source: "..\native-vst3\Assets\Fonts\OFL.txt"; DestDir: "{app}\Licenses"; DestName: "Barlow-OFL.txt"; Flags: ignoreversion
Source: "..\native-vst3\Assets\Fonts\BarlowCondensed-OFL.txt"; DestDir: "{app}\Licenses"; Flags: ignoreversion
Source: "..\native-vst3\Assets\Fonts\IBMPlexMono-OFL.txt"; DestDir: "{app}\Licenses"; Flags: ignoreversion
Source: "{#Vst3Bundle}\*"; DestDir: "{app}\SPACE INFINITY.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{src}\Space-Infinity-Factory-Library.zip"; DestDir: "{app}\SPACE INFINITY.vst3\Contents\Resources"; Flags: external skipifsourcedoesntexist ignoreversion

[Code]
function OpenPluginForReplacement(FileName: String; DesiredAccess, ShareMode,
  SecurityAttributes, CreationDisposition, Flags, TemplateFile: LongWord): LongWord;
  external 'CreateFileW@kernel32.dll stdcall';
function ClosePluginHandle(Handle: LongWord): Boolean;
  external 'CloseHandle@kernel32.dll stdcall';

function CheckExistingPlugin(Path: String): String;
var
  Handle: LongWord;
  Entry: TFindRec;
begin
  Result := '';
  if FileExists(Path) then
  begin
    { Check before InstallDelete can remove anything. Never force-close a DAW
      with an unsaved project, and never leave half an old bundle installed. }
    Handle := OpenPluginForReplacement(Path, $C0000000, 0, 0, 3, $80, 0);
    if Handle = $FFFFFFFF then
    begin
      Log('Cannot exclusively open previous plug-in file: ' + Path);
      Result := 'Infinity cannot replace a previous plug-in file. ' +
        'Close FL Studio and other audio applications, then retry Setup. ' +
        'If it is still blocked, check that the plug-in folder is writable.';
    end
    else ClosePluginHandle(Handle);
  end
  else if DirExists(Path) and FindFirst(AddBackslash(Path) + '*', Entry) then
  begin
    try
      repeat
        if (Entry.Name <> '.') and (Entry.Name <> '..') then
          Result := CheckExistingPlugin(AddBackslash(Path) + Entry.Name);
      until (Result <> '') or not FindNext(Entry);
    finally
      FindClose(Entry);
    end;
  end;
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  Result := CheckExistingPlugin(ExpandConstant('{app}\SPACE INFINITY.vst3'));
end;
