[CmdletBinding()]
param()
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$run=Join-Path $root ('build\checkpoint-capture-regression\'+(Get-Date -Format 'yyyyMMdd-HHmmss')+'-'+[guid]::NewGuid().ToString('N').Substring(0,8))
New-Item -ItemType Directory $run -Force|Out-Null
Write-Host "CHECKPOINT_CAPTURE_REGRESSION run=$run"
$common=@{Players=3;AIPlayers=3;LateToken=$true;Frame=900;FollowFrames=300;Seed=12345;TimeoutSeconds=480}
Write-Host 'CHECKPOINT_CONTROL_BEGIN'
& (Join-Path $PSScriptRoot 'compare-multi-lan-resync.ps1') @common *> (Join-Path $run 'control.log')
$control=Get-Content (Join-Path $run 'control.log') -Raw
if($control -notmatch 'MULTI_RECOVERY_PASS players=3 matching_frames=301'){throw 'Control match did not pass'}
if($control -notmatch 'logs=(D:\\[^\s]+)'){throw 'Control run path missing'}
$controlRun=$Matches[1]
Write-Host 'CHECKPOINT_CAPTURE_BEGIN'
& (Join-Path $PSScriptRoot 'compare-multi-lan-resync.ps1') @common -CaptureFrame 300 *> (Join-Path $run 'capture.log')
$capture=Get-Content (Join-Path $run 'capture.log') -Raw
if($capture -notmatch 'MULTI_RECOVERY_PASS players=3 matching_frames=301'){throw 'Capture match did not pass'}
if($capture -notmatch 'logs=(D:\\[^\s]+)'){throw 'Capture run path missing'}
$captureRun=$Matches[1]
if($capture -notmatch 'CHECKPOINT_CAPTURE_AGREEMENT players=3 frame=300 signature=([0-9A-F]{8}) ([0-9A-F]{8}) (\d+)'){throw 'Capture agreement marker missing'}
$crc=$Matches[1];$rng=$Matches[2];$counter=$Matches[3]
Write-Host "CHECKPOINT_CAPTURE_AGREEMENT players=3 frame=300 crc=$crc rng=$rng counter=$counter"
$controlFault=Get-Content "$controlRun\slot2\startup-trace.txt" -Raw
$captureFault=Get-Content "$captureRun\slot2\startup-trace.txt" -Raw
if($controlFault -notmatch 'NATIVE_FAULT_INJECTED frame=900 before=([0-9A-F]{8})'){throw 'Control pre-fault CRC missing'}
$preFault=$Matches[1]
if($captureFault -notmatch "NATIVE_FAULT_INJECTED frame=900 before=$preFault\b"){throw 'Checkpoint save affected pre-fault state'}
$reference=@{}
foreach($line in Get-Content "$controlRun\slot0\checkpoint-frames.txt"){$reference[$line.Split(' ')[0]]=$line}
$matched=0
foreach($line in Get-Content "$captureRun\slot0\checkpoint-frames.txt"){
  $frame=$line.Split(' ')[0]
  if($reference.ContainsKey($frame)){
    if($reference[$frame] -ne $line){throw "Capture/control later state differs at $frame"}
    $matched++
  }
}
if($matched -lt 250){throw "Insufficient overlap: $matched frames"}
Write-Host "CHECKPOINT_CAPTURE_CONTROL_PASS before_fault_crc=$preFault matching_later_frames=$matched"
$snapshot="$captureRun\slot0\Save\resync-periodic.sav"
Write-Host "CHECKPOINT_RELOAD_BEGIN snapshot=$snapshot"
& (Join-Path $PSScriptRoot 'compare-multi-lan-resync.ps1') -Players 3 -AIPlayers 3 -LateToken -LoadOnlySnapshot $snapshot -ExpectedLoadCRC $crc -ExpectedLoadRNG $rng -Seed 12345 -TimeoutSeconds 180 *> (Join-Path $run 'reload.log')
$reload=Get-Content (Join-Path $run 'reload.log') -Raw
if($reload -notmatch 'LOAD_ONLY_MATCH players=3 ai=3 authoritativeVerified=True'){throw 'Checkpoint reload verification failed'}
Write-Host "CHECKPOINT_CAPTURE_RELOAD_PASS frame=300 crc=$crc rng=$rng"
Write-Host "CHECKPOINT_PROBE_COMPLETE control=$controlRun capture=$captureRun"

