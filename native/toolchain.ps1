# Install the official Windows archive and its matching Codex skill in this checkout.
param([string]$Archive)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$version = '0.0.29'
$sdk = Join-Path $root "artifacts/sdk/blood-$version"
$skill = Join-Path $root '.agents/skills/blood'
$name = "blood-$version-windows-x86_64.zip"
$sha = 'D171EC135CCFFC0EF69A218C25BCB349578775AD614ADC26799CBC832D1388BB'
$cached = Join-Path $root "artifacts/sdk/$name"
New-Item -ItemType Directory -Force (Split-Path $cached) | Out-Null
if (!$Archive) {
    $Archive = $cached
    if (!(Test-Path -LiteralPath $Archive)) {
        $Archive = "$cached.partial"
        Invoke-WebRequest "https://github.com/anomalyco/blood/releases/download/v$version/$name" -OutFile $Archive
    }
}
if ((Get-FileHash -LiteralPath $Archive).Hash -ne $sha) { throw "Unexpected hash for $name" }
if (!(Test-Path -LiteralPath $cached)) {
    if ($Archive -eq "$cached.partial") {
        Move-Item -LiteralPath $Archive -Destination $cached
        $Archive = $cached
    } else {
        Copy-Item -LiteralPath $Archive -Destination $cached
    }
}
if (!(Test-Path -LiteralPath $sdk)) {
    [IO.Compression.ZipFile]::ExtractToDirectory((Resolve-Path -LiteralPath $Archive).Path, $sdk)
}
$bundle = Join-Path $sdk 'share/blood/skill'
if ((Get-Content -LiteralPath "$bundle/.version") -ne $version) { throw 'Unexpected skill version' }
if (!(Test-Path -LiteralPath $skill)) {
    New-Item -ItemType Directory -Force (Split-Path $skill) | Out-Null
    Copy-Item -LiteralPath $bundle -Destination $skill -Recurse
}
foreach ($file in Get-ChildItem -LiteralPath $bundle -File -Force -Recurse) {
    $target = Join-Path $skill ([IO.Path]::GetRelativePath($bundle,$file.FullName))
    if ((Get-FileHash -LiteralPath $target).Hash -ne (Get-FileHash -LiteralPath $file.FullName).Hash) {
        throw "Local skill differs at $target. Preserve local edits before updating."
    }
}
& "$sdk/bin/blood.exe" --version
if ($LASTEXITCODE) { throw 'Compiler verification failed' }
Write-Output "Verified project skill $version"
