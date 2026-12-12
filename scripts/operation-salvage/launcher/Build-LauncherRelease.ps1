[CmdletBinding()]
param([Parameter(Mandatory=$true)][string]$OutputDirectory)
$ErrorActionPreference='Stop'
$repo=Split-Path (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent) -Parent
$revision=& git -C $repo rev-parse HEAD
if($LASTEXITCODE -ne 0 -or $revision -notmatch '^[a-f0-9]{40}$'){throw 'Cannot identify source revision'}
$changes=& git -C $repo status --porcelain -- 'scripts\operation-salvage\launcher'
if($LASTEXITCODE -ne 0 -or $changes){throw 'Build requires a clean launcher source checkout'}
$files=@('Operation-Salvage-GUI.ps1','Operation-Salvage-Launcher.ps1','Operation-Salvage-Launcher.cmd','Find-ZeroHour.ps1','Original-Game-Repair.ps1','LauncherBackground.jpg','OperationSalvage.ico','LauncherInstaller.cs')
New-Item -ItemType Directory -Force -Path $OutputDirectory|Out-Null
$OutputDirectory=(Resolve-Path -LiteralPath $OutputDirectory).Path
$stage=Join-Path ([IO.Path]::GetTempPath()) ('salvage-launcher-build-'+[Guid]::NewGuid().ToString('N'))
try{
 New-Item -ItemType Directory -Path $stage|Out-Null
 $hashes=[ordered]@{}
 foreach($name in $files){
  $file=Join-Path $PSScriptRoot $name
  Copy-Item -LiteralPath $file -Destination $stage
  $hashes[$name]=(Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash
 }
 $zip=Join-Path $OutputDirectory 'Operation-Salvage-Launcher.zip'
 Compress-Archive -Path (Join-Path $stage '*') -DestinationPath $zip -Force
 $setup=Join-Path $OutputDirectory 'Operation-Salvage-Setup.exe'
 $csc=Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
 & $csc /nologo /target:winexe "/out:$setup" "/win32icon:$(Join-Path $stage 'OperationSalvage.ico')" "/resource:$zip,LauncherPayload.zip" /reference:System.Windows.Forms.dll /reference:System.Drawing.dll /reference:System.IO.Compression.dll /reference:System.IO.Compression.FileSystem.dll /reference:System.Core.dll (Join-Path $stage 'LauncherInstaller.cs')
 if($LASTEXITCODE -ne 0){throw 'Launcher installer compilation failed'}
 $manifest=[ordered]@{sourceRevision=$revision;installerSha256=(Get-FileHash -LiteralPath $setup -Algorithm SHA256).Hash;files=$hashes}
 $manifest|ConvertTo-Json -Depth 4|Set-Content -LiteralPath (Join-Path $OutputDirectory 'launcher-manifest.json') -Encoding ASCII
 Write-Host "Built launcher $revision in $OutputDirectory"
}finally{if(Test-Path -LiteralPath $stage){Remove-Item -LiteralPath $stage -Recurse -Force}}
