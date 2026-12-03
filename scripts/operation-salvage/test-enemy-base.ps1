[CmdletBinding()]
param(
 [Parameter(Mandatory=$true)][string]$Binary,
 [Parameter(Mandatory=$true)][string]$Runtime,
 [ValidateRange(3600,18000)][int]$FrameTarget=5400
)
$ErrorActionPreference='Stop'
if($FrameTarget % 300){throw 'FrameTarget must be a multiple of 300.'}
$Binary=(Resolve-Path -LiteralPath $Binary).Path
$Runtime=(Resolve-Path -LiteralPath $Runtime).Path
if($Binary -notlike '*\build\*' -or $Runtime -notlike '*\build\*'){throw 'Use only isolated build paths.'}
$profile=Join-Path (Split-Path $Binary -Parent) ('base-qa-'+[guid]::NewGuid().ToString('N').Substring(0,8))
$mapdir=Join-Path $profile 'Maps\operation_salvage_test'
python (Join-Path $PSScriptRoot 'generate_map.py') $mapdir --solo
if($LASTEXITCODE -ne 0){throw 'Original test map generation failed.'}
'IdealStaticGameLOD = High','StaticGameLOD = High'|Set-Content (Join-Path $profile 'Options.ini') -Encoding ascii
$exe=Join-Path $Runtime ('generalszh-salvage-base-qa-'+[guid]::NewGuid().ToString('N').Substring(0,8)+'.exe')
Copy-Item -LiteralPath $Binary -Destination $exe
$log=Join-Path $profile 'startup-trace.txt'
$vars=@{
 GENERALS_GFX='null'
 GENERALS_RESYNC_TEST_USERDATA=$profile
 GENERALS_RESYNC_TEST_PEER_ROLE='soloqa'
 GENERALS_SALVAGE_SOLO_PREVIEW=(Join-Path $mapdir 'operation_salvage_test.map')
 GENERALS_SALVAGE_BASE_QA='1'
 GENERALS_SALVAGE_CAMPAIGN_PREVIEW=$null
}
$saved=@{}
foreach($v in $vars.Keys){$saved[$v]=[Environment]::GetEnvironmentVariable($v,'Process')}
$p=$null
try {
 foreach($v in $vars.Keys){[Environment]::SetEnvironmentVariable($v,$vars[$v],'Process')}
 $p=Start-Process $exe -WorkingDirectory $Runtime -ArgumentList '-headless -nologo -noshellmap -useCwd' -PassThru
 foreach($v in $vars.Keys){[Environment]::SetEnvironmentVariable($v,$saved[$v],'Process')}
 Write-Output "Profile: $profile | PID: $($p.Id)"
 $timer=[Diagnostics.Stopwatch]::StartNew()
 $last=0
 do {
  if($p.HasExited){throw "QA process exited early: $($p.ExitCode)"}
  if($timer.Elapsed.TotalSeconds -gt ($FrameTarget/30+90)){throw 'Timed out waiting for simulation.'}
  if(Test-Path $log){
   $line=Select-String -Path $log -Pattern '^SALVAGE_BASE frame=' | Select-Object -Last 1
   if($line -and $line.Line -match 'frame=(\d+)'){
    $frame=[int]$Matches[1]
    if($frame -gt $last){Write-Output $line.Line;$last=$frame}
   }
  }
  if($last -lt $FrameTarget){Start-Sleep -Seconds 5}
 } while($last -lt $FrameTarget)
 $fields=@{}
 foreach($match in [regex]::Matches($line.Line,'(\w+)=(\d+)')){$fields[$match.Groups[1].Value]=[int]$match.Groups[2].Value}
 $checks=[ordered]@{
  CompleteBase=($fields.power -gt 0 -and $fields.supply -gt 0 -and $fields.barracks -gt 0 -and $fields.factory -gt 0)
  SupplyAircraft=($fields.chinook -gt 0)
  ReinforcedInfantry=($fields.rangers -gt 10)
  ReinforcedArmor=($fields.tanks -gt 1)
  OpeningHeroes=($fields.heroes -eq 3)
 }
 foreach($name in $checks.Keys){Write-Output ('{0}: {1}' -f $name,$(if($checks[$name]){'PASS'}else{'FAIL'}))}
 Select-String -Path $log -Pattern '^SALVAGE_PRODUCTION' | Select-Object -Last 12 | ForEach-Object Line
 if($checks.Values -contains $false){throw 'One or more construction/production checks failed.'}
} finally {
 foreach($v in $vars.Keys){[Environment]::SetEnvironmentVariable($v,$saved[$v],'Process')}
 if($p -and !$p.HasExited){Stop-Process -Id $p.Id -Force; $p.WaitForExit()}
 Remove-Item -LiteralPath $exe -Force -ErrorAction SilentlyContinue
}
