# Launched without elevation by the Windows host. No signing or upload capability.
param([string]$Result,[string]$Version='',[int]$OwnerPid=0,[switch]$SelfTest)
$ErrorActionPreference='Stop'
$current='0.4.5'
$asset='QuestHUD-Blood-win-x64.zip'
$files=@('QuestHUD-Blood.exe','qh-webview.dll','libsodium.dll','ui/index.html','update.ps1','SODIUM-LICENSE.txt','WEBVIEW-LICENSE.txt','WEBVIEW-NOTICE.txt','README.md')
$public=[Convert]::FromBase64String('GkVZtxGXxnfnKrzn1BRFc2HWPqk4YWKsmdrTad4izXY=')
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.Net.Http
Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
public static class Sodium {
 [DllImport("kernel32",CharSet=CharSet.Unicode,SetLastError=true)]
 public static extern IntPtr LoadLibraryEx(string file,IntPtr reserved,uint flags);
 [DllImport("libsodium.dll",CallingConvention=CallingConvention.Cdecl)]
 public static extern int sodium_init();
 [DllImport("libsodium.dll",CallingConvention=CallingConvention.Cdecl)]
 public static extern int crypto_sign_verify_detached(byte[] sig,byte[] message,ulong size,byte[] key);
}
"@
function Test-Signature([byte[]]$Bytes,[byte[]]$Signature,[string]$Tag){
 if($Signature.Length -ne 64 -or $Bytes.Length -eq 0){throw 'Invalid signature length or empty bundle'}
 $sha=[Security.Cryptography.SHA256]::Create()
 try {$hash=[BitConverter]::ToString($sha.ComputeHash($Bytes)).Replace('-','').ToLowerInvariant()} finally {$sha.Dispose()}
 $msg=[Text.Encoding]::ASCII.GetBytes("QuestHUD-Blood/windows-x64/v$Tag"+[char]10+$hash)
 if([Sodium]::crypto_sign_verify_detached($Signature,$msg,$msg.Length,$public) -ne 0){throw 'Signature verification failed'}
}
function Read-Release([uri]$Url,[long]$Limit){
 for($i=0;$i -lt 5;$i++){
  if($Url.Scheme -ne 'https' -or $Url.Port -ne 443 -or ($Url.Host -notin 'api.github.com','github.com' -and !$Url.Host.EndsWith('.githubusercontent.com'))){throw 'Unexpected release host'}
  $r=$client.GetAsync($Url,[Net.Http.HttpCompletionOption]::ResponseHeadersRead).GetAwaiter().GetResult()
  try{
   if([int]$r.StatusCode -in 301,302,303,307,308){$Url=[uri]::new($Url,$r.Headers.Location);continue}
   if([int]$r.StatusCode -ne 200 -or $r.Content.Headers.ContentLength -gt $Limit){throw 'Release download failed'}
   $inputStream=$r.Content.ReadAsStreamAsync().GetAwaiter().GetResult()
   $memory=[IO.MemoryStream]::new()
   $buffer=New-Object byte[] 65536
   try{
    while(($n=$inputStream.ReadAsync($buffer,0,$buffer.Length).GetAwaiter().GetResult()) -gt 0){
     if($memory.Length+$n -gt $Limit){throw 'Oversized release'}
     $memory.Write($buffer,0,$n)
    }
    return ,$memory.ToArray()
   }finally{$memory.Dispose();$inputStream.Dispose()}
  }finally{$r.Dispose()}
 }
 throw 'Too many redirects'
}
function Expand-Bundle([byte[]]$Bytes,[string]$Stage){
 $stream=[IO.MemoryStream]::new($Bytes)
 $zip=[IO.Compression.ZipArchive]::new($stream,[IO.Compression.ZipArchiveMode]::Read)
 try{
  foreach($name in $files){
   $entries=@($zip.Entries | Where-Object {$_.FullName.Replace('\','/') -ceq $name})
   if($entries.Count -ne 1 -or $entries[0].Length -gt 32MB -or $entries[0].Length -le 0){throw "Missing or invalid $name"}
   $target=Join-Path $Stage $name
   [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($target))
   $dest=[IO.File]::Open($target,[IO.FileMode]::CreateNew)
   $source=$entries[0].Open()
   try{$source.CopyTo($dest)}finally{$source.Dispose();$dest.Dispose()}
  }
 }finally{$zip.Dispose();$stream.Dispose()}
}
function Reply($value){
 $json=$value | ConvertTo-Json -Compress
 [IO.File]::WriteAllText($Result+'.tmp',$json,[Text.UTF8Encoding]::new($false))
 [IO.File]::Move($Result+'.tmp',$Result)
}
try{
 if($SelfTest){
  $scratch=$Result
 }else{
  if(!$OwnerPid -or !$Result){throw 'QuestHUD Blood owner is required'}
  $owner=Get-Process -Id $OwnerPid
  if($owner.Path -ne (Join-Path $PSScriptRoot 'QuestHUD-Blood.exe')){throw 'Unexpected update target'}
  $scratch=[IO.Path]::GetDirectoryName($Result)
 }
 # Load a private copy so replacement of the installed DLL is possible after exit.
 $library=Join-Path $scratch 'libsodium.dll'
 [IO.File]::Copy((Join-Path $PSScriptRoot 'libsodium.dll'),$library)
 if([Sodium]::LoadLibraryEx($library,[IntPtr]::Zero,0x900) -eq [IntPtr]::Zero -or [Sodium]::sodium_init() -lt 0){throw 'Verifier unavailable'}
 if($SelfTest){
  $rejected=$false
  try{Test-Signature ([byte[]](1,2,3)) (New-Object byte[] 64) '1.0.0'}catch{if($_.Exception.Message -eq 'Signature verification failed'){$rejected=$true}else{throw}}
  if(!$rejected){throw 'Invalid signature accepted'}
  Write-Output 'PASS unsigned bundle rejected'
  if($Version){Expand-Bundle ([IO.File]::ReadAllBytes($Version)) (Join-Path $scratch 'expanded');Write-Output 'PASS bundle file layout'}
  exit 0
 }
 $handler=[Net.Http.HttpClientHandler]::new()
 $handler.AllowAutoRedirect=$false
 $client=[Net.Http.HttpClient]::new($handler)
 $client.DefaultRequestHeaders.UserAgent.ParseAdd("QuestHUD-Blood/$current")
 $client.Timeout=[TimeSpan]::FromSeconds(30)
 $data=[Text.Encoding]::UTF8.GetString((Read-Release 'https://api.github.com/repositories/1277500860/releases/latest' 1MB)) | ConvertFrom-Json
 $tag=$data.tag_name
 if($tag -cnotmatch '^v(0|[1-9]\d*)\.(0|[1-9]\d*)\.(0|[1-9]\d*)$' -or $data.draft -or $data.prerelease -or $data.html_url -cne "https://github.com/AmirXeno/QuestHUD/releases/tag/$tag"){throw 'Unexpected release metadata'}
 $candidate=$tag.Substring(1)
 $names=@($data.assets | Where-Object state -eq 'uploaded' | ForEach-Object {$_.name})
 $published=$asset -cin $names -and "$asset.sig" -cin $names
 $next=if($published -and [version]$candidate -gt [version]$current){$candidate}else{$null}
 $response=@{current=$current;next=$next;published=$published}
 if(!$Version){Reply $response;exit 0}
 if(!$next -or $next -cne $Version){throw 'Release changed. Check again.'}
 $base="https://github.com/AmirXeno/QuestHUD/releases/download/$tag"
 $sig=Read-Release "$base/$asset.sig" 64
 $bytes=Read-Release "$base/$asset" 32MB
 Test-Signature $bytes $sig $Version
 $stage=Join-Path $PSScriptRoot ('stage-'+[guid]::NewGuid())
 $prior=Join-Path $PSScriptRoot ('previous-'+[guid]::NewGuid())
 Expand-Bundle $bytes $stage
 foreach($name in $files){
  if(!(Test-Path -LiteralPath (Join-Path $PSScriptRoot $name) -PathType Leaf)){throw 'Incomplete installation'}
  [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName((Join-Path $prior $name)))
 }
 Reply $response
 if(!$owner.WaitForExit(30000)){throw 'QuestHUD Blood still running, update cancelled'}
 $done=@()
 try{
  foreach($name in $files){
   [IO.File]::Replace((Join-Path $stage $name),(Join-Path $PSScriptRoot $name),(Join-Path $prior $name))
   $done+=$name
  }
  Start-Process -FilePath (Join-Path $PSScriptRoot 'QuestHUD-Blood.exe') -WindowStyle Hidden
 }catch{
  foreach($name in $done){[IO.File]::Copy((Join-Path $prior $name),(Join-Path $PSScriptRoot $name),$true)}
  throw
 }
}catch{
 if($SelfTest){throw}
 if(!(Test-Path -LiteralPath $Result)){Reply @{error=$_.Exception.Message}}
 else{[IO.File]::WriteAllText($Result+'.error',$_.Exception.Message)}
 exit 1
}
