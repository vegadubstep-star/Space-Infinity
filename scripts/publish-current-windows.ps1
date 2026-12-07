$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$release=Join-Path $root 'release'
$manifest=Get-Content "$release/DELIVERY_MANIFEST.json" -Raw | ConvertFrom-Json
$version=$manifest.version; $tag="v$version"; $repo=$env:GITHUB_REPOSITORY
if (-not $repo -or -not $env:GITHUB_SHA -or -not $env:GH_TOKEN) { throw 'Missing workflow publishing context.' }
if ($manifest.source_commit -ne $env:GITHUB_SHA) { throw 'Delivery manifest is for a different source revision.' }
$names=@("SPACE_INFINITY_${version}_Windows_x64_Installer.zip","SPACE_INFINITY_${version}_Windows_x64_Installer.zip.sha256","SPACE_INFINITY_${version}_Windows_x64_Setup.exe","SPACE_INFINITY_${version}_Windows_x64_VST3.zip",'SHA256SUMS.txt',"UPDATE_$($version.Replace('.', '')).md",'DELIVERY_MANIFEST.json')
$paths=@($names | ForEach-Object { Join-Path $release $_ })
foreach ($path in $paths) { if (-not (Test-Path $path -PathType Leaf)) { throw "Missing verified asset: $path" } }
& gh release view $tag --repo $repo --json tagName 2>$null | Out-Null
if ($LASTEXITCODE -eq 0) { throw "Release $tag already exists; refusing to overwrite it." }
& gh release create $tag --repo $repo --target $env:GITHUB_SHA --draft --prerelease --title "SPACE INFINITY $version - Windows x64" --notes-file "$release/UPDATE_$($version.Replace('.', '')).md"
if ($LASTEXITCODE -ne 0) { throw 'Draft release creation failed.' }
& gh release upload $tag @paths --repo $repo
if ($LASTEXITCODE -ne 0) { throw 'Asset upload failed; release remains a draft.' }
$assets=(& gh release view $tag --repo $repo --json assets | ConvertFrom-Json).assets
foreach ($name in $names) {
    $found=@($assets | Where-Object { $_.name -eq $name })
    if ($found.Count -ne 1 -or $found[0].size -ne (Get-Item (Join-Path $release $name)).Length) { throw "Uploaded asset mismatch: $name" }
}
& gh release edit $tag --repo $repo --draft=false --prerelease --notes-file "$release/UPDATE_$($version.Replace('.', '')).md"
if ($LASTEXITCODE -ne 0) { throw 'Could not publish verified draft.' }
