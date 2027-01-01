param([Parameter(Mandatory)][ValidateSet("rust","tauri","native")]$Mode,[ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$Profile='manual')
$ErrorActionPreference='Stop'
$root=Join-Path (Split-Path $PSScriptRoot) 'artifacts'
$dir=Join-Path $root "runs\$Mode-$Profile"
if (!(Test-Path $dir)){
    New-Item -ItemType Directory -Path $dir -Force | Out-Null
    New-Item -ItemType File -Path (Join-Path $dir '.questhud-lab') | Out-Null
}
if (!(Test-Path (Join-Path $dir '.questhud-lab'))) {throw 'Not a lab profile'}
$name=@{native='core.exe';rust='reference.exe';tauri='sidecar.exe'}[$Mode]
$start=[Diagnostics.ProcessStartInfo]::new((Join-Path $root $name))
$start.WorkingDirectory=$dir
$start.UseShellExecute=$false
$start.CreateNoWindow=$true
$start.Environment.Remove('QH_BENCH') | Out-Null
$start.Environment.Remove('QH_NATIVE') | Out-Null
$start.Environment['WEBVIEW2_USER_DATA_FOLDER']=Join-Path $dir 'webview'
if($Mode -eq 'native'){$start.Environment['QH_NATIVE']='1'}
[Diagnostics.Process]::Start($start) | Select-Object Id,ProcessName
