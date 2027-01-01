# PowerShell 7, x64 LLVM/clang-cl and Windows SDK.
$ErrorActionPreference='Stop'
Set-Location (Split-Path $PSScriptRoot)
$env:Path="$PWD\artifacts\sdk\blood-0.0.29\bin;C:\Program Files\LLVM\bin;$env:Path"
$version = blood --version
if ($version -notmatch '^blood 0\.0\.29 ') { throw 'Run ./native/toolchain.ps1 to install Blood 0.0.29' }
Write-Output $version
$env:BLOOD_CC=(Get-Command clang.exe).Source
$env:BLOOD_DB=Join-Path (Split-Path $PWD.Path) 'QuestHUD-Native-cache-0.0.29'
function Assert-NativeBuild([string]$Step){
 if ($LASTEXITCODE -ne 0){throw "$Step failed with $LASTEXITCODE"}
}
$stage = if ($env:QH_CANDIDATE -eq '1') { 'artifacts/candidate/next' } else { 'artifacts/next' }
New-Item -Type Directory -Force artifacts/sdk,$stage | Out-Null
foreach ($file in 'QuestHUD-Blood.exe','qh-webview.dll') {
 $path = Join-Path $stage $file
 if (Test-Path -LiteralPath $path) {
  try { [IO.File]::Open((Resolve-Path -LiteralPath $path).Path,'Open','ReadWrite','None').Dispose() }
  catch { throw "$path is busy. Quit that preview or select a separate stage with QH_CANDIDATE=1." }
 }
}
function Get-PreviewDependency($Package,$Version,$Name,$Directory,$Hash){
 $file="artifacts/sdk/$Name.zip"
 if(!(Test-Path -LiteralPath $file)){
  Invoke-WebRequest "https://api.nuget.org/v3-flatcontainer/$Package/$Version/$Package.$Version.nupkg" -OutFile $file
 }
 if((Get-FileHash $file).Hash -ne $Hash){throw "Unexpected $Package hash"}
 Expand-Archive $file -DestinationPath "artifacts/sdk/$Directory" -Force
}
Get-PreviewDependency microsoft.web.webview2 1.0.3537.50 wv webview 5EA526BBD728ADDA0DA4D31219267E96460494A427E4894C4E09D9F320F4B9AA
Get-PreviewDependency libsodium 1.0.20 sodium sodium 06C8AD4109D44A6D58BA9CC8E4DFCB171D243C5764D453FC55D3354B7BADB6FB
if(!(Test-Path node_modules/vite)){npm ci --no-audit --no-fund; Assert-NativeBuild 'npm ci'}
Copy-Item artifacts/sdk/sodium/runtimes/win-x64/native/libsodium.dll $stage
Copy-Item artifacts/sdk/sodium/LICENSE "$stage/SODIUM-LICENSE.txt"
Copy-Item artifacts/sdk/webview/LICENSE.txt "$stage/WEBVIEW-LICENSE.txt"
Copy-Item artifacts/sdk/webview/NOTICE.txt "$stage/WEBVIEW-NOTICE.txt"
Copy-Item native/windows/update.ps1,native/README.md $stage
node native/ui.mjs
Assert-NativeBuild 'Svelte'
# Hosted LLVM can lag behind the STL bundled with Visual Studio.
$hostCompiler = 'clang-cl.exe'
if ($env:GITHUB_ACTIONS -eq 'true') {
 $vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
 if (!$vs) { throw 'MSVC x64 build tools unavailable' }
 & "$vs\Common7\Tools\Launch-VsDevShell.ps1" -Arch amd64 -HostArch amd64 -SkipAutomaticLocation
 $hostCompiler = 'cl.exe'
}
& $hostCompiler /nologo /std:c++17 /EHsc /O2 /MT /utf-8 /LD /D_CRT_SECURE_NO_WARNINGS /Iartifacts/sdk/webview/build/native/include native/windows/webview.cpp /Foartifacts/preview.obj "/Fe$stage/qh-webview.dll" /link /IMPLIB:artifacts/preview.lib artifacts/sdk/webview/build/native/x64/WebView2LoaderStatic.lib user32.lib ole32.lib shell32.lib shlwapi.lib advapi32.lib version.lib oleaut32.lib dwmapi.lib gdi32.lib
Assert-NativeBuild 'Windows host'
Push-Location native/engine
try {
 blood check
 Assert-NativeBuild 'Blood check'
 blood test --engine native
 Assert-NativeBuild 'Blood native tests'
 blood lint
 Assert-NativeBuild 'Blood lint'
 blood build -o "../../$stage/QuestHUD-Blood.exe"
 Assert-NativeBuild 'Blood executable'
}finally{Pop-Location}
