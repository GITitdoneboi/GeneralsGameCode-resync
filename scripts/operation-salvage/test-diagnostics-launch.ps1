$ErrorActionPreference='Stop'
$root=Join-Path ([IO.Path]::GetTempPath()) ('salvage-diagnostics-test-'+[Guid]::NewGuid().ToString('N'))
$package=Join-Path $root 'package'
$game=Join-Path $root 'game'
$profile=Join-Path $root 'profile'
try {
 New-Item -ItemType Directory -Force $package,$game,$profile,(Join-Path $game 'Data\Cursors') | Out-Null
 Copy-Item (Join-Path $PSScriptRoot 'lan-release\Play-Operation-Salvage.ps1') $package
 Copy-Item (Join-Path $PSScriptRoot '..\drop-in\Find-ZeroHour.ps1') $package
 $source=@'
using System;
using System.IO;
class Fixture {
 static void Main() {
  string path=Path.Combine(Environment.GetEnvironmentVariable("GENERALS_RESYNC_PRIVATE_USERDATA"),"fixture-env.txt");
  File.WriteAllText(path,(Environment.GetEnvironmentVariable("GENERALS_SALVAGE_DIAGNOSTICS")??"<unset>")+"\n"+
   (Environment.GetEnvironmentVariable("GENERALS_SALVAGE_DIAGNOSTICS_SESSION")??"<unset>")+"\n"+
   (Environment.GetEnvironmentVariable("GENERALS_SALVAGE_TEST")??"<unset>")+"\n"+
   (Environment.GetEnvironmentVariable("GENERALS_SALVAGE_TRAFFIC_RECORDER_PROTOTYPE")??"<unset>"));
 }
}
'@
 $src=Join-Path $root 'fixture.cs'
 Set-Content -LiteralPath $src -Value $source -Encoding UTF8
 $compiler=Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
 & $compiler /nologo "/out:$(Join-Path $package 'generalszh-salvage-lan.exe')" $src
 if($LASTEXITCODE -ne 0){throw 'Could not compile isolated game fixture'}
 foreach($name in 'SalvageTitle.tga','SalvageLogo.tga','SalvageMenuTheme.mp3','SLV_CROSSBOW.w3d'){
  Set-Content -LiteralPath (Join-Path $package $name) -Value 'fixture'
 }
 foreach($name in 'INIZH.big','MapsZH.big','W3DZH.big','WindowZH.big','TerrainZH.big','TexturesZH.big','generalszh.exe','Data\Cursors\sccpointer.ani'){
  Set-Content -LiteralPath (Join-Path $game $name) -Value 'fixture'
 }
 @{sourceRevision='0123456789012345678901234567890123456789';files=@{}} |
  ConvertTo-Json | Set-Content -LiteralPath (Join-Path $package 'manifest.json')
 foreach($case in @(@{diagnostics=$false;recorder=$false},@{diagnostics=$true;recorder=$false},@{diagnostics=$false;recorder=$true})){
  $enabled=$case.diagnostics
  $recorder=$case.recorder
  $env:GENERALS_SALVAGE_DIAGNOSTICS='1'
  $env:GENERALS_SALVAGE_DIAGNOSTICS_SESSION='inherited'
  $env:GENERALS_SALVAGE_TEST='1'
  $env:GENERALS_SALVAGE_TRAFFIC_RECORDER_PROTOTYPE='1'
  & (Join-Path $package 'Play-Operation-Salvage.ps1') -GameDirectory $game -ProfileRoot $profile -NoShortcut -Windowed -Diagnostics:$enabled -TrafficRecorderExperimental:$recorder
  $values=@(Get-Content -LiteralPath (Join-Path $profile 'UserData\fixture-env.txt'))
  $expected=if($enabled -or $recorder){'1'}else{'<unset>'}
  $expectedRecorder=if($enabled -or $recorder){'1'}else{'<unset>'}
  if($values.Count -ne 4 -or $values[0] -ne $expected -or $values[1] -ne '<unset>' -or $values[2] -ne '<unset>' -or $values[3] -ne $expectedRecorder){
   throw "Incorrect launch environment for Diagnostics=$enabled Recorder=$recorder : $($values -join ',')"
  }
  Write-Host "Diagnostics=$enabled Recorder=$recorder environment verified"
 }
 $files=[ordered]@{}
 foreach($name in 'generalszh-salvage-lan.exe','Play-Operation-Salvage.ps1','Find-ZeroHour.ps1','SalvageTitle.tga','SalvageLogo.tga','SalvageMenuTheme.mp3','SLV_CROSSBOW.w3d'){
  $files[$name]=(Get-FileHash -LiteralPath (Join-Path $package $name)).Hash
 }
 @{sourceRevision='0123456789012345678901234567890123456789';files=$files} |
  ConvertTo-Json | Set-Content -LiteralPath (Join-Path $package 'manifest.json')
 $env:LOCALAPPDATA=Join-Path $root 'local'
 function Get-Process { param($Name,[object]$ErrorAction) }
 function Invoke-RestMethod { param($Uri,$Headers,$TimeoutSec) @{sha=('a'*40)} }
 function Invoke-WebRequest {
  param([switch]$UseBasicParsing,$Uri,$OutFile,$TimeoutSec)
  Copy-Item -LiteralPath (Join-Path $package (($Uri -split '/')[-1])) -Destination $OutFile
 }
 $worker=Join-Path $root 'Operation-Salvage-Launcher.ps1'
 $workerSource=Get-Content -LiteralPath (Join-Path $PSScriptRoot 'launcher\Operation-Salvage-Launcher.ps1') -Raw
 $workerSource.Replace('Local\OperationSalvageUpdater',('Local\OperationSalvageTest'+[Guid]::NewGuid().ToString('N'))) |
  Set-Content -LiteralPath $worker -Encoding UTF8
 $output=Join-Path $env:LOCALAPPDATA 'OperationSalvageLAN\087f551ca\UserData\fixture-env.txt'
 foreach($enabled in $false,$true){
  & $worker -Mode Play -GameDirectory $game -Windowed -Diagnostics:$enabled
  $values=@(Get-Content -LiteralPath $output)
  $expected=if($enabled){'1'}else{'<unset>'}
  if($values.Count -ne 4 -or $values[0] -ne $expected -or $values[1] -ne '<unset>' -or $values[2] -ne '<unset>' -or $values[3] -ne $expected){
   throw "Incorrect full launcher environment for Diagnostics=$enabled : $($values -join ',')"
  }
  Write-Host "Full launcher Diagnostics=$enabled verified"
 }
 $oldWorker=Join-Path $root 'old-launcher.ps1'
 $oldContent=& git.exe show '878392acb66e8ff9479071a118ec8a28d4c05eac:scripts/operation-salvage/launcher/Operation-Salvage-Launcher.ps1'
 if($LASTEXITCODE -ne 0){throw 'Cannot read published launcher for compatibility test'}
 ($oldContent -join "`n").Replace('Local\OperationSalvageUpdater',('Local\OperationSalvageTest'+[Guid]::NewGuid().ToString('N'))) |
  Set-Content -LiteralPath $oldWorker -Encoding UTF8
 foreach($enabled in $false,$true){
  & $oldWorker -Mode Play -GameDirectory $game -Windowed -Diagnostics:$enabled
  $values=@(Get-Content -LiteralPath $output)
  $expected=if($enabled){'1'}else{'<unset>'}
  if($values.Count -ne 4 -or $values[0] -ne $expected -or $values[3] -ne $expected){throw "Published launcher compatibility failed for Diagnostics=$enabled"}
  Write-Host "Published launcher Diagnostics=$enabled verified"
 }
} finally {
 if(Test-Path -LiteralPath $root){Remove-Item -LiteralPath $root -Recurse -Force}
}
