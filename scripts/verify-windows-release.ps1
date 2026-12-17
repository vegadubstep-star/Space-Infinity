$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$release = Join-Path $root 'release'
$project = Get-Content (Join-Path $root 'native-vst3/CMakeLists.txt') -Raw
if ($project -notmatch 'project\(SpaceInfinity VERSION ([0-9]+\.[0-9]+\.[0-9]+)') { throw 'Missing project version.' }
$version = $Matches[1]
$setup = @(Get-ChildItem -LiteralPath $release -Filter '*_Setup.exe')
$archive = @(Get-ChildItem -LiteralPath $release -Filter '*_VST3.zip')
if ($setup.Count -ne 1 -or $archive.Count -ne 1) { throw 'Expected one installer and one VST3 archive.' }
Write-Host '1. Both release files exist.'
$temp = Join-Path $env:RUNNER_TEMP ('space-infinity-' + [guid]::NewGuid())
$ownerPreset = $null
$ownerSample = $null
try {
    Expand-Archive -LiteralPath $archive[0].FullName -DestinationPath $temp
    $bundle = Join-Path $temp 'SPACE INFINITY.vst3'
    $modulePath = 'Contents\x86_64-win\SPACE INFINITY.vst3'
    $binary = Join-Path $bundle $modulePath
    if (-not (Test-Path -LiteralPath $binary -PathType Leaf)) { throw 'VST3 archive has an invalid bundle layout.' }
    Write-Host '2. The manual archive contains the Windows x64 VST3 module.'
    $manifest = Get-Content -LiteralPath (Join-Path $bundle 'Contents\Resources\moduleinfo.json') -Raw | ConvertFrom-Json
    if ($manifest.Name -ne 'SPACE INFINITY' -or $manifest.Classes.Count -lt 1) { throw 'Invalid VST3 manifest.' }
    if ($manifest.Version -ne $version) { throw "VST3 manifest version differs from $version." }
    Write-Host '3. The VST3 manifest identifies the plugin and lists its classes.'
    $log = Join-Path $temp 'setup.log'
    $setupArgs = '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /LOG="' + $log + '"'
    $install = Start-Process -FilePath $setup[0].FullName -ArgumentList $setupArgs -Wait -PassThru
    if ($install.ExitCode -ne 0) { Get-Content -LiteralPath $log; throw "Installer exit $($install.ExitCode)." }
    $installedVersion = Get-ItemProperty -LiteralPath 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\OrbitalAudio.SpaceInfinity.VST3_is1'
    if ($installedVersion.DisplayVersion -ne $version) { throw "Installed application version differs from $version." }
    Write-Host '4. The installer ran successfully.'
    $installed = Join-Path $env:CommonProgramFiles 'VST3\SPACE INFINITY.vst3'
    $installedBinary = Join-Path $installed $modulePath
    if (-not (Test-Path -LiteralPath $installedBinary -PathType Leaf)) { throw 'Installer did not populate the standard VST3 directory.' }
    Write-Host '5. The plugin was installed in the standard VST3 directory.'
    if ((Get-FileHash -LiteralPath $binary).Hash -ne (Get-FileHash -LiteralPath $installedBinary).Hash) { throw 'Installed and archived binaries differ.' }
    Write-Host '6. The installed binary matches the manual VST3 archive byte for byte.'
    if ([version]$version -ge [version]'0.9.14') {
        foreach ($notice in @('ATTRIBUTION.md','SALAMANDER-CC-BY-3.0.txt','VSCO-CC0-1.0.txt','DIGITAL_PIANO_PROVENANCE.json','FLUTE_PROVENANCE.json')) {
            $relative = "Contents/Resources/Licenses/$notice"
            if (-not (Test-Path -LiteralPath (Join-Path $installed $relative)) -or
                (Get-FileHash -LiteralPath (Join-Path $bundle $relative)).Hash -ne
                (Get-FileHash -LiteralPath (Join-Path $installed $relative)).Hash) { throw "Missing or changed installed recording credit: $notice" }
        }
    }
    if ([version]$version -ge [version]'0.9.23') {
        $relative = 'Contents/Resources/Space-Infinity-Factory-Batch.zip'
        $installedBank = Join-Path $installed $relative
        $archiveBank = Join-Path $bundle $relative
        if (-not (Test-Path -LiteralPath $installedBank) -or -not (Test-Path -LiteralPath $archiveBank)) { throw 'Premium factory bank is missing from installer or portable VST3.' }
        if ((Get-FileHash -LiteralPath $installedBank).Hash -ne (Get-FileHash -LiteralPath $archiveBank).Hash) { throw 'Installed and archived premium factory banks differ.' }
        Write-Host 'Premium factory bank matches the portable VST3.'
    }
    $oldFactory = Join-Path $installed 'Contents/Resources/Space-Infinity-Factory-Library.zip'
    if (Test-Path -LiteralPath $oldFactory) { throw 'The installer retained the old factory sidecar.' }
    [IO.File]::WriteAllText($oldFactory, 'Previous factory library marker')
    # Exercise a real in-place upgrade, including obsolete bundle content and
    # user data outside the managed plug-in. Do not uninstall first: that would
    # conceal the upgrade behaviour the owner will actually encounter.
    $ownerRoot = Join-Path $env:APPDATA 'Orbital Audio\Space Infinity'
    $presetRoot = Join-Path $ownerRoot 'Presets'
    $sampleRoot = Join-Path $ownerRoot 'Samples'
    New-Item -ItemType Directory -Path $presetRoot,$sampleRoot -Force | Out-Null
    $token = [guid]::NewGuid().ToString('N')
    $ownerPreset = Join-Path $presetRoot "Upgrade-owner-$token.sipreset"
    $ownerSample = Join-Path $sampleRoot "Upgrade-owner-$token.wav"
    [IO.File]::WriteAllText($ownerPreset, 'Owner preset preservation marker')
    [IO.File]::WriteAllText($ownerSample, 'Owner sample preservation marker')
    $presetHash = (Get-FileHash -LiteralPath $ownerPreset).Hash
    $sampleHash = (Get-FileHash -LiteralPath $ownerSample).Hash
    $obsolete = Join-Path $installed 'Contents\Resources\obsolete-previous-version.dat'
    [IO.File]::WriteAllText($obsolete, 'Must be removed on upgrade')
    # An exclusive host-like lock must stop the upgrade BEFORE deleting files.
    $lock = [IO.File]::Open($installedBinary, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::None)
    try {
        $blocked = Start-Process -FilePath $setup[0].FullName -ArgumentList $setupArgs -Wait -PassThru
        if ($blocked.ExitCode -eq 0) { throw 'Installer accepted a locked plug-in binary.' }
        if (-not (Test-Path -LiteralPath $obsolete)) { throw 'Blocked upgrade deleted files before checking the host lock.' }
    } finally { $lock.Dispose() }
    if ((Get-FileHash -LiteralPath $binary).Hash -ne (Get-FileHash -LiteralPath $installedBinary).Hash) { throw 'Blocked upgrade altered the installed binary.' }
    $upgrade = Start-Process -FilePath $setup[0].FullName -ArgumentList $setupArgs -Wait -PassThru
    if ($upgrade.ExitCode -ne 0) { Get-Content -LiteralPath $log; throw "Upgrade exit $($upgrade.ExitCode)." }
    if ((Test-Path -LiteralPath $obsolete) -or (Test-Path -LiteralPath $oldFactory)) { throw 'Upgrade retained obsolete previous-version files.' }
    if ((Get-FileHash -LiteralPath $binary).Hash -ne (Get-FileHash -LiteralPath $installedBinary).Hash) { throw 'Upgrade did not replace the previous module correctly.' }
    if ((Get-FileHash -LiteralPath $ownerPreset).Hash -ne $presetHash -or (Get-FileHash -LiteralPath $ownerSample).Hash -ne $sampleHash) { throw 'Upgrade altered owner presets or recordings.' }
    Write-Host '7. In-place upgrade removed obsolete files, blocked an in-use module without damage, and preserved owner presets/samples.'
    $uninstallRoot = Join-Path $env:ProgramData 'Orbital Audio\SPACE INFINITY\Uninstall'
    $uninstaller = @(Get-ChildItem -LiteralPath $uninstallRoot -Filter 'unins*.exe')
    if ($uninstaller.Count -ne 1) { throw 'Expected one uninstaller.' }
    $uninstall = Start-Process -FilePath $uninstaller[0].FullName -ArgumentList '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART' -Wait -PassThru
    if ($uninstall.ExitCode -ne 0 -or (Test-Path -LiteralPath $installedBinary)) { throw 'Uninstall did not remove the VST3.' }
    if ((Get-FileHash -LiteralPath $ownerPreset).Hash -ne $presetHash -or (Get-FileHash -LiteralPath $ownerSample).Hash -ne $sampleHash) { throw 'Uninstall altered owner presets or recordings.' }
    Write-Host '8. The uninstaller removed the installed VST3 and kept owner presets/samples.'
    if ([version]$version -ge [version]'0.9.17') {
        $smoke = Join-Path $root 'native-vst3/build/SpaceInfinitySmoke_artefacts/Release/SpaceInfinitySmoke.exe'
        $retirement = Join-Path $root 'native-vst3/Presets/FactoryRetirement.json'
        & $smoke --installed-bank-tests $retirement
        if ($LASTEXITCODE -ne 0) { throw "Factory bank and native browser verification failed: $LASTEXITCODE" }
    }
    if ([version]$version -ge [version]'0.9.18') {
        & $smoke --low-weight-tests
        if ($LASTEXITCODE -ne 0) { throw "Low Weight DSP verification failed: $LASTEXITCODE" }
    }
    if ([version]$version -ge [version]'0.9.19') {
        & $smoke --sample-pan-tests
        if ($LASTEXITCODE -ne 0) { throw "Independent sample pan verification failed: $LASTEXITCODE" }
    }
    if ([version]$version -ge [version]'0.9.20') {
        & $smoke --ensemble-unison-tests
        if ($LASTEXITCODE -ne 0) { throw "Ensemble unison verification failed: $LASTEXITCODE" }
    }
} finally {
    foreach ($marker in @($ownerPreset,$ownerSample)) { if ($marker -and (Test-Path -LiteralPath $marker)) { Remove-Item -LiteralPath $marker -Force } }
    if (Test-Path -LiteralPath $temp) { Remove-Item -LiteralPath $temp -Recurse -Force }
}
