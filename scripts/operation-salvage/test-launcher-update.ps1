$ErrorActionPreference='Stop'
$launcher=Join-Path $PSScriptRoot 'launcher'
$source=Get-Content -LiteralPath (Join-Path $launcher 'Operation-Salvage-Launcher.ps1') -Raw
$tokens=$null;$errors=$null
$ast=[Management.Automation.Language.Parser]::ParseInput($source,[ref]$tokens,[ref]$errors)
if($errors.Count){throw "Worker parse failed: $errors"}
foreach($name in 'Hash-Matches','Test-LauncherUpdate'){
 $function=$ast.Find({param($node) $node -is [Management.Automation.Language.FunctionDefinitionAst] -and $node.Name -eq $name},$true)
 if(!$function){throw "Missing function $name"}
 . ([scriptblock]::Create($function.Extent.Text))
}
$root=Join-Path ([IO.Path]::GetTempPath()) ('salvage-launcher-test-'+[Guid]::NewGuid().ToString('N'))
try{
 New-Item -ItemType Directory -Path $root|Out-Null
 $names=@('Operation-Salvage-GUI.ps1','Operation-Salvage-Launcher.ps1','Operation-Salvage-Launcher.cmd','Find-ZeroHour.ps1','Original-Game-Repair.ps1','LauncherBackground.jpg','OperationSalvage.ico','LauncherInstaller.cs')
 $hashes=[ordered]@{}
 foreach($name in $names){
  $path=Join-Path $root $name
  Set-Content -LiteralPath $path -Value $name
  $hashes[$name]=(Get-FileHash -LiteralPath $path).Hash
 }
 $manifest=Join-Path $root 'manifest.json'
 function Save-Manifest { @{files=$hashes}|ConvertTo-Json|Set-Content -LiteralPath $manifest }
 Save-Manifest
 if((Test-LauncherUpdate $root $manifest) -ne 'current'){throw 'Matching files must be current'}
 Set-Content -LiteralPath (Join-Path $root $names[0]) -Value 'changed'
 if((Test-LauncherUpdate $root $manifest) -ne 'available'){throw 'Changed file must offer update'}
 Remove-Item -LiteralPath (Join-Path $root $names[0])
 if((Test-LauncherUpdate $root $manifest) -ne 'available'){throw 'Missing file must offer update'}
 $hashes[$names[0]]='invalid';Save-Manifest
 $failed=$false;try{Test-LauncherUpdate $root $manifest}catch{$failed=$true}
 if(!$failed){throw 'Malformed hashes must fail'}
 $hashes[$names[0]]=('A'*64);$hashes['unexpected']=('B'*64);Save-Manifest
 $failed=$false;try{Test-LauncherUpdate $root $manifest}catch{$failed=$true}
 if(!$failed){throw 'Unexpected entries must fail'}
 $install=Join-Path $root 'install';$release=Join-Path $root 'release'
 New-Item -ItemType Directory -Path $install,$release|Out-Null
 foreach($name in $names){Copy-Item -LiteralPath (Join-Path $launcher $name) -Destination $install}
 $worker=Join-Path $install 'Operation-Salvage-Launcher.ps1'
 $workerSource=Get-Content -LiteralPath $worker -Raw
 $workerSource.Replace('Local\OperationSalvageUpdater',('Local\OperationSalvageTest'+[Guid]::NewGuid().ToString('N'))) |
  Set-Content -LiteralPath $worker -Encoding UTF8
 $hashes=[ordered]@{}
 foreach($name in $names){$hashes[$name]=(Get-FileHash -LiteralPath (Join-Path $install $name)).Hash}
 @{files=$hashes}|ConvertTo-Json|Set-Content -LiteralPath (Join-Path $release 'launcher-manifest.json')
 $gameFiles=[ordered]@{}
 foreach($name in 'generalszh-salvage-lan.exe','Play-Operation-Salvage.ps1','Find-ZeroHour.ps1','SalvageTitle.tga','SalvageLogo.tga','SalvageMenuTheme.mp3','SLV_CROSSBOW.w3d'){
  Set-Content -LiteralPath (Join-Path $release $name) -Value $name
  $gameFiles[$name]=(Get-FileHash -LiteralPath (Join-Path $release $name)).Hash
 }
 @{files=$gameFiles}|ConvertTo-Json|Set-Content -LiteralPath (Join-Path $release 'manifest.json')
 $originalLocal=$env:LOCALAPPDATA
 $env:LOCALAPPDATA=Join-Path $root 'local'
 function Get-Process { param($Name,[object]$ErrorAction) }
 function Invoke-RestMethod { param($Uri,$Headers,$TimeoutSec) @{sha=('a'*40)} }
 function Invoke-WebRequest {
  param([switch]$UseBasicParsing,$Uri,$OutFile,$TimeoutSec)
  $name=($Uri -split '/')[-1]
  Copy-Item -LiteralPath (Join-Path $release $name) -Destination $OutFile
 }
 $output=@(& $worker -Mode Check 6>&1 3>&1)|Out-String
 if($output -notmatch 'LAUNCHER-UPDATE\|current\|a{40}' -or $output -notmatch 'Package verified'){throw "Online check failed: $output"}
 Set-Content -LiteralPath (Join-Path $install 'LauncherInstaller.cs') -Value 'older'
 $output=@(& $worker -Mode Check 6>&1 3>&1)|Out-String
 if($output -notmatch 'LAUNCHER-UPDATE\|available\|a{40}' -or $output -notmatch 'Package verified'){throw "Update detection failed: $output"}
 Remove-Item -LiteralPath (Join-Path $release 'launcher-manifest.json')
 $output=@(& $worker -Mode Check 6>&1 3>&1)|Out-String
 if($output -notmatch 'LAUNCHER-UPDATE\|unavailable\|' -or $output -notmatch 'Package verified'){throw "Unavailable manifest disrupted game update: $output"}
 $output=@(& $worker -Mode Check -Offline 6>&1 3>&1)|Out-String
 if($output -notmatch 'LAUNCHER-UPDATE\|unavailable\|' -or $output -notmatch 'Package verified'){throw "Offline cached game check failed: $output"}
 $gameScript=Join-Path $release 'Play-Operation-Salvage.ps1'
 $env:SALVAGE_TEST_LAUNCH=Join-Path $root 'launch-result.txt'
 $oldScript='[CmdletBinding()]param($ProfileRoot,$GameDirectory,[switch]$NoShortcut,[switch]$PrepareOnly,[switch]$Windowed,[switch]$Classic,[switch]$SafeMenu) Set-Content -LiteralPath $env:SALVAGE_TEST_LAUNCH -Value "no diagnostics"'
 Set-Content -LiteralPath $gameScript -Value $oldScript
 $gameFiles['Play-Operation-Salvage.ps1']=(Get-FileHash -LiteralPath $gameScript).Hash
 @{files=$gameFiles}|ConvertTo-Json|Set-Content -LiteralPath (Join-Path $release 'manifest.json')
 $failed=$false
 try{& $worker -Mode Play -Diagnostics -GameDirectory 'fixture' 6>&1|Out-Null}catch{
  if($_.Exception.Message -notmatch 'does not support diagnostics'){throw}
  $failed=$true
 }
 if(!$failed -or (Test-Path -LiteralPath $env:SALVAGE_TEST_LAUNCH)){throw 'Old package did not reject diagnostics safely'}
 & $worker -Mode Play -GameDirectory 'fixture' 6>&1|Out-Null
 if((Get-Content -LiteralPath $env:SALVAGE_TEST_LAUNCH -Raw).Trim() -ne 'no diagnostics'){throw 'Old package could not play without diagnostics'}
 $diagnosticsOnly='[CmdletBinding()]param($ProfileRoot,$GameDirectory,[switch]$NoShortcut,[switch]$PrepareOnly,[switch]$Windowed,[switch]$Classic,[switch]$SafeMenu,[switch]$Diagnostics) Set-Content -LiteralPath $env:SALVAGE_TEST_LAUNCH -Value "missing recorder"'
 Set-Content -LiteralPath $gameScript -Value $diagnosticsOnly
 $gameFiles['Play-Operation-Salvage.ps1']=(Get-FileHash -LiteralPath $gameScript).Hash
 @{files=$gameFiles}|ConvertTo-Json|Set-Content -LiteralPath (Join-Path $release 'manifest.json')
 Remove-Item -LiteralPath $env:SALVAGE_TEST_LAUNCH -Force
 $failed=$false
 try{& $worker -Mode Play -Diagnostics -GameDirectory 'fixture' 6>&1|Out-Null}catch{
  if($_.Exception.Message -notmatch 'traffic recorder'){throw}
  $failed=$true
 }
 if(!$failed -or (Test-Path -LiteralPath $env:SALVAGE_TEST_LAUNCH)){throw 'Diagnostics-only package did not reject recorder safely'}
 $newScript='[CmdletBinding()]param($ProfileRoot,$GameDirectory,[switch]$NoShortcut,[switch]$PrepareOnly,[switch]$Windowed,[switch]$Classic,[switch]$SafeMenu,[switch]$Diagnostics,[switch]$TrafficRecorderExperimental) Set-Content -LiteralPath $env:SALVAGE_TEST_LAUNCH -Value "$($Diagnostics.IsPresent),$($TrafficRecorderExperimental.IsPresent)"'
 Set-Content -LiteralPath $gameScript -Value $newScript
 $gameFiles['Play-Operation-Salvage.ps1']=(Get-FileHash -LiteralPath $gameScript).Hash
 @{files=$gameFiles}|ConvertTo-Json|Set-Content -LiteralPath (Join-Path $release 'manifest.json')
 foreach($enabled in $false,$true){
  & $worker -Mode Play -GameDirectory 'fixture' -Diagnostics:$enabled 6>&1|Out-Null
  if((Get-Content -LiteralPath $env:SALVAGE_TEST_LAUNCH -Raw).Trim() -ne "$enabled,$enabled"){throw "Incorrect diagnostics and recorder forwarding: $enabled"}
 }
 $published=Join-Path $root 'published';$package=Join-Path $root 'package'
 New-Item -ItemType Directory -Path $published,$package|Out-Null
 Set-Content -LiteralPath (Join-Path $published 'Operation-Salvage-Setup.exe') -Value 'published installer'
 Set-Content -LiteralPath (Join-Path $published 'launcher-manifest.json') -Value 'published launcher manifest'
 Set-Content -LiteralPath (Join-Path $published 'old-game.bin') -Value 'old game'
 $oldFiles=@{}
 foreach($name in 'Operation-Salvage-Setup.exe','launcher-manifest.json','old-game.bin'){$oldFiles[$name]=(Get-FileHash -LiteralPath (Join-Path $published $name)).Hash}
 @{sourceRevision=('a'*40);files=$oldFiles}|ConvertTo-Json|Set-Content -LiteralPath (Join-Path $published 'manifest.json')
 Set-Content -LiteralPath (Join-Path $package 'new-game.bin') -Value 'new game'
 Set-Content -LiteralPath (Join-Path $package 'Operation-Salvage-Setup.exe') -Value 'stale installer'
 $packageRevision=(& git.exe rev-parse HEAD).Trim()
 $packageScript=Join-Path $package 'Play-Operation-Salvage.ps1'
 & $env:ComSpec /c "git show ${packageRevision}:scripts/operation-salvage/lan-release/Play-Operation-Salvage.ps1 > `"$packageScript`""
 if($LASTEXITCODE -ne 0){throw 'Could not extract the historical package launch script'}
 $packageFiles=@{}
 foreach($name in 'Operation-Salvage-Setup.exe','new-game.bin','Play-Operation-Salvage.ps1'){$packageFiles[$name]=(Get-FileHash -LiteralPath (Join-Path $package $name)).Hash}
 @{sourceRevision=$packageRevision;files=$packageFiles}|ConvertTo-Json|Set-Content -LiteralPath (Join-Path $package 'manifest.json')
 $global:salvagePublishVerified=$false
 function git {
  $global:LASTEXITCODE=0
  if($args[0] -eq 'clone'){
   $destination=$args[-1];New-Item -ItemType Directory -Path $destination|Out-Null
   Copy-Item -Path (Join-Path $published '*') -Destination $destination
  }elseif($args[2] -in @('rev-parse','hash-object')){
   & git.exe @args
  }elseif($args[2] -eq 'add'){
   $stage=$args[1];$publishedManifest=Get-Content -LiteralPath (Join-Path $stage 'manifest.json') -Raw|ConvertFrom-Json
   if((Get-Content -LiteralPath (Join-Path $stage 'Operation-Salvage-Setup.exe') -Raw).Trim() -ne 'published installer'){throw 'Game publish replaced launcher installer'}
   if((Get-Content -LiteralPath (Join-Path $stage 'launcher-manifest.json') -Raw).Trim() -ne 'published launcher manifest'){throw 'Game publish replaced launcher manifest'}
   if($publishedManifest.files.'Operation-Salvage-Setup.exe' -ne $oldFiles['Operation-Salvage-Setup.exe']){throw 'Game manifest has wrong installer hash'}
   if($publishedManifest.files.PSObject.Properties['launcher-manifest.json']){throw 'Launcher metadata must not become a game package file'}
   if(Test-Path -LiteralPath (Join-Path $stage 'old-game.bin')){throw 'Removed game file remains'}
   $global:salvagePublishVerified=$true
  }elseif($args[2] -eq 'diff'){$global:LASTEXITCODE=1}
 }
 & (Join-Path $launcher 'Publish-PlayerRelease.ps1') -PackageDirectory $package
 if(!$global:salvagePublishVerified){throw 'Game publish fixture did not reach staging'}
 Set-Content -LiteralPath (Join-Path $package 'Play-Operation-Salvage.ps1') -Value $oldScript
 $packageFiles['Play-Operation-Salvage.ps1']=(Get-FileHash -LiteralPath (Join-Path $package 'Play-Operation-Salvage.ps1')).Hash
 @{sourceRevision=$packageRevision;files=$packageFiles}|ConvertTo-Json|Set-Content -LiteralPath (Join-Path $package 'manifest.json')
 $global:salvagePublishVerified=$false;$failed=$false
 try{& (Join-Path $launcher 'Publish-PlayerRelease.ps1') -PackageDirectory $package}catch{
  if($_.Exception.Message -notmatch 'does not match source revision'){throw}
  $failed=$true
 }
 if(!$failed -or $global:salvagePublishVerified){throw 'Publisher accepted stale game launch script'}
 Write-Host 'Launcher update checks passed'
}finally{
 if($null -ne $originalLocal){$env:LOCALAPPDATA=$originalLocal}
 Remove-Variable -Name salvagePublishVerified -Scope Global -ErrorAction SilentlyContinue
 Remove-Item Env:\SALVAGE_TEST_LAUNCH -ErrorAction SilentlyContinue
 if(Test-Path -LiteralPath $root){Remove-Item -LiteralPath $root -Recurse -Force}
}
