[CmdletBinding()]
param(
  [ValidateSet('quick','active','marathon','all')][string]$Profile='quick',
  [string[]]$Case,
  [switch]$StopOnFailure
)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$run=Join-Path $root ('build\stress-matrix\'+(Get-Date -Format 'yyyyMMdd-HHmmss')+'-'+[guid]::NewGuid().ToString('N').Substring(0,8))
New-Item -ItemType Directory $run -Force|Out-Null
$matrix=[Collections.Generic.List[object]]::new()
function Add-Case([string]$Name,[string]$Group,[string]$Script,[hashtable]$Parameters){
  $matrix.Add([pscustomobject]@{Name=$Name;Group=$Group;Script=$Script;Parameters=$Parameters})
}
$multi='compare-multi-lan-resync.ps1'
$lobby='test-private-lan-compatibility.ps1'
foreach($n in 2..8){
  Add-Case "recover-$n" 'quick' $multi @{Players=$n;LateToken=$true;FollowFrames=300}
}
foreach($n in 3..8){
  Add-Case "host-outlier-$n" 'quick' $multi @{Players=$n;LateToken=$true;HostFault=$true;FollowFrames=300;TimeoutSeconds=360}
}
foreach($n in 4,6,8){
  Add-Case "tie-guest-$n" 'quick' $multi @{Players=$n;LateToken=$true;TieFault=$true;TieAuthority=[int]($n/2);FollowFrames=300;TimeoutSeconds=480}
}
foreach($n in 4,6,8){
  Add-Case "rollback-tie-$n" 'quick' $multi @{Players=$n;LateToken=$true;Seed=12345;CaptureFrame=120;Frame=240;Journal=$true;LiveRollback=$true;TieFault=$true;FollowFrames=300;TimeoutSeconds=480}
}
Add-Case 'rollback-history-disagreement-4' 'quick' $multi @{Players=4;LateToken=$true;Seed=12345;CaptureFrame=120;Frame=240;Journal=$true;LiveRollback=$true;TieFault=$true;HistoryBadSlot=2;TieAuthority=2;FollowFrames=300;TimeoutSeconds=480}
Add-Case 'rollback-graphical-4' 'quick' $multi @{Players=4;LateToken=$true;Graphical=$true;Seed=12345;CaptureFrame=120;Frame=240;Journal=$true;LiveRollback=$true;TieFault=$true;FollowFrames=300;TimeoutSeconds=480}
Add-Case 'rollback-older-checkpoint-4' 'quick' $multi @{Players=4;LateToken=$true;Seed=12345;CaptureFrame=120;Frame=220;Journal=$true;LiveRollback=$true;TieFault=$true;PeriodicRollback=$true;FollowFrames=300;TimeoutSeconds=480}
Add-Case 'rollback-newer-checkpoint-4' 'quick' $multi @{Players=4;LateToken=$true;Seed=12345;CaptureFrame=120;Frame=260;Journal=$true;LiveRollback=$true;TieFault=$true;PeriodicRollback=$true;FollowFrames=300;TimeoutSeconds=480}
Add-Case 'rollback-corrupted-checkpoint-4' 'quick' $multi @{Players=4;LateToken=$true;Seed=12345;CaptureFrame=120;Frame=260;Journal=$true;LiveRollback=$true;TieFault=$true;PeriodicRollback=$true;CorruptCheckpointSlot=2;FollowFrames=300;TimeoutSeconds=480}
Add-Case 'rollback-corrupt-journal-4' 'quick' $multi @{Players=4;LateToken=$true;Seed=12345;CaptureFrame=120;Frame=260;Journal=$true;LiveRollback=$true;TieFault=$true;PeriodicRollback=$true;CorruptJournalSlot=2;CorruptJournalIndex=1;FollowFrames=300;TimeoutSeconds=480}
Add-Case 'rollback-both-invalid-manual-4' 'quick' $multi @{Players=4;LateToken=$true;Seed=12345;CaptureFrame=120;Frame=260;Journal=$true;LiveRollback=$true;TieFault=$true;PeriodicRollback=$true;CorruptCheckpointSlot=2;CorruptJournalSlot=2;CorruptJournalIndex=0;TieAuthority=2;FollowFrames=300;TimeoutSeconds=480}
Add-Case 'rollback-guest-drop-4' 'quick' $multi @{Players=4;LateToken=$true;Seed=12345;CaptureFrame=120;Frame=240;Journal=$true;LiveRollback=$true;TieFault=$true;DropPeerDuringRollback=2;FollowFrames=300;TimeoutSeconds=480}
Add-Case 'rollback-coordinator-drop-4' 'quick' $multi @{Players=4;LateToken=$true;Seed=12345;CaptureFrame=120;Frame=240;Journal=$true;LiveRollback=$true;TieFault=$true;DropPeerDuringRollback=0;FollowFrames=300;TimeoutSeconds=480}
Add-Case 'rollback-periodic-real-4' 'active' $multi @{Players=4;AIPlayers=4;LateToken=$true;Seed=12345;CaptureFrame=300;Frame=2200;Journal=$true;LiveRollback=$true;TieFault=$true;PeriodicRollback=$true;PeriodicRealSchedule=$true;FollowFrames=300;TimeoutSeconds=480}
Add-Case 'rollback-active-4' 'active' $multi @{Players=4;AIPlayers=4;LateToken=$true;Seed=12345;CaptureFrame=300;Frame=900;Journal=$true;LiveRollback=$true;TieFault=$true;FollowFrames=300;TimeoutSeconds=480}
Add-Case 'tie-host-4' 'quick' $multi @{Players=4;LateToken=$true;TieFault=$true;TieAuthority=0;FollowFrames=300}
Add-Case 'tie-abort-4' 'quick' $multi @{Players=4;LateToken=$true;TieFault=$true;FollowFrames=300}
Add-Case 'tie-gui-4' 'quick' $multi @{Players=4;LateToken=$true;TieFault=$true;TieAuthority=2;Graphical=$true;ExerciseTieDialog=$true;FollowFrames=300;TimeoutSeconds=360}
Add-Case 'tie-gui-abort-4' 'quick' $multi @{Players=4;LateToken=$true;TieFault=$true;Graphical=$true;ExerciseTieDialog=$true;FollowFrames=300;TimeoutSeconds=360}
Add-Case 'host-migration-4' 'quick' $multi @{Players=4;LateToken=$true;HostExitFrame=60;Frame=300;FollowFrames=300;TimeoutSeconds=360}
Add-Case 'host-migration-8' 'quick' $multi @{Players=8;LateToken=$true;HostExitFrame=60;Frame=300;FollowFrames=300;TimeoutSeconds=480}
Add-Case 'graphical-host-f8-3' 'quick' $multi @{Players=3;LateToken=$true;HostFault=$true;Graphical=$true;KeyFault=$true;FollowFrames=300;TimeoutSeconds=360}
foreach($n in 5,8){
  Add-Case "split-crc-$n" 'quick' $multi @{Players=$n;LateToken=$true;SplitCRC=$true;FollowFrames=300}
}
foreach($n in 2,8){
  Add-Case "auth-reject-$n" 'quick' $multi @{Players=$n;LateToken=$true;WrongToken=$true}
}
foreach($n in 3..8){
  Add-Case "kick-$n" 'quick' $multi @{Players=$n;LateToken=$true;RepeatDecision='kick';FollowFrames=600}
}
Add-Case 'object-id-gap' 'quick' $multi @{Players=3;LateToken=$true;ObjectIDGap=1024;FollowFrames=300}
Add-Case 'slow-host-restore' 'quick' $multi @{Players=3;LateToken=$true;HostRestoreDelaySeconds=25;FollowFrames=300}
Add-Case 'slow-guest-restore' 'quick' $multi @{Players=3;LateToken=$true;GuestRestoreDelaySeconds=25;FollowFrames=300}
Add-Case 'retry-3' 'quick' $multi @{Players=3;LateToken=$true;RepeatDecision='retry';FollowFrames=600}
Add-Case 'split-outlier-abort' 'quick' $multi @{Players=3;LateToken=$true;RepeatDecision='abort';SecondFaultSlot=0;FollowFrames=600}
Add-Case 'post-kick-third-recovery' 'quick' $multi @{Players=3;LateToken=$true;RepeatDecision='kick';PostKickFaultSlot=1;FollowFrames=1100}
Add-Case 'drop-peer-before-ack' 'quick' $multi @{Players=3;LateToken=$true;GuestRestoreDelaySeconds=25;DropPeerAfterSnapshot=2;FollowFrames=300}
Add-Case 'graphical-f8-2' 'quick' $multi @{Players=2;Graphical=$true;KeyFault=$true;LateToken=$true;FollowFrames=300}
Add-Case 'graphical-kick-dialog' 'quick' $multi @{Players=3;Graphical=$true;KeyFault=$true;LateToken=$true;RepeatDecision='kick';ExerciseHostDialog=$true;FollowFrames=600}
Add-Case 'graphical-kick-8' 'quick' $multi @{Players=8;Graphical=$true;KeyFault=$true;LateToken=$true;RepeatDecision='kick';RepeatSlot=1;ExerciseHostDialog=$true;FollowFrames=600;TimeoutSeconds=360}
Add-Case 'lobby-identical-8' 'quick' $lobby @{Players=8}
Add-Case 'lobby-different-exe-3' 'quick' $lobby @{Players=3;DifferentExe=$true}
Add-Case 'lobby-different-ini-8' 'quick' $lobby @{Players=8;DifferentFile=$true}
Add-Case 'lobby-custom-camera-3' 'quick' $lobby @{Players=3;SameCameraHeight=600}
Add-Case 'lobby-different-map-3' 'quick' $lobby @{Players=3;DifferentMap=$true}
Add-Case 'lobby-different-map-rule-3' 'quick' $lobby @{Players=3;DifferentMapRule=$true}
Add-Case 'twilight-9000' 'active' $multi @{Players=3;AIPlayers=5;LateToken=$true;FaultPlayer=$true;Frame=9000;FollowFrames=1800;TimeoutSeconds=1200}
Add-Case 'fallen-air-toxin' 'active' $multi @{Players=2;AIPlayers=2;Graphical=$true;LateToken=$true;FaultPlayer=$true;Map='Maps\Fallen Empire\Fallen Empire.map';Seed=12345;Factions=@('FactionChinaNukeGeneral','FactionGLAStealthGeneral','FactionAmericaAirForceGeneral','FactionGLAToxinGeneral');Frame=3600;FollowFrames=900;TimeoutSeconds=600}
Add-Case 'defcon-mixed-factions' 'active' $multi @{Players=3;AIPlayers=3;LateToken=$true;Map='Maps\Defcon6\Defcon6.map';Seed=27;Factions=@('FactionAmerica','FactionChina','FactionGLA','FactionAmericaSuperWeaponGeneral','FactionChinaInfantryGeneral','FactionGLADemolitionGeneral');Frame=5400;FollowFrames=1200;TimeoutSeconds=900}
Add-Case 'active-retry' 'active' $multi @{Players=3;AIPlayers=5;LateToken=$true;FaultPlayer=$true;RepeatDecision='retry';Frame=3600;FollowFrames=1200;TimeoutSeconds=900}
Add-Case 'active-kick-and-recover' 'active' $multi @{Players=4;AIPlayers=4;LateToken=$true;FaultPlayer=$true;RepeatDecision='kick';PostKickFaultSlot=1;Frame=3600;FollowFrames=1600;TimeoutSeconds=900}
Add-Case 'active-custom-camera-600' 'active' $multi @{Players=3;AIPlayers=3;Graphical=$true;LateToken=$true;KeyFault=$true;SameCameraHeight=600;Map='Maps\Defcon6\Defcon6.map';Seed=27;Factions=@('FactionAmerica','FactionChina','FactionGLA','FactionAmericaSuperWeaponGeneral','FactionChinaInfantryGeneral','FactionGLADemolitionGeneral');Frame=3600;FollowFrames=1200;TimeoutSeconds=900}
Add-Case 'twilight-27000' 'marathon' $multi @{Players=3;AIPlayers=5;LateToken=$true;FaultPlayer=$true;Frame=27000;FollowFrames=1800;TimeoutSeconds=3000;Seed=0}
Add-Case 'twilight-54000' 'marathon' $multi @{Players=2;AIPlayers=6;LateToken=$true;Frame=54000;FollowFrames=2400;TimeoutSeconds=5400;Seed=92}
$selected=@($matrix|Where-Object {if($Case){$_.Name -in $Case}else{$Profile -eq 'all' -or $_.Group -eq $Profile}})
if($Case){foreach($name in $Case){if($name -notin $matrix.Name){throw "Unknown test case: $name"}}}
if(!$selected.Count){throw 'No matching cases'}
$results=@()
$revision=(& git -C $root rev-parse HEAD).Trim()
& git -C $root diff --quiet HEAD -- .
$dirty=$LASTEXITCODE -ne 0
$binaryHash=(Get-FileHash (Join-Path $root 'build\resync\GeneralsMD\generalszh.exe')).Hash
$selected|ConvertTo-Json -Depth 8|Set-Content (Join-Path $run 'plan.json') -Encoding UTF8
Write-Host "STRESS_MATRIX run=$run cases=$($selected.Count) source=$revision dirty=$dirty binary=$binaryHash"
foreach($entry in $selected){
  $started=Get-Date
  $log=Join-Path $run ($entry.Name+'.txt')
  Write-Host "CASE_BEGIN $($entry.Name) $(Get-Date -Format o)"
  $outcome='PASS';$failure=''
  try{
    $params=$entry.Parameters
    & (Join-Path $PSScriptRoot $entry.Script) @params *> $log
    $last=Get-Content $log -Tail 8
    if(($last -join [Environment]::NewLine) -notmatch '(_PASS |COMPAT_BLOCKED players=)'){throw 'Test exited without an explicit pass marker'}
  }catch{
    $outcome='FAIL';$failure=$_.Exception.Message
    Add-Content $log "$_"
  }
  $result=[pscustomobject]@{Case=$entry.Name;Outcome=$outcome;TimeSeconds=[math]::Round(((Get-Date)-$started).TotalSeconds,1);Error=$failure;Log=$log;SourceRevision=$revision;TrackedSourceDirty=$dirty;BinarySHA256=$binaryHash}
  $results+= $result
  $results|ConvertTo-Json -Depth 4|Set-Content (Join-Path $run 'results.json') -Encoding UTF8
  $results|Export-Csv (Join-Path $run 'results.csv') -NoTypeInformation
  Write-Host "CASE_$outcome $($entry.Name) seconds=$($result.TimeSeconds) $failure"
  if($outcome -eq 'FAIL' -and $StopOnFailure){break}
}
Write-Host "MATRIX_COMPLETE passed=$(@($results|Where-Object Outcome -eq 'PASS').Count) failed=$(@($results|Where-Object Outcome -eq 'FAIL').Count) planned=$($selected.Count) logs=$run"
if(@($results|Where-Object Outcome -eq 'FAIL').Count){throw "Stress matrix failed; consult $run"}
