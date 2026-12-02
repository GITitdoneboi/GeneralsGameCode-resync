[CmdletBinding()]
param(
 [Parameter(Mandatory=$true)][string]$Binary,
 [Parameter(Mandatory=$true)][string]$Runtime,
 [ValidateRange(120,1200)][int]$TimeoutSeconds=600,
 [switch]$NoLegacyDependencies,
 [switch]$DonorSnapshot,
 [ValidateRange(-1,3)][int]$OptOutSlot=-1
)
$ErrorActionPreference='Stop'
$Binary=(Resolve-Path -LiteralPath $Binary).Path
$Runtime=(Resolve-Path -LiteralPath $Runtime).Path
if($Runtime -notlike '*\build\*' -or $Binary -notlike '*\build\*'){throw 'Only isolated build/runtime paths are allowed'}
$root=Split-Path $PSScriptRoot -Parent
if(!(Test-Path (Join-Path $root 'build'))){throw 'Run from a repository scripts directory'}
$run=Join-Path $root ('build\gui-live-tests\'+(Get-Date -Format 'yyyyMMdd-HHmmss')+'-'+[guid]::NewGuid().ToString('N').Substring(0,8))
New-Item -ItemType Directory -Path $run -Force|Out-Null
# Keep the runtime's libraries and data adjacent to a uniquely named, verified executable.
$exe=Join-Path $Runtime ('generalszh-gui-live-'+[guid]::NewGuid().ToString('N').Substring(0,8)+'.exe')
Copy-Item -LiteralPath $Binary -Destination $exe
$dependency=Join-Path $Runtime 'libwinpthread-1.dll'
if($NoLegacyDependencies){
 foreach($name in 'd3dx8.dll','d3dx8d.dll','libwinpthread-1.dll'){
  if(Test-Path (Join-Path $Runtime $name)){throw "Unexpected dependency in SDK-free test runtime: $name"}
 }
}elseif(!(Test-Path $dependency)){
 Copy-Item -LiteralPath 'C:\msys64\mingw32\bin\libwinpthread-1.dll' -Destination $dependency
}
if((Get-FileHash $Binary).Hash -ne (Get-FileHash $exe).Hash){throw 'Fixture executable does not match isolated build'}
$names=@('GENERALS_RESYNC_TEST_AUTO_LOBBY_KEY','GENERALS_RESYNC_TEST_AUTO_LOBBY_OPTOUT_SLOT','GENERALS_RESYNC_TEST_COMPAT_LOBBY','GENERALS_RESYNC_TEST_GUI_PLAY','GENERALS_RESYNC_TEST_GRAPHICAL','GENERALS_RESYNC_TEST_PLAYERS','GENERALS_RESYNC_PRIVATE_TOKEN','GENERALS_RESYNC_TEST_USERDATA','GENERALS_RESYNC_TEST_SLOT','GENERALS_RESYNC_TEST_PEER_ROLE','GENERALS_RESYNC_TEST_AUTO','GENERALS_RESYNC_TEST_LAN','GENERALS_RESYNC_TEST_PERIODIC','GENERALS_RESYNC_TEST_FRAME','GENERALS_RESYNC_TEST_GUI_LOBBY','GENERALS_RESYNC_PRIVATE_FAULT_FRAME','GENERALS_RESYNC_TEST_JOURNAL','GENERALS_RESYNC_TEST_CHECKPOINT_CAPTURE_FRAME')
$saved=@{};foreach($v in $names){$saved[$v]=[Environment]::GetEnvironmentVariable($v,'Process')}
$procs=@()
try{
 foreach($v in $names){[Environment]::SetEnvironmentVariable($v,$null,'Process')}
 $env:GENERALS_RESYNC_TEST_COMPAT_LOBBY='1'
 $env:GENERALS_RESYNC_TEST_GUI_PLAY='1'
 $env:GENERALS_RESYNC_TEST_GRAPHICAL='1'
 $env:GENERALS_RESYNC_TEST_PLAYERS='4'
 $env:GENERALS_RESYNC_TEST_JOURNAL='1'
 $env:GENERALS_RESYNC_TEST_CHECKPOINT_CAPTURE_FRAME='2100'
 $env:GENERALS_RESYNC_TEST_AUTO_LOBBY_KEY='1'
 if($OptOutSlot -ge 1){$env:GENERALS_RESYNC_TEST_AUTO_LOBBY_OPTOUT_SLOT=[string]$OptOutSlot}
 elseif($OptOutSlot -eq 0){throw 'Host opt-out cannot test guest rejection'}
 Write-Host "GUI_LIVE_RUN $run hash=$((Get-FileHash $exe).Hash)"
 for($i=0;$i -lt 4;$i++){
  $dir=Join-Path $run "slot$i";New-Item -ItemType Directory $dir | Out-Null
  'IdealStaticGameLOD = High','StaticGameLOD = High'|Set-Content (Join-Path $dir 'Options.ini') -Encoding ascii
  $env:GENERALS_RESYNC_TEST_USERDATA=$dir
  $env:GENERALS_RESYNC_TEST_SLOT="$i"
  $env:GENERALS_RESYNC_TEST_PEER_ROLE=if($i -eq 0){'host'}else{'client'}
  # Exercise both recovery paths: 2-v-2 historical rollback, or 3-v-1 donor transfer.
  $env:GENERALS_RESYNC_PRIVATE_FAULT_FRAME=if(($DonorSnapshot -and $i -eq 1) -or (!$DonorSnapshot -and $i -lt 2)){'2200'}else{$null}
  $procs+=Start-Process $exe -WorkingDirectory $Runtime -ArgumentList '-win -nologo -noshellmap -useCwd' -PassThru -RedirectStandardOutput (Join-Path $dir 'stdout.txt') -RedirectStandardError (Join-Path $dir 'stderr.txt')
  $t=[Diagnostics.Stopwatch]::StartNew()
  while(!(Test-Path (Join-Path $dir 'compat-lobby-ready.txt'))){
   if($procs[$i].HasExited -or $t.Elapsed.TotalSeconds -gt 60){throw "Slot $i did not join lobby: $run"}
   Start-Sleep -Milliseconds 300
  }
  $expected=if($OptOutSlot -eq $i){'OPTED_OUT'}else{'OPTED_IN_NO_KEY'}
  if((Get-Content "$dir\gui-auto-key-opt-in.txt" -Raw).Trim() -ne $expected){throw "Unexpected GUI opt-in state slot $i"}
  Write-Host "GUI_LIVE_LOBBY_JOIN slot=$i"
 }
 if($OptOutSlot -ge 1){
  $t=[Diagnostics.Stopwatch]::StartNew()
  while(!(Test-Path "$run\slot0\compat-lobby-result.txt") -or !(Test-Path "$run\slot$OptOutSlot\gui-auto-key-accept-blocked.txt")){
   foreach($proc in $procs){if($proc.HasExited){throw 'Opt-out trial exited early'}}
   for($i=0;$i -lt 4;$i++){if(Test-Path "$run\slot$i\gui-live-setup-error.txt"){throw (Get-Content "$run\slot$i\gui-live-setup-error.txt" -Raw)}}
   if($t.Elapsed.TotalSeconds -gt 90){throw 'Opt-out Accept gate did not complete'}
   Start-Sleep -Milliseconds 500
  }
  if((Get-Content "$run\slot0\compat-lobby-result.txt" -Raw).Trim() -ne 'ACCEPT_BLOCKED'){throw 'Opt-out player was allowed to accept'}
  if((Get-Content "$run\slot$OptOutSlot\gui-auto-key-accept-blocked.txt" -Raw).Trim() -ne 'ACCEPT_DISABLED_AND_REJECTED'){throw 'Guest-side Accept gate failed'}
  for($i=0;$i -lt 4;$i++){
   if((Test-Path "$run\slot$i\private-compatibility.txt") -and ((Get-Content "$run\slot$i\private-compatibility.txt" -Raw) -match 'AUTO_KEY_GENERATED|AUTO_KEY_ESTABLISHED|AUTO_KEY_START_COMMITTED|AUTO_KEY_START_AUTHENTICATED')){throw 'Session key/preflight activated before all guests consented'}
   if($i -gt 0 -and $i -ne $OptOutSlot){
    if((Get-Content "$run\slot$i\gui-auto-key-consent-locked.txt" -Raw).Trim() -ne 'LOCKED_AFTER_ACCEPT'){throw "Guest $i consent was not locked after Accept"}
   }
  }
  Write-Host "GUI_AUTO_KEY_OPTOUT_ACCEPT_BLOCKED slot=$OptOutSlot"
  return
 }
 $t=[Diagnostics.Stopwatch]::StartNew()
 do {
  foreach($proc in $procs){if($proc.HasExited){throw "Graphical test process exited early: $run"}}
  $compatResult=Join-Path $run 'slot0\compat-lobby-result.txt'
  if((Test-Path $compatResult) -and (Get-Content $compatResult -Raw).Trim() -eq 'COMPAT_BLOCKED'){throw "Automatic-key preflight blocked: $run"}
  $ready=0
  for($i=0;$i -lt 4;$i++){
   $p=Join-Path $run "slot$i\gui-recovery-frames.txt"
   if((Test-Path $p) -and (Get-Content $p -Tail 1) -eq 'GUI_RECOVERY_301_FRAMES_COMPLETE'){$ready++}
  }
  if($t.Elapsed.TotalSeconds -gt $TimeoutSeconds){throw "Timed out waiting for the four observers: $run"}
  if($ready -lt 4){Start-Sleep -Milliseconds 500}
 }while($ready -lt 4)
 if((Get-Content "$run\slot0\compat-lobby-result.txt" -Raw).Trim() -ne 'COMPAT_PASS'){throw 'GUI preflight failed'}
 if((Get-Content "$run\slot0\gui-live-start-requested.txt" -Raw).Trim() -ne 'START_BUTTON_SELECTED'){throw 'Actual Start button was not used'}
 if((Get-Content "$run\slot0\gui-live-map-ready.txt" -Raw).Trim() -ne "ALL_MAPS_AVAILABLE"){throw "Map availability not verified"}
  for($i=1;$i -lt 4;$i++){
   if((Get-Content "$run\slot$i\gui-auto-key-consent-locked.txt" -Raw).Trim() -ne 'LOCKED_AFTER_ACCEPT'){throw "Guest $i consent was not locked after Accept"}
  }
 $baseline=$null;$target=$null;$viewPositions=@()
 for($i=0;$i -lt 4;$i++){
  $dir=Join-Path $run "slot$i"
  $compat=Get-Content "$dir\private-compatibility.txt" -Raw
  if($i -eq 0){
   if($compat -notmatch 'AUTO_KEY_GENERATED' -or $compat -notmatch 'AUTO_KEY_START_COMMITTED'){throw 'Host did not generate and commit automatic key'}
  }else{
   if($compat -notmatch 'AUTO_KEY_ESTABLISHED' -or $compat -notmatch 'AUTO_KEY_START_AUTHENTICATED'){throw "Guest $i did not authenticate automatic key and start"}
  }
  $p=Get-Content "$dir\private-periodic-checkpoint.txt" -Raw
  if($p -notmatch 'PERIODIC_CHECKPOINT_PASS slot=0 frame=300 ' -or $p -notmatch 'PERIODIC_CHECKPOINT_PASS slot=1 frame=2100 '){throw "Slot $i did not use the production schedule"}
  $logs=@(Get-ChildItem -LiteralPath $dir -File -Filter 'private-resync-*.txt')
  if($logs.Count -ne 1){throw "Expected one timestamped re-sync log for slot $i"}
  if($logs[0].Name -notmatch '^private-resync-\d{4}-\d{2}-\d{2}_\d{2}-\d{2}-\d{2}-\d{3}Z-frame\d+-slot\d+-pid\d+\.txt$'){throw "Invalid re-sync log name: $($logs[0].Name)"}
  $r=Get-Content -LiteralPath $logs[0].FullName -Raw
  if($r -notmatch 'RE_SYNC_STARTED_UTC=\d{4}-\d{2}-\d{2}T'){throw 'Missing UTC re-sync timestamp'}
  if($DonorSnapshot){
   if($r -notmatch 'PRIVATE_LAN_AUTHORITY donor=0 votes=3 total=4 outlier=1 ' -or $r -notmatch 'PRIVATE_LAN_RECOVERY_PASS' -or $r -notmatch 'LIVE_(?:HOST|CLIENT)_RESUME frame=(\d+) '){throw "Slot $i did not use authenticated majority-donor recovery"}
  }else{
   if($r -notmatch 'Agreed checkpoint frame 2100; replaying \d+ simulation frames\. No player is identified as at fault\.'){throw "Slot $i missing shared tie recovery explanation"}
   if($r -notmatch 'PRIVATE_LAN_RECOVERY_PASS' -or $r -notmatch 'PRIVATE_LAN_ROLLBACK_LOCAL_READY checkpoint=2100 target=(\d+) frames=\d+ commands=([1-9]\d*) '){throw "Slot $i did not use the newer authentic historical checkpoint with commands"}
  }
  if($null -eq $target){$target=[int]$Matches[1]}elseif([int]$Matches[1] -ne $target){throw "Slot $i restored different target"}
  if($i -eq 0){
   $barrier=if($DonorSnapshot){'PRIVATE_LAN_ALL_READY'}else{'PRIVATE_LAN_ROLLBACK_ALL_READY'}
   if($r -notmatch "$barrier peers=3 frame=$target"){throw 'Missing coordinator plus three authenticated remote peers'}
  }
  $view=Get-Content "$dir\gui-recovery-view.txt" -Tail 1
  if($view -notmatch '^LOCAL_VIEW frame=(\d+) player=(\d+) donor=(\d+) ghost=(\d+) camera=1 visible=([1-9]\d*) obscured=0 track_all=1 x=(-?\d+\.\d+) y=(-?\d+\.\d+)$'){throw "Local view was not restored correctly slot $i : $view"}
  $viewFrame=[int]$Matches[1];$player=[int]$Matches[2];$donor=[int]$Matches[3];$ghost=[int]$Matches[4]
  $viewPositions+= "$($Matches[6]),$($Matches[7])"
  if($player -ne $ghost){throw "Slot $i retained another player's fog perspective"}
  if($DonorSnapshot -and $i -gt 0 -and ($player -eq $donor -or $viewFrame -ne $target)){throw "Slot $i did not prove cross-player donor restore"}
  $trace=Get-Content "$dir\startup-trace.txt" -Raw
  if((($DonorSnapshot -and $i -eq 1) -or (!$DonorSnapshot -and $i -lt 2)) -ne ($trace -match 'NATIVE_FAULT_INJECTED frame=2200 ')){throw "Incorrect fault injection slot $i"}
  if($i -eq 1 -and $trace -notmatch 'PRIVATE_JOURNAL_MOVE_SENT frame=2130 '){throw 'Real player command not sent'}
  $rows=@(Get-Content "$dir\gui-recovery-frames.txt")
  if($rows.Count -ne 302){throw "Invalid observer frame count slot $i"}
  for($j=0;$j -lt 301;$j++){if($rows[$j] -notmatch "^frame=$($target+$j) crc=[0-9A-F]{8} rng=[0-9A-F]{8} counter=\d+$"){throw "Noncontiguous observer data slot $i row $j"}}
  $hash=(Get-FileHash "$dir\gui-recovery-frames.txt").Hash
  if($null -eq $baseline){$baseline=$hash}elseif($hash -ne $baseline){throw "Post-recovery drift slot $i"}
 }
 if(@($viewPositions | Select-Object -Unique).Count -lt 2){throw 'Fixture must exercise distinct pre-recovery camera positions'}
 $mode=if($DonorSnapshot){'SNAPSHOT'}else{'ROLLBACK'}
 Write-Host "GUI_LIVE_$($mode)_PASS players=4 target=$target matching_frames=301 distinct_local_views=$(@($viewPositions | Select-Object -Unique).Count) digest=$baseline"
}finally{
 foreach($proc in $procs){
  try{if(!$proc.HasExited){Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue};$null=$proc.WaitForExit(15000)}
  finally{$proc.Dispose()}
 }
 foreach($v in $names){[Environment]::SetEnvironmentVariable($v,$saved[$v],'Process')}
}

