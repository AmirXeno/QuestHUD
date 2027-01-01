# Archive only the explicit runtime set. Never ship a profile or a test fixture.
$ErrorActionPreference='Stop'
Set-Location (Split-Path $PSScriptRoot)
$files=@('QuestHUD-Blood.exe','qh-webview.dll','libsodium.dll','ui/index.html','update.ps1','SODIUM-LICENSE.txt','WEBVIEW-LICENSE.txt','WEBVIEW-NOTICE.txt','README.md')
$stage = if ($env:QH_CANDIDATE -eq '1') { 'artifacts/candidate' } else { 'artifacts' }
$target=Join-Path $PWD "$stage/QuestHUD-Blood-win-x64.zip"
$package=[IO.Compression.ZipFile]::Open($target+'.tmp',[IO.Compression.ZipArchiveMode]::Create)
try{
 foreach($name in $files){
  $path=(Resolve-Path -LiteralPath "$stage/next/$name").Path
  [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($package,$path,$name)
 }
}finally{$package.Dispose()}
$archive=[IO.Compression.ZipFile]::OpenRead($target+'.tmp')
try{
 if($archive.Entries.Count -ne $files.Count){throw 'Unexpected archive contents'}
 foreach($entry in $archive.Entries){
  $stream=$entry.Open()
  try{$hash=(Get-FileHash -InputStream $stream).Hash}finally{$stream.Dispose()}
  if($hash -ne (Get-FileHash -LiteralPath "$stage/next/$($entry.FullName)").Hash){throw 'Archive hash mismatch'}
 }
}finally{$archive.Dispose()}
[IO.File]::Move($target+'.tmp',$target,$true)
$result=Get-FileHash $target
"$($result.Hash)  QuestHUD-Blood-win-x64.zip" | Set-Content -Encoding ascii ($target+'.sha256')
$result.Hash
