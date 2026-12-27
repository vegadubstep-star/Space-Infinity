$ErrorActionPreference='Stop'
$root=(Resolve-Path '.').Path
$release=Join-Path $root 'release'
$archive=@(Get-ChildItem (Join-Path $release 'warm-setup') -Recurse -Filter 'Space-Infinity-0.9.28-Windows-x64-Warm-Core-Test.zip')
if ($archive.Count -ne 1) {throw 'Missing previous warm test package'}
$temp=Join-Path $env:RUNNER_TEMP ('infinity-warm-upgrade-'+[guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force $temp | Out-Null
Expand-Archive -LiteralPath $archive[0].FullName -DestinationPath $temp
$old=Get-Item (Join-Path $temp 'Windows/SPACE_INFINITY_0.9.28_Windows_x64_Setup.exe')
$previous=Get-Content (Join-Path $temp 'Provenance.json') -Raw | ConvertFrom-Json
if ($previous.delivery_run -ne '52015037626' -or $previous.vst3_sha256 -ne '3d13cdd5b5403c7c694032ff17442ea524f08b378d997c417a135ef89966233e' -or $previous.bank_sha256 -ne '3993814afbf53dbd9507984fe54de30d7e850dc4b360070013037f9342e923b1') { throw 'Unexpected warm baseline provenance' }
if ((Get-FileHash $old.FullName).Hash.ToLower() -ne $previous.setup_sha256) {throw 'Warm setup digest mismatch'}
$rollback=Join-Path $release 'rollback-warm'
New-Item -ItemType Directory -Force $rollback | Out-Null
Copy-Item -LiteralPath $old.FullName -Destination (Join-Path $rollback 'SPACE_INFINITY_0.9.28_Windows_x64_Warm_Core_Rollback.exe')
Copy-Item -LiteralPath (Join-Path $temp 'Provenance.json') -Destination (Join-Path $rollback 'Warm-Core-Provenance.json')
$new=Get-Item (Join-Path $release 'SPACE_INFINITY_0.9.28_Windows_x64_Setup.exe')
$prov=Get-ChildItem (Join-Path $release 'qualified-controls') -Recurse -Filter 'CONTROL_BUILD_PROOF.json' | Select-Object -First 1
$control=Get-Content $prov.FullName -Raw | ConvertFrom-Json
$bank=Get-Content (Join-Path $release 'trance93/MIGRATION.json') -Raw | ConvertFrom-Json
$installed=Join-Path $env:CommonProgramFiles 'VST3/SPACE INFINITY.vst3'
$binary=Join-Path $installed 'Contents/x86_64-win/SPACE INFINITY.vst3'
$resource=Join-Path $installed 'Contents/Resources/Space-Infinity-Factory-Batch.zip'
$hostExe=(Get-Item 'native-vst3/build/SpaceInfinityExperimentalStateHost_artefacts/Release/SpaceInfinityExperimentalStateHost.exe').FullName
$owner=Join-Path $env:APPDATA 'Orbital Audio/Space Infinity/Presets'
New-Item -ItemType Directory -Force $owner | Out-Null
$marker=Join-Path $owner ('Warm owner '+[guid]::NewGuid()+'.sipreset')
[IO.File]::WriteAllText($marker,'User factory modification marker')
$markerHash=(Get-FileHash $marker).Hash
function Install($setup,$hash,$bankHash){
  $r=Start-Process -FilePath $setup -ArgumentList '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART' -Wait -PassThru
  if ($r.ExitCode -ne 0 -or (Get-FileHash $binary).Hash.ToLower() -ne $hash -or (Get-FileHash $resource).Hash.ToLower() -ne $bankHash -or (Get-FileHash $marker).Hash -ne $markerHash) {throw 'Warm same-version install verification failed'}
}
function State($op,$from,$to) {
  & $hostExe $op $installed $from $to
  if ($LASTEXITCODE -ne 0) {throw 'Same-version independent state host failed'}
}
try {
  if (Test-Path $binary) {throw 'Warm upgrade requires clean fixture'}
  Install $old.FullName $previous.vst3_sha256 $previous.bank_sha256
  State capture 'unused' (Join-Path $temp 'warm-original')
  Install $new.FullName $control.new_vst3_sha256 $bank.refreshed_archive_sha256
  State restore (Join-Path $temp 'warm-original') (Join-Path $temp 'new-state')
  Install $old.FullName $previous.vst3_sha256 $previous.bank_sha256
  State restore (Join-Path $temp 'new-state') (Join-Path $temp 'restored-state')
  $u=@(Get-ChildItem (Join-Path $env:ProgramData 'Orbital Audio/SPACE INFINITY/Uninstall') -Filter 'unins*.exe')
  if ($u.Count -ne 1) {throw 'Expected one warm uninstaller'}
  $r=Start-Process -FilePath $u[0].FullName -ArgumentList '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART' -Wait -PassThru
  if ($r.ExitCode -ne 0 -or (Test-Path $binary) -or (Get-FileHash $marker).Hash -ne $markerHash) {throw 'Same-version rollback removal/owner preservation failed'}
  'ACTUAL WARM 0.9.28 -> TRANCE 0.9.28 -> WARM 0.9.28 INSTALL, FACTORY RESOURCE AND STATE ROLLBACK PASS'
} finally {
  Remove-Item -LiteralPath $marker -Force -ErrorAction SilentlyContinue
  Remove-Item -LiteralPath $temp -Recurse -Force -ErrorAction SilentlyContinue
}
