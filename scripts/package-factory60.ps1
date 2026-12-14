param([string]$ReleaseDir,[string]$Version)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
New-Item -ItemType Directory "$ReleaseDir/audit" -Force | Out-Null
$files=@("SPACE_INFINITY_${Version}_Windows_x64_Setup.exe",'READ_ME_FIRST.md','UPDATE_0914.md','FACTORY_60_GUIDE.md','SAMPLE_CREDITS.md','SALAMANDER-CC-BY-3.0.txt','VSCO-CC0-1.0.txt','THIRD_PARTY_SAMPLES.md','SAMPLE_PROVENANCE.json','CC0-1.0.txt','Barlow-OFL.txt','BarlowCondensed-OFL.txt','IBMPlexMono-OFL.txt')
Copy-Item "$root/docs/INSTALL_0914.md" "$ReleaseDir/READ_ME_FIRST.md"
Copy-Item "$root/docs/UPDATE_0914.md" "$ReleaseDir/UPDATE_0914.md"
Copy-Item "$root/docs/factory60/GUIDE.md" "$ReleaseDir/FACTORY_60_GUIDE.md"
Copy-Item "$root/docs/factory60/ATTRIBUTION.md" "$ReleaseDir/SAMPLE_CREDITS.md"
Copy-Item "$root/docs/factory60/SALAMANDER-CC-BY-3.0.txt" "$ReleaseDir/SALAMANDER-CC-BY-3.0.txt"
Copy-Item "$root/docs/factory60/VSCO-CC0-1.0.txt" "$ReleaseDir/VSCO-CC0-1.0.txt"
foreach($name in @('THIRD_PARTY_SAMPLES.md','SAMPLE_PROVENANCE.json','CC0-1.0.txt')){Copy-Item "$root/native-vst3/Samples/$name" "$ReleaseDir/$name"}
Copy-Item "$root/native-vst3/Assets/Fonts/OFL.txt" "$ReleaseDir/Barlow-OFL.txt"
foreach($name in @('BarlowCondensed-OFL.txt','IBMPlexMono-OFL.txt')){Copy-Item "$root/native-vst3/Assets/Fonts/$name" "$ReleaseDir/$name"}
Copy-Item "$root/native-vst3/Presets/Factory60/Catalogue.json" "$ReleaseDir/audit/INSTALLED_CATALOGUE.json"
$files+='audit/INSTALLED_CATALOGUE.json'
foreach($name in @('METHOD.md','RESEARCH.md','VALIDATION.json','PARAMETER_COMPATIBILITY.json','NATIVE_RENDER_AUDIT.json.gz','MACRO_AUDIT.json.gz','CPU_COMPARISON.json','CORE_SIMILARITY.json','BALANCE_PHASE.json','RESOURCE_VALIDATION.json')){
 Copy-Item "$root/docs/factory60/$name" "$ReleaseDir/audit/FACTORY_60_$name";$files+="audit/FACTORY_60_$name"
}
Copy-Item "$root/installer/Assets/BRANDING.json" "$ReleaseDir/audit/INSTALLER_BRANDING.json";$files+='audit/INSTALLER_BRANDING.json'
$smoke="$root/native-vst3/build/SpaceInfinitySmoke_artefacts/Release/SpaceInfinitySmoke.exe"
& $smoke --parameter-inventory "$ReleaseDir/audit/NATIVE_PARAMETER_INVENTORY.json"
if($LASTEXITCODE -ne 0){throw 'Native inventory export failed.'}
$files+='audit/NATIVE_PARAMETER_INVENTORY.json';$files+='audit/WINDOWS_NATIVE_TESTS.txt'
$sourceCommit=$env:GITHUB_SHA;if(-not $sourceCommit){$sourceCommit=(& git -C $root rev-parse HEAD).Trim()}
@{version=$Version;source_commit=$sourceCommit;active_presets=$(if ([version]$Version -ge [version]'0.9.17') { 90 } else { 60 });files=$files}|ConvertTo-Json -Depth 4|Set-Content "$ReleaseDir/DELIVERY_MANIFEST.json" -Encoding utf8
