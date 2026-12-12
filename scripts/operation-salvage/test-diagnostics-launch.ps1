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
   (Environment.GetEnvironmentVariable("GENERALS_SALVAGE_TEST")??"<unset>"));
 }
}
'@
 $src=Join-Path $root 'fixture.cs'
 Set-Content -LiteralPath $src -Value $source -Encoding UTF8
 $compiler=Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
 & $compiler /nologo "/out:$(Join-Path $package 'generalszh-salvage-lan.exe')" $src
 if($LASTEXITCODE -ne 0){throw 'Could not compile isolated game fixture'}
 foreach($name in 'SalvageTitle.tga','SalvageLogo.tga','SalvageMenuTheme.mp3'){
  Set-Content -LiteralPath (Join-Path $package $name) -Value 'fixture'
 }
 foreach($name in 'INIZH.big','MapsZH.big','W3DZH.big','WindowZH.big','TerrainZH.big','TexturesZH.big','generalszh.exe','Data\Cursors\sccpointer.ani'){
  Set-Content -LiteralPath (Join-Path $game $name) -Value 'fixture'
 }
 @{sourceRevision='0123456789012345678901234567890123456789';files=@{}} |
  ConvertTo-Json | Set-Content -LiteralPath (Join-Path $package 'manifest.json')
 foreach($enabled in $false,$true){
  $env:GENERALS_SALVAGE_DIAGNOSTICS='1'
  $env:GENERALS_SALVAGE_DIAGNOSTICS_SESSION='inherited'
  $env:GENERALS_SALVAGE_TEST='1'
  & (Join-Path $package 'Play-Operation-Salvage.ps1') -GameDirectory $game -ProfileRoot $profile -NoShortcut -Windowed -Diagnostics:$enabled
  $values=@(Get-Content -LiteralPath (Join-Path $profile 'UserData\fixture-env.txt'))
  $expected=if($enabled){'1'}else{'<unset>'}
  if($values.Count -ne 3 -or $values[0] -ne $expected -or $values[1] -ne '<unset>' -or $values[2] -ne '<unset>'){
   throw "Incorrect launch environment for Diagnostics=$enabled : $($values -join ',')"
  }
  Write-Host "Diagnostics=$enabled environment verified"
 }
} finally {
 if(Test-Path -LiteralPath $root){Remove-Item -LiteralPath $root -Recurse -Force}
}
