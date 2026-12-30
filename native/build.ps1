# PowerShell 7, x64 LLVM/clang-cl and Windows SDK.
$ErrorActionPreference='Stop'
Set-Location (Split-Path $PSScriptRoot)
$env:Path="C:\Program Files\LLVM\bin;$HOME\AppData\Local\Programs\Blood\bin;$env:Path"
$env:BLOOD_CC=(Get-Command clang.exe).Source
$env:BLOOD_DB=Join-Path (Split-Path $PWD.Path) 'QuestHUD-Native-cache'
function Assert-NativeBuild([string]$Step){
 if ($LASTEXITCODE -ne 0){throw "$Step failed with $LASTEXITCODE"}
}
New-Item -Type Directory -Force artifacts/sdk,artifacts/next | Out-Null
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
Copy-Item artifacts/sdk/sodium/runtimes/win-x64/native/libsodium.dll artifacts/next/
Copy-Item artifacts/sdk/sodium/LICENSE artifacts/next/SODIUM-LICENSE.txt
Copy-Item artifacts/sdk/webview/LICENSE.txt artifacts/next/WEBVIEW-LICENSE.txt
Copy-Item artifacts/sdk/webview/NOTICE.txt artifacts/next/WEBVIEW-NOTICE.txt
Copy-Item native/windows/update.ps1,native/README.md artifacts/next/
node native/ui.mjs
Assert-NativeBuild 'Svelte'
clang-cl.exe /nologo /std:c++17 /EHsc /O2 /MT /utf-8 /LD /D_CRT_SECURE_NO_WARNINGS /Iartifacts/sdk/webview/build/native/include native/windows/webview.cpp /Foartifacts/preview.obj /Feartifacts/next/qh-webview.dll /link /IMPLIB:artifacts/preview.lib artifacts/sdk/webview/build/native/x64/WebView2LoaderStatic.lib user32.lib ole32.lib shell32.lib shlwapi.lib advapi32.lib version.lib oleaut32.lib dwmapi.lib gdi32.lib
Assert-NativeBuild 'Windows host'
Push-Location native/engine
try {
 blood check
 Assert-NativeBuild 'Blood check'
 blood test --engine native
 Assert-NativeBuild 'Blood native tests'
 blood lint
 Assert-NativeBuild 'Blood lint'
 blood build -o ../../artifacts/next/QuestHUD-Blood.exe
 Assert-NativeBuild 'Blood executable'
}finally{Pop-Location}
