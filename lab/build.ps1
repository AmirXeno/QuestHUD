# Run in a PowerShell 7 shell with the normal Rust and MSVC Windows prerequisites.
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot)
$env:Path="C:\Program Files\LLVM\bin;$HOME\AppData\Local\Programs\Blood\bin;$env:Path"
$env:BLOOD_CC=(Get-Command clang.exe).Source
$env:BLOOD_DB=Join-Path (Split-Path $PWD.Path) 'QuestHUD-Blood-cache'
$env:TAURI_CONFIG='{"identifier":"local.questhud.bloodlab","build":{"frontendDist":"../artifacts/ui"},"app":{"windows":[],"withGlobalTauri":true}}'
function Test-LabStep([string]$step) {
    if ($LASTEXITCODE -ne 0) {throw "$step failed"}
}
New-Item -ItemType Directory -Force artifacts/sdk | Out-Null
if (!(Test-Path artifacts/sdk/wv.zip)) {
    Invoke-WebRequest 'https://api.nuget.org/v3-flatcontainer/microsoft.web.webview2/1.0.3537.50/microsoft.web.webview2.1.0.3537.50.nupkg' -OutFile artifacts/sdk/wv.zip
}
if ((Get-FileHash artifacts/sdk/wv.zip).Hash -ne '5EA526BBD728ADDA0DA4D31219267E96460494A427E4894C4E09D9F320F4B9AA') {throw 'Unexpected WebView2 package'}
Expand-Archive artifacts/sdk/wv.zip -DestinationPath artifacts/sdk/webview -Force
if (!(Test-Path artifacts/python/psutil)) {
    python -m pip install --target artifacts/python --only-binary=:all: psutil==7.2.2
    Test-LabStep 'psutil'
}
if (!(Test-Path node_modules/vite)) {npm ci --no-audit --no-fund; Test-LabStep 'npm ci'}
node lab/ui/build.mjs
Test-LabStep 'Svelte'
Push-Location lab/blood
try {
    blood test --engine native
    Test-LabStep 'Blood tests'
    blood check
    Test-LabStep 'Blood check'
    blood lint
    Test-LabStep 'Blood lint'
    $timer=[Diagnostics.Stopwatch]::StartNew()
    blood build -o ../../artifacts/core.exe
    Test-LabStep 'Blood build'
    $timer.Elapsed.TotalSeconds | Set-Content ../../artifacts/blood-seconds.txt
} finally {Pop-Location}
$timer=[Diagnostics.Stopwatch]::StartNew()
clang-cl.exe /nologo /std:c++17 /EHsc /O2 /MT /utf-8 /LD /D_CRT_SECURE_NO_WARNINGS /Iartifacts/sdk/webview/build/native/include lab/native/webview.cpp /Foartifacts/webview.obj /Feartifacts/qh-webview.dll /link artifacts/sdk/webview/build/native/x64/WebView2LoaderStatic.lib user32.lib ole32.lib shell32.lib shlwapi.lib advapi32.lib version.lib oleaut32.lib
Test-LabStep 'Win32 bridge'
$timer.Elapsed.TotalSeconds | Set-Content artifacts/native-seconds.txt
foreach ($mode in 'reference','sidecar') {
    $features=if ($mode -eq 'reference') {'custom-protocol,lab,baseline'} else {'custom-protocol,lab'}
    $timer=[Diagnostics.Stopwatch]::StartNew()
    cargo build --locked -j 4 --manifest-path src-tauri/Cargo.toml --release --bin qh-lab --features $features
    Test-LabStep $mode
    $timer.Elapsed.TotalSeconds | Set-Content "artifacts/$mode-seconds.txt"
    Copy-Item src-tauri/target/release/qh-lab.exe "artifacts/$mode.exe" -Force
}
