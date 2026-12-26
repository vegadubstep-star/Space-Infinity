$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$release = Join-Path $root 'release'
$audit = Join-Path $release 'audit'
$old = Get-ChildItem -Path (Join-Path $release 'rollback0927') -Recurse -Filter 'SPACE_INFINITY_0.9.27_Windows_x64_Setup.exe'
$oldPort = Get-ChildItem -Path (Join-Path $release 'rollback0927') -Recurse -Filter 'SPACE_INFINITY_0.9.27_Windows_x64_VST3.zip'
$new = Get-Item (Join-Path $release 'SPACE_INFINITY_0.9.28_Windows_x64_Setup.exe')
$newPort = Get-Item (Join-Path $release 'SPACE_INFINITY_0.9.28_Windows_x64_VST3.zip')
if (@($old).Count -ne 1 -or @($oldPort).Count -ne 1) { throw 'Missing uniquely identified original rollback installer/portable.' }
$proof = Get-ChildItem -Path (Join-Path $release 'rollback0927') -Recurse -Filter 'Provenance.json'
if (@($proof).Count -ne 1) { throw 'Missing old native Windows provenance.' }
$p = Get-Content -LiteralPath $proof.FullName -Raw | ConvertFrom-Json
if ($p.commit -ne 'ebf805e2f38e2148f35be90212158c2ee6ec4cd8' -or "$($p.workflow_run)" -ne '50499417813' -or $p.platform -ne 'windows' -or $p.native_factory_passed -ne 119 -or $p.native_ctest_passed -ne 55) { throw 'Unexpected original rollback provenance.' }
if ((Get-FileHash $old.FullName).Hash.ToLower() -ne $p.setup_sha256 -or (Get-FileHash $oldPort.FullName).Hash.ToLower() -ne $p.portable_sha256) { throw 'Old installation artifacts do not match verified provenance.' }
$hostExe = Join-Path $root 'native-vst3/build/SpaceInfinityExperimentalStateHost_artefacts/Release/SpaceInfinityExperimentalStateHost.exe'
if (!(Test-Path -LiteralPath $hostExe)) { throw 'Missing actual installed VST3 host test executable.' }
$installed = Join-Path $env:CommonProgramFiles 'VST3\SPACE INFINITY.vst3'
$relBinary='Contents\x86_64-win\SPACE INFINITY.vst3'
$binary = Join-Path $installed $relBinary
$reg = 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\OrbitalAudio.SpaceInfinity.VST3_is1'
$time = Join-Path $env:RUNNER_TEMP ('infinity-rollback-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory $time | Out-Null
Expand-Archive -LiteralPath $oldPort.FullName -DestinationPath (Join-Path $time 'old')
Expand-Archive -LiteralPath $newPort.FullName -DestinationPath (Join-Path $time 'new')
$oldHash = (Get-FileHash (Join-Path $time "old\SPACE INFINITY.vst3\$relBinary")).Hash
$newHash = (Get-FileHash (Join-Path $time "new\SPACE INFINITY.vst3\$relBinary")).Hash
$bankRel = 'Contents\Resources\Space-Infinity-Factory-Batch.zip'
if ((Get-FileHash (Join-Path $time "old\SPACE INFINITY.vst3\$bankRel")).Hash -ne (Get-FileHash (Join-Path $time "new\SPACE INFINITY.vst3\$bankRel")).Hash) { throw 'Factory bank differs from rollback version.' }
function Install-Test($setup, $version, $hash, $log) {
    $arg = '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /LOG="' + (Join-Path $audit $log) + '"'
    $r = Start-Process -FilePath $setup -ArgumentList $arg -Wait -PassThru
    if ($r.ExitCode -ne 0) { throw "Installer $version exit $($r.ExitCode)" }
    if ((Get-ItemProperty -LiteralPath $reg).DisplayVersion -ne $version) { throw "Wrong installed version $version" }
    if ((Get-FileHash -LiteralPath $binary).Hash -ne $hash) { throw "Wrong installed binary $version" }
}
function Remove-Test {
    $uninstallRoot = Join-Path $env:ProgramData 'Orbital Audio\SPACE INFINITY\Uninstall'
    $exe = @(Get-ChildItem -LiteralPath $uninstallRoot -Filter 'unins*.exe')
    if ($exe.Count -ne 1) { throw 'Expected one uninstaller.' }
    $r = Start-Process -FilePath $exe[0].FullName -ArgumentList '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART' -Wait -PassThru
    if ($r.ExitCode -ne 0 -or (Test-Path -LiteralPath $binary)) { throw 'Actual uninstall failed.' }
}
function State-Test([string]$op,[string]$statePrefix,[string]$outputPrefix) {
    if ([string]::IsNullOrEmpty($statePrefix) -or [string]::IsNullOrEmpty($outputPrefix)) { throw 'Missing explicit state host argument.' }
    & $hostExe $op $installed $statePrefix $outputPrefix
    if ($LASTEXITCODE -ne 0) { throw 'Actual installed VST3 state test failed.' }
}
$ownerRoot = Join-Path $env:APPDATA 'Orbital Audio\Space Infinity'
$marker = Join-Path $ownerRoot ('Presets\experimental-rollback-' + [guid]::NewGuid().ToString('N') + '.sipreset')
$sample = Join-Path $ownerRoot ('Samples\experimental-rollback-' + [guid]::NewGuid().ToString('N') + '.wav')
New-Item -ItemType Directory -Force (Split-Path $marker),(Split-Path $sample) | Out-Null
[IO.File]::WriteAllText($marker,'User preset marker'); [IO.File]::WriteAllText($sample,'User recording marker')
$markerHash=(Get-FileHash $marker).Hash;$sampleHash=(Get-FileHash $sample).Hash
function Check-Owner {
    if ((Get-FileHash $marker).Hash -ne $markerHash -or (Get-FileHash $sample).Hash -ne $sampleHash) { throw 'Owner file altered.' }
}
try {
    if (Test-Path -LiteralPath $binary) { throw 'Fresh rollback fixture not clean; run standard verification first.' }
    Install-Test $old.FullName '0.9.27' $oldHash 'rollback-old-install.log'
    State-Test capture 'unused' (Join-Path $time 'oldstate')
    State-Test restore (Join-Path $time 'oldstate') (Join-Path $time 'oldcontrol')
    Write-Output 'ACTUAL OLD -> OLD STATE CONTROL PASS'
    Check-Owner
    Install-Test $new.FullName '0.9.28' $newHash 'rollback-upgrade.log'
    foreach ($notice in @('FIGBUG-GIN-BSD-3-CLAUSE.txt','FIGBUG-WAVETABLE-BSD-3-CLAUSE.txt','FIGBUG-SOURCE-NOTICE.md')) {
        if (!(Test-Path -LiteralPath (Join-Path $installed "Contents/Resources/Licenses/$notice"))) { throw "Missing installed FigBug attribution: $notice" }
    }
    State-Test restore (Join-Path $time 'oldstate') (Join-Path $time 'newstate')
    Check-Owner
    Remove-Test; Check-Owner
    Install-Test $old.FullName '0.9.27' $oldHash 'rollback-reinstall.log'
    State-Test restore (Join-Path $time 'newstate') (Join-Path $time 'restoredstate')
    Check-Owner
    State-Test restore (Join-Path $time 'oldstate') (Join-Path $time 'restoredoriginal')
    Remove-Test; Check-Owner
    Write-Output 'ACTUAL OLD -> NEW -> OLD INSTALL, STATE AND OWNER DATA ROLLBACK PASS'
    @{ old_commit=$p.commit;old_run=$p.workflow_run;old_setup_sha256=$p.setup_sha256;old_binary_sha256=$oldHash;new_binary_sha256=$newHash;owner_preserved=$true;state_roundtrip=$true;old_state_control=$true;fresh_upgrade_remove=$true;host='JUCE VST3 independent host, not FL Studio' } | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $audit 'EXPERIMENTAL_ROLLBACK.json') -Encoding utf8
} finally {
    Remove-Item -LiteralPath $marker,$sample -Force -ErrorAction SilentlyContinue
    Remove-Item -LiteralPath $time -Recurse -Force -ErrorAction SilentlyContinue
}
