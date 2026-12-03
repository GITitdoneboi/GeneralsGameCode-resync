[CmdletBinding()]
param(
 [Parameter(Mandatory=$true)][string]$Binary,
 [Parameter(Mandatory=$true)][string]$Runtime,
 [Parameter(Mandatory=$true)][string]$Profile,
 [ValidateSet('Test','USA05','GLA03','GLA05')][string]$Map='Test',
 [switch]$Windowed,
 [switch]$ObserveAI
)
$ErrorActionPreference='Stop'
$Binary=(Resolve-Path -LiteralPath $Binary).Path
$Runtime=(Resolve-Path -LiteralPath $Runtime).Path
if($Binary -notlike '*\build\*' -or $Runtime -notlike '*\build\*' -or $Profile -notlike '*\build\*'){
 throw 'Use only isolated build runtime and profile paths'
}
$campaignMarker=$null
if($Map -eq 'Test'){
 $mapdir=Join-Path $Profile 'Maps\operation_salvage_test'
 python (Join-Path $PSScriptRoot 'generate_map.py') $mapdir --solo
 if($LASTEXITCODE -ne 0){throw 'Solo map generation failed'}
 $mapPath=Join-Path $mapdir 'operation_salvage_test.map'
} else {
 $installedName='MD_'+$Map
 $campaignMarker=$installedName+'.map'
 $mapPath="Maps\$installedName\$campaignMarker"
 if(!(Test-Path (Join-Path $Runtime 'MapsZH.big'))){throw 'Installed map archive not present'}
}
$exe=Join-Path $Runtime ('generalszh-salvage-playtest-'+[guid]::NewGuid().ToString('N').Substring(0,8)+'.exe')
Copy-Item -LiteralPath $Binary $exe
$vars=@('GENERALS_GFX','GENERALS_RESYNC_TEST_USERDATA','GENERALS_SALVAGE_SOLO_PREVIEW','GENERALS_SALVAGE_CAMPAIGN_PREVIEW','GENERALS_SALVAGE_OBSERVE_AI')
$saved=@{};foreach($v in $vars){$saved[$v]=[Environment]::GetEnvironmentVariable($v,'Process')}
try {
 $env:GENERALS_GFX='vulkan'
 $env:GENERALS_SALVAGE_OBSERVE_AI=if($ObserveAI){'1'}else{$null}
 $env:GENERALS_RESYNC_TEST_USERDATA=$Profile
 $env:GENERALS_SALVAGE_SOLO_PREVIEW=$mapPath
 [Environment]::SetEnvironmentVariable('GENERALS_SALVAGE_CAMPAIGN_PREVIEW',$campaignMarker,'Process')
 if(!(Test-Path (Join-Path $Profile 'Options.ini'))){
  'Resolution = 1600 900','IdealStaticGameLOD = High','StaticGameLOD = High'|Set-Content (Join-Path $Profile 'Options.ini') -Encoding ascii
 }
 $mode=if($Windowed){'-win'}else{'-fullscreen'}
 if(!$Windowed){
  Add-Type -AssemblyName System.Windows.Forms
  $bounds=[Windows.Forms.Screen]::PrimaryScreen.Bounds
  $options=Join-Path $Profile 'Options.ini'
  $resolution='Resolution = {0} {1}' -f $bounds.Width,$bounds.Height
  $lines=Get-Content -LiteralPath $options
  if($lines -match '^Resolution\s*='){
   $lines=$lines -replace '^Resolution\s*=.*$',$resolution
  }else{$lines+=,$resolution}
  $lines|Set-Content -LiteralPath $options -Encoding ascii
 }
 Start-Process $exe -WorkingDirectory $Runtime -ArgumentList "$mode -nologo -noshellmap -useCwd" -PassThru
} finally {foreach($v in $vars){[Environment]::SetEnvironmentVariable($v,$saved[$v],'Process')}}
