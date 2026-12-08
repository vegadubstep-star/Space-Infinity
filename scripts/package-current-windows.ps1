param([string]$ReleaseDir, [string]$Version)
$ErrorActionPreference = 'Stop'
if ([version]$Version -ge [version]'0.9.14') { & "$PSScriptRoot/package-factory60.ps1" -ReleaseDir $ReleaseDir -Version $Version; return }
$root = Split-Path -Parent $PSScriptRoot
$versionSuffix = $Version.Replace('.', '')
$updateName = "UPDATE_${versionSuffix}.md"
$installName = "INSTALL_${versionSuffix}.md"
$files = @("SPACE_INFINITY_${Version}_Windows_x64_Setup.exe", 'READ_ME_FIRST.md', $updateName,
    'THIRD_PARTY_SAMPLES.md', 'SAMPLE_PROVENANCE.json', 'CC0-1.0.txt', 'Barlow-OFL.txt', 'BarlowCondensed-OFL.txt', 'IBMPlexMono-OFL.txt')
Copy-Item "$root/docs/$installName" "$ReleaseDir/READ_ME_FIRST.md"
Copy-Item "$root/docs/$updateName" "$ReleaseDir/$updateName"
if ([version]$Version -ge [version]'0.9.10') {
    Copy-Item "$root/docs/flagship-sound/PLAYER_GUIDE.md" "$ReleaseDir/PLAYER_GUIDE.md"
    Copy-Item "$root/docs/TEST_IN_FL_STUDIO.md" "$ReleaseDir/TEST_IN_FL_STUDIO.md"
    $files += @('PLAYER_GUIDE.md','TEST_IN_FL_STUDIO.md')
}
foreach ($name in @('THIRD_PARTY_SAMPLES.md','SAMPLE_PROVENANCE.json','CC0-1.0.txt')) { Copy-Item "$root/native-vst3/Samples/$name" "$ReleaseDir/$name" }
Copy-Item "$root/native-vst3/Samples/Mapped/Nylon/PROVENANCE.json" "$ReleaseDir/NYLON_GUITAR_PROVENANCE.json"
$files += 'NYLON_GUITAR_PROVENANCE.json'
Copy-Item "$root/native-vst3/Assets/Fonts/OFL.txt" "$ReleaseDir/Barlow-OFL.txt"
foreach ($fontNotice in @('BarlowCondensed-OFL.txt','IBMPlexMono-OFL.txt')) { Copy-Item "$root/native-vst3/Assets/Fonts/$fontNotice" "$ReleaseDir/$fontNotice" }
New-Item -ItemType Directory "$ReleaseDir/audit" -Force | Out-Null
if ([version]$Version -ge [version]'0.9.10') {
    foreach ($name in @('VALIDATION.json','WINDOWS_VALIDATION.json','PERFORMANCE_COMPARISON.json','DSP_AUDIT.json.gz','LEGACY_AUDIO_HASHES.json.gz')) {
        Copy-Item "$root/docs/flagship-sound/$name" "$ReleaseDir/audit/SOUND_REFINEMENT_$name"
        $files += "audit/SOUND_REFINEMENT_$name"
    }
}
foreach ($name in @('STUDIO_OVERHAUL_20261202_VERIFICATION.json','STUDIO_OVERHAUL_20261202_TESTS.json','STUDIO_OVERHAUL_20261202_COMPLETED.md','NOISE_SUB_FILTER_LAYOUT_20261202.md')) {
    Copy-Item "$root/docs/audit/$name" "$ReleaseDir/audit/$name"
    $files += "audit/$name"
}
if ([version]$Version -lt [version]'0.9.9') {
    Copy-Item "$root/docs/sound-usability/BANK_REPORT.json" "$ReleaseDir/audit/SOUND_USABILITY_BANK_REPORT.json"
    $files += 'audit/SOUND_USABILITY_BANK_REPORT.json'
}
if ([version]$Version -ge [version]'0.9.7') {
    foreach ($name in @('SPACESTACK_SOURCE.json','SPACESTACK_UPSTREAM_TESTS.txt','SPACESTACK_NATIVE_TESTS.txt','SPACESTACK_GUI_RECONSTRUCTION.md','SPACESTACK_REFERENCE_GEOMETRY.json','SPACESTACK_VISUAL_COMPARISON.json')) {
        Copy-Item "$root/docs/appearance/$name" "$ReleaseDir/audit/$name"
        $files += "audit/$name"
    }
}
foreach ($name in @('100_IMPROVEMENTS_2026-12-04.md','200_IMPROVEMENTS_2026-12-04.md')) {
    Copy-Item "$root/docs/appearance/$name" "$ReleaseDir/audit/$name"
    $files += "audit/$name"
}
foreach ($name in @('PLAN.md','USING_THE_TOOLS.md','REFINEMENTS.json','CALIBRATION.json','FILTER_OPEN_RECHECK.json','RENDER_OPTIMIZATION_CHECK.json','ASSET_PRESERVATION.json','PARAMETER_COMPATIBILITY.json','VALIDATION.json')) {
    $source = "$root/docs/studio-workflow/$name"
    if (Test-Path -LiteralPath $source) { Copy-Item $source "$ReleaseDir/audit/STUDIO_WORKFLOW_$name"; $files += "audit/STUDIO_WORKFLOW_$name" }
}
foreach ($name in @('METHOD.md','METER_VALIDATION.json','PARAMETER_COMPATIBILITY.json','SOURCE_PRESERVATION.json')) {
    Copy-Item "$root/docs/sound-usability/$name" "$ReleaseDir/audit/SOUND_USABILITY_$name"
    $files += "audit/SOUND_USABILITY_$name"
}
Copy-Item "$root/native-vst3/Presets/Factory400/Catalogue.json" "$ReleaseDir/audit/INSTALLED_CATALOGUE.json"
$files += 'audit/INSTALLED_CATALOGUE.json'
if ([version]$Version -ge [version]'0.9.12') {
    foreach ($name in @('README.md','ASSET_VALIDATION.json','SATURATION_CORE_CHECKS.txt','PERFORMANCE_CONTROLS.json','PERFORMANCE_CONTROL_AUDIT.json.gz','IDLE_PHASE_COMPARISON.json','PAD_PERFORMANCE_COMPARISON.json')) {
        Copy-Item "$root/docs/preset-refresh/$name" "$ReleaseDir/audit/PRESET_REFRESH_$name"
        $files += "audit/PRESET_REFRESH_$name"
    }
}
if ([version]$Version -ge [version]'0.9.13') {
    Copy-Item "$root/docs/preset-refresh/PAD_PRESET_BUDGET_COMPARISON.json" "$ReleaseDir/audit/PRESET_REFRESH_PAD_PRESET_BUDGET_COMPARISON.json"
    $files += 'audit/PRESET_REFRESH_PAD_PRESET_BUDGET_COMPARISON.json'
}
$factoryEvidence = @('METHOD.md','VALIDATION.json','PARAMETER_COMPATIBILITY.json','NATIVE_RENDER_AUDIT.json.gz','NATIVE_REGRESSIONS.txt')
if ([version]$Version -ge [version]'0.9.13') { $factoryEvidence += @('PAD_CPU_AUDIT.json.gz','FINAL_LEVEL_REVIEW.json') }
if ([version]$Version -lt [version]'0.9.12') { $factoryEvidence += @('STABILITY_AUDIT.json.gz','PAD_RENAMES.json') }
foreach ($name in $factoryEvidence) {
    Copy-Item "$root/docs/factory-400/$name" "$ReleaseDir/audit/FACTORY_400_$name"
    $files += "audit/FACTORY_400_$name"
}
Copy-Item "$root/installer/Assets/BRANDING.json" "$ReleaseDir/audit/INSTALLER_BRANDING.json"
$files += 'audit/INSTALLER_BRANDING.json'
$smoke = "$root/native-vst3/build/SpaceInfinitySmoke_artefacts/Release/SpaceInfinitySmoke.exe"
& $smoke --parameter-inventory "$ReleaseDir/audit/NATIVE_PARAMETER_INVENTORY.json"
if ($LASTEXITCODE -ne 0) { throw 'Native parameter inventory export failed.' }
$files += 'audit/NATIVE_PARAMETER_INVENTORY.json'
# The new 400-sound core bank is embedded; historical banks stay out of delivery.
$files += 'audit/WINDOWS_NATIVE_TESTS.txt'
$sourceCommit=$env:GITHUB_SHA
if (-not $sourceCommit) { $sourceCommit=(& git -C $root rev-parse HEAD).Trim(); if ($LASTEXITCODE -ne 0) { throw 'Cannot determine source revision.' } }
@{ version=$Version; source_commit=$sourceCommit; active_presets=400; files=$files } | ConvertTo-Json -Depth 4 | Set-Content "$ReleaseDir/DELIVERY_MANIFEST.json" -Encoding utf8
Write-Host "Prepared current $Version delivery; Windows test evidence is added by the workflow."
