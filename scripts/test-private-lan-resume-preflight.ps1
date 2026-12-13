[CmdletBinding()]
param(
 [Parameter(Mandatory=$true)][string]$Binary,
 [Parameter(Mandatory=$true)][string]$Runtime,
 [ValidateSet('Export','ExportCrash','RejoinProof','LiveRebase','Verify','MissingGuest','TamperedGuest','MetadataConflict','WrongRoster','WrongSetup','Resume','DelayedResume','FailedLoad','MixedMode','WrongIdentity','MissingReceipt','WrongProof','Transfer','TransferWrongIdentity','TransferWrongProof','TransferCorrupt','Picker')][string]$Mode='Export',
 [string]$Checkpoint,
 [ValidateRange(2,8)][int]$Players=3,
 [ValidateRange(60,300)][int]$TimeoutSeconds=120,
 [ValidateRange(1,18000)][int]$ExportFrame=90,
 [ValidateRange(0,6)][int]$AIPlayers=0,
 [ValidateRange(0,600)][int]$RejoinDelaySeconds=0,
 [ValidateRange(1,4)][int]$RejoinRounds=1,
 [switch]$AlternateRejoinSlot,
 [ValidateRange(0,18000)][int]$RecoveryFrame=0,
 [switch]$ExerciseSalvageArtillery,
 [switch]$ExerciseSalvageCrew,
 [switch]$ExerciseSalvageCrate,
 [switch]$NativePicker,
 [switch]$ExerciseMove, [switch]$ExerciseRejoinRelease, [switch]$ExerciseRejoinMove, [switch]$ExerciseAutoRejoin, [switch]$ExerciseRejoinMenu, [switch]$ExerciseReconnectReleaseGate, [switch]$ExerciseSalvage, [switch]$ExerciseSalvageOpening, [switch]$ExerciseSalvageMap, [switch]$ExerciseSalvageUSA05
)
$ErrorActionPreference='Stop'
if($ExerciseSalvageArtillery -and !$RecoveryFrame){throw "Artillery fixture requires RecoveryFrame"}
if($RecoveryFrame -and (!$ExerciseSalvageUSA05 -or $Mode -ne 'Export')){throw 'RecoveryFrame requires USA05 Export fixture'}
if($ExerciseSalvageMap){$ExerciseSalvageOpening=$true}
if($ExerciseSalvageUSA05 -and ($Mode -notin 'Export','LiveRebase' -or $Players -gt 3 -or $AIPlayers -ne 1 -or $ExportFrame -lt 600)){throw 'USA05 fixture requires Export or LiveRebase, 2-3 humans, 1 AI, ExportFrame >=600'}
if($ExerciseSalvageOpening -and $ExportFrame -lt 1100){throw 'Timed Salvage opening fixture requires ExportFrame >=1100'}
if(($ExerciseSalvage -or $ExerciseSalvageOpening) -and ($Mode -ne 'Export' -or $Players -ne 3 -or $AIPlayers -lt 1 -or $ExportFrame -lt 400)){throw 'Salvage fixture requires Export, 3 humans, at least 1 AI, ExportFrame >=400'}
if($ExerciseReconnectReleaseGate -and !$ExerciseRejoinMenu){throw 'Release gate requires the menu fixture'}
if($ExerciseReconnectReleaseGate -and $ExerciseRejoinMove){throw 'Release gate runs replacement with real profile variable; use existing movement fixture for synthetic movement proof'}
if($ExerciseRejoinMenu -and !$ExerciseAutoRejoin){throw 'Menu requires automatic release verification'}
if($ExerciseAutoRejoin -and !$ExerciseRejoinRelease){throw 'Automatic rejoin requires release verification'};if($ExerciseRejoinMove -and !$ExerciseRejoinRelease){throw 'Movement requires release fixture'};if($ExerciseRejoinRelease -and $Mode -ne 'RejoinProof'){throw 'Release fixture requires RejoinProof'}
if($Players+$AIPlayers -gt 8){throw 'Maximum eight total armies'}
if($RejoinDelaySeconds -and !$ExerciseAutoRejoin){throw 'Late reconnect delay requires automatic mode'}
if($RejoinRounds -gt 1 -and !$ExerciseAutoRejoin){throw 'Repeated rejoin requires automatic mode'}
if($AlternateRejoinSlot -and ($Players -lt 3 -or $RejoinRounds -lt 2)){throw 'Alternating crashed slots requires three players and multiple rounds'}
if($NativePicker -and $Mode -ne 'Picker'){throw 'NativePicker is only valid for Picker'}
$Binary=(Resolve-Path -LiteralPath $Binary).Path
$Runtime=(Resolve-Path -LiteralPath $Runtime).Path
if($Runtime -notlike '*\build\*' -or $Binary -notlike '*\build\*'){throw 'Only isolated build/runtime paths are allowed'}
if($Mode -notin 'Export','ExportCrash','RejoinProof','LiveRebase'){
 $Checkpoint=(Resolve-Path -LiteralPath $Checkpoint).Path
 if(!(Test-Path -LiteralPath ($Checkpoint+'.txt'))){throw 'Checkpoint metadata missing'}
}
$root=Split-Path $PSScriptRoot -Parent
$run=Join-Path $root ('build\resume-lobby-tests\'+(Get-Date -Format 'yyyyMMdd-HHmmss')+"-$Mode-"+[guid]::NewGuid().ToString('N').Substring(0,8))
New-Item -ItemType Directory $run -Force|Out-Null
$exe=Join-Path $Runtime ('generalszh-resume-lobby-'+[guid]::NewGuid().ToString('N').Substring(0,8)+'.exe')
Copy-Item -LiteralPath $Binary $exe
if((Get-FileHash $Binary).Hash -ne (Get-FileHash $exe).Hash){throw 'Fixture executable mismatch'}
$vars=@('GENERALS_SALVAGE_CREW_TEST','GENERALS_SALVAGE_ARTILLERY_TEST','GENERALS_SALVAGE_CRATE_QA','GENERALS_SALVAGE_USA05_LAN_TEST','GENERALS_SALVAGE_LAN_PREVIEW','GENERALS_SALVAGE_MAP_TEST','GENERALS_SALVAGE_TEST','GENERALS_SALVAGE_OPENING_TEST','GENERALS_RESYNC_TEST_AUTO_LOBBY_KEY','GENERALS_RESYNC_TEST_AUTO_LOBBY_OPTOUT_SLOT','GENERALS_RESYNC_TEST_COMPAT_LOBBY','GENERALS_RESYNC_TEST_GUI_PLAY','GENERALS_RESYNC_TEST_GRAPHICAL','GENERALS_RESYNC_TEST_PLAYERS','GENERALS_RESYNC_PRIVATE_TOKEN','GENERALS_RESYNC_TEST_USERDATA','GENERALS_RESYNC_TEST_SLOT','GENERALS_RESYNC_TEST_PEER_ROLE','GENERALS_RESYNC_TEST_AUTO','GENERALS_RESYNC_TEST_LAN','GENERALS_RESYNC_TEST_PERIODIC','GENERALS_RESYNC_TEST_FRAME','GENERALS_RESYNC_TEST_GUI_LOBBY','GENERALS_RESYNC_PRIVATE_FAULT_FRAME','GENERALS_RESYNC_TEST_JOURNAL','GENERALS_RESYNC_TEST_RESUME_MOVE_EXECUTION_FRAME','GENERALS_RESYNC_TEST_CHECKPOINT_CAPTURE_FRAME','GENERALS_RESYNC_TEST_EXPORT_FRAME','GENERALS_RESYNC_TEST_AUTOSAVE_TRACE_FRAME','GENERALS_RESYNC_TEST_LOBBY_AI_PLAYERS','GENERALS_RESYNC_TEST_NATIVE_PICKER','GENERALS_RESYNC_TEST_REJOIN_HOST','GENERALS_RESYNC_TEST_REJOIN_MATCH','GENERALS_RESYNC_TEST_REJOIN_MENU_CLICK','GENERALS_RESYNC_PRIVATE_RECONNECT','GENERALS_RESYNC_PRIVATE_USERDATA','GENERALS_RESYNC_TEST_REJOIN_WRONG_PROOF','GENERALS_RESYNC_TEST_REJOIN_STALE_GENERATION','GENERALS_RESYNC_TEST_REJOIN_LOAD','GENERALS_RESYNC_TEST_REJOIN_CONTROL','GENERALS_RESYNC_TEST_REJOIN_EPOCH_KEY','GENERALS_RESYNC_TEST_REJOIN_MOVE','GENERALS_RESYNC_TEST_REJOIN_AUTO','GENERALS_RESYNC_TEST_LIVE_REBASE_FRAME','GENERALS_RESYNC_TEST_LOBBY_RESUME_FILE','GENERALS_RESYNC_TEST_RESUME_FILE','GENERALS_RESYNC_TEST_LOBBY_RESUME_START','GENERALS_RESYNC_TEST_PICK_CHECKPOINT','GENERALS_RESYNC_TEST_TRANSFER_CHECKPOINT','GENERALS_RESYNC_TEST_TRANSFER_CORRUPT','GENERALS_RESYNC_TEST_RESUME_DELAY_MS','GENERALS_RESYNC_TEST_RESUME_FAIL_LOAD','GENERALS_RESYNC_PRIVATE_PORT')
$saved=@{};foreach($v in $vars){$saved[$v]=[Environment]::GetEnvironmentVariable($v,'Process')}
$procs=@()
try {
 foreach($v in $vars){[Environment]::SetEnvironmentVariable($v,$null,'Process')}
 $env:GENERALS_SALVAGE_CREW_TEST=if($ExerciseSalvageCrew){'1'}else{$null}
 $env:GENERALS_SALVAGE_ARTILLERY_TEST=if($ExerciseSalvageArtillery){[string]($RecoveryFrame-2)}else{$null}
 $env:GENERALS_SALVAGE_CRATE_QA=if($ExerciseSalvageCrate){'1'}else{$null}
 $env:GENERALS_SALVAGE_USA05_LAN_TEST=if($ExerciseSalvageUSA05){'1'}else{$null}
 $env:GENERALS_SALVAGE_LAN_PREVIEW=if($ExerciseSalvageUSA05){'1'}else{$null}
 $env:GENERALS_SALVAGE_MAP_TEST=if($ExerciseSalvageMap){'1'}else{$null}
 $env:GENERALS_SALVAGE_TEST=if($ExerciseSalvage -or $ExerciseSalvageOpening){'1'}else{$null}
 $env:GENERALS_SALVAGE_OPENING_TEST=if($ExerciseSalvageOpening){'1'}else{$null}
 $env:GENERALS_RESYNC_TEST_COMPAT_LOBBY='1'
 $env:GENERALS_RESYNC_TEST_GUI_PLAY='1'
 $env:GENERALS_RESYNC_TEST_GRAPHICAL='1'
 $env:GENERALS_RESYNC_TEST_AUTO_LOBBY_KEY='1'
 $env:GENERALS_RESYNC_TEST_PLAYERS="$Players"
 $env:GENERALS_RESYNC_TEST_LOBBY_AI_PLAYERS="$AIPlayers"
 $env:GENERALS_RESYNC_TEST_REJOIN_HOST=if($Mode -eq 'RejoinProof'){'1'}else{$null}
 if($ExerciseRejoinRelease){
  if($ExerciseReconnectReleaseGate){$env:GENERALS_RESYNC_PRIVATE_RECONNECT='1'}
  elseif($ExerciseAutoRejoin){$env:GENERALS_RESYNC_TEST_REJOIN_AUTO='1'}
  else{
   $env:GENERALS_RESYNC_TEST_REJOIN_CONTROL="$run\release-control.txt"
   $env:GENERALS_RESYNC_TEST_REJOIN_EPOCH_KEY=[guid]::NewGuid().ToString('N')
  }
  $env:GENERALS_RESYNC_TEST_REJOIN_MOVE=if($ExerciseRejoinMove){'1'}else{$null}
 }
 if($Mode -in 'ExportCrash','LiveRebase' -and $ExportFrame -eq 90){$ExportFrame=300}
 if($Mode -notin 'Export','ExportCrash','RejoinProof','LiveRebase'){
  $metaText=Get-Content ($Checkpoint+'.txt') -Raw
  if($metaText -notmatch '(?m)^frame=(\d+)'){throw 'Checkpoint frame missing'}
  $ExportFrame=[int]$Matches[1]
 }
 $env:GENERALS_RESYNC_TEST_EXPORT_FRAME=if(!$RecoveryFrame -and $Mode -in 'Export','RejoinProof','LiveRebase'){"$ExportFrame"}else{$null}
 $env:GENERALS_RESYNC_TEST_LIVE_REBASE_FRAME=if($Mode -eq 'LiveRebase'){"$ExportFrame"}else{$null}
 $env:GENERALS_RESYNC_TEST_AUTOSAVE_TRACE_FRAME=if($Mode -eq 'ExportCrash'){"$ExportFrame"}else{$null}
 $env:GENERALS_RESYNC_PRIVATE_PORT=[string](Get-Random -Minimum 20000 -Maximum 50000)
 if($ExerciseMove){$env:GENERALS_RESYNC_TEST_JOURNAL="1";$env:GENERALS_RESYNC_TEST_CHECKPOINT_CAPTURE_FRAME="$ExportFrame";$env:GENERALS_RESYNC_TEST_RESUME_MOVE_EXECUTION_FRAME="$($ExportFrame+70)"}
 $transfer=$Mode -in 'Transfer','TransferWrongIdentity','TransferWrongProof','TransferCorrupt','Picker'
 $restore=$transfer -or $Mode -in 'Resume','DelayedResume','FailedLoad','MixedMode'
 $env:GENERALS_RESYNC_TEST_TRANSFER_CHECKPOINT=if($transfer){'1'}else{$null}
 $env:GENERALS_RESYNC_TEST_TRANSFER_CORRUPT=if($Mode -eq 'TransferCorrupt'){'1'}else{$null}
 Write-Host "RESUME_LOBBY_RUN mode=$Mode peers=$Players logs=$run"
 for($i=0;$i -lt $Players;$i++){
  $dir=Join-Path $run "slot$i"
  New-Item -ItemType Directory $dir|Out-Null
  if($ExerciseSalvageMap){
   $source=Join-Path $Runtime 'Maps\operation_salvage'
   if(!(Test-Path "$source\operation_salvage.map")){throw 'Generated Salvage map missing'}
   $dest=Join-Path $dir 'Maps\operation_salvage'
   New-Item -ItemType Directory $dest -Force|Out-Null
   Copy-Item "$source\*" $dest -Force
  }


  if($Mode -notin 'Export','ExportCrash','RejoinProof','LiveRebase'){
   $sourceRun=Split-Path (Split-Path (Split-Path $Checkpoint -Parent) -Parent) -Parent
   $sourceIdentity=Join-Path $sourceRun "slot$i\PrivateResume"
   Copy-Item -LiteralPath $sourceIdentity -Destination (Join-Path $dir 'PrivateResume') -Recurse
   if($i -eq $Players-1 -and $Mode -in 'WrongIdentity','WrongProof','TransferWrongIdentity','TransferWrongProof'){
    $other=Join-Path $sourceRun 'slot1\PrivateResume'
    if($Players -lt 3){throw 'WrongIdentity/WrongProof requires 3 players'}
    Copy-Item -LiteralPath (Join-Path $other 'identity.dpapi') -Destination (Join-Path $dir 'PrivateResume\identity.dpapi') -Force
    if($Mode -in 'WrongProof','TransferWrongProof'){
     # Copy slot 1 fingerprint into slot 2's receipt so local validation passes;
     # the host's original roster must still reject this substituted proof.
     $receipt=Get-ChildItem (Join-Path $dir 'PrivateResume') -Filter 'match-*.bin'|Select-Object -First 1
     $old=Get-ChildItem $other -Filter 'match-*.bin'|Select-Object -First 1
     $b=[IO.File]::ReadAllBytes($receipt.FullName);$a=[IO.File]::ReadAllBytes($old.FullName)
     [Array]::Copy($a,156+32,$b,156+32*$i,32);[IO.File]::WriteAllBytes($receipt.FullName,$b)
    }
   }
   if($i -eq $Players-1 -and $Mode -eq 'MissingReceipt'){
    Get-ChildItem (Join-Path $dir 'PrivateResume') -Filter 'match-*.bin'|Remove-Item -Force
   }
  }
  'IdealStaticGameLOD = High','StaticGameLOD = High'|Set-Content (Join-Path $dir 'Options.ini') -Encoding ascii
  if($Mode -eq 'WrongSetup' -and $i -eq 0){
   # Cover the normal and numbered instance preferences used by the retail lobby.
   'StartingCash = 50000'|Set-Content (Join-Path $dir 'Network.ini') -Encoding ascii
   foreach($instance in 2..16){'StartingCash = 50000'|Set-Content (Join-Path $dir ('Network_Instance{0:00}.ini' -f $instance)) -Encoding ascii}
  }
  $env:GENERALS_RESYNC_TEST_USERDATA=$dir
  $env:GENERALS_RESYNC_TEST_SLOT="$i"
  $env:GENERALS_RESYNC_PRIVATE_FAULT_FRAME=if($RecoveryFrame -and $i -eq 1){[string]$RecoveryFrame}else{$null}
  $env:GENERALS_RESYNC_TEST_PEER_ROLE=if($i -eq 0){'host'}else{'client'}
  $env:GENERALS_RESYNC_TEST_LOBBY_RESUME_FILE=$null
  $env:GENERALS_RESYNC_TEST_PICK_CHECKPOINT=$null
  $env:GENERALS_RESYNC_TEST_NATIVE_PICKER=$null
  $env:GENERALS_RESYNC_TEST_LOBBY_RESUME_START=if($restore -and $Mode -ne 'Picker' -and !($Mode -eq 'MixedMode' -and $i -eq $Players-1)){'1'}else{$null}
  $env:GENERALS_RESYNC_TEST_RESUME_DELAY_MS=if($Mode -in 'DelayedResume','FailedLoad' -and $i -eq $Players-1){'5000'}else{$null}
  $env:GENERALS_RESYNC_TEST_RESUME_FAIL_LOAD=if($Mode -eq 'FailedLoad' -and $i -eq $Players-1){'1'}else{$null}
  if($Mode -notin 'Export','ExportCrash','RejoinProof','LiveRebase' -and (!$transfer -or $i -eq 0) -and !($Mode -eq 'MissingGuest' -and $i -eq $Players-1)){
   $local=Join-Path $dir "selected-$i.sav"
   Copy-Item -LiteralPath $Checkpoint $local
   Copy-Item -LiteralPath ($Checkpoint+'.txt') ($local+'.txt')
   if($i -eq $Players-1){
    if($Mode -eq 'TamperedGuest'){
     $f=[IO.File]::Open($local,[IO.FileMode]::Open,[IO.FileAccess]::ReadWrite)
     try{$b=$f.ReadByte();$f.Position=0;$f.WriteByte([byte]($b -bxor 1))}finally{$f.Dispose()}
  }elseif($Mode -eq 'MetadataConflict'){
     $meta=[IO.File]::ReadAllText($local+'.txt')
     $meta=[regex]::Replace($meta,'(?m)^crc=[0-9A-Fa-f]{8}','crc=00000001')
     [IO.File]::WriteAllText($local+'.txt',$meta,(New-Object Text.UTF8Encoding($false)))
    }
   }
   if($Mode -eq 'Picker'){
    if($NativePicker){$env:GENERALS_RESYNC_TEST_NATIVE_PICKER='1'}else{$env:GENERALS_RESYNC_TEST_PICK_CHECKPOINT=$local}
   }else{$env:GENERALS_RESYNC_TEST_LOBBY_RESUME_FILE=$local}
  }
  $procs+=Start-Process $exe -WorkingDirectory $Runtime -ArgumentList '-win -nologo -noshellmap -useCwd' -PassThru -RedirectStandardOutput (Join-Path $dir 'stdout.txt') -RedirectStandardError (Join-Path $dir 'stderr.txt')
  $t=[Diagnostics.Stopwatch]::StartNew()
  if($NativePicker -and $i -eq 0){
   Add-Type -AssemblyName UIAutomationClient,UIAutomationTypes
   if(!('ResumePickerNativeWindows' -as [type])){
    Add-Type -TypeDefinition @"
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
public static class ResumePickerNativeWindows {
  private delegate bool Callback(IntPtr window, IntPtr lparam);
  [DllImport("user32.dll")] private static extern bool EnumWindows(Callback cb,IntPtr lparam);
  [DllImport("user32.dll")] private static extern bool EnumChildWindows(IntPtr parent,Callback cb,IntPtr lparam);
  [DllImport("user32.dll")] private static extern uint GetWindowThreadProcessId(IntPtr window,out uint pid);
  [DllImport("user32.dll",CharSet=CharSet.Unicode)] private static extern int GetWindowText(IntPtr window,StringBuilder text,int length);
  [DllImport("user32.dll",CharSet=CharSet.Unicode)] private static extern int GetClassName(IntPtr window,StringBuilder text,int length);
  [DllImport("user32.dll")] private static extern IntPtr GetDlgItem(IntPtr dialog,int id);
  [DllImport("user32.dll",CharSet=CharSet.Unicode)] private static extern IntPtr SendMessageTimeout(IntPtr h,uint msg,IntPtr w,string text,uint flags,uint timeout,out IntPtr result);
  [DllImport("user32.dll")] private static extern bool PostMessage(IntPtr h,uint msg,IntPtr w,IntPtr l);
  public static bool SelectFile(IntPtr dialog,string path,out string description){
    IntPtr combo=GetDlgItem(dialog,1148),edit=IntPtr.Zero;
    var seen=new List<string>();
    Callback scan=(w,l)=>{var cls=new StringBuilder(128);GetClassName(w,cls,cls.Capacity);seen.Add(cls.ToString());
      if(cls.ToString()=="Edit" && edit==IntPtr.Zero)edit=w;return true;};
    if(combo!=IntPtr.Zero)EnumChildWindows(combo,scan,IntPtr.Zero);
    if(edit==IntPtr.Zero)EnumChildWindows(dialog,scan,IntPtr.Zero);
    if(edit==IntPtr.Zero){description="No Edit control: "+String.Join(", ",seen.ToArray());return false;}
    IntPtr result;var sent=SendMessageTimeout(edit,0x000C,IntPtr.Zero,path,2,5000,out result);
    if(sent==IntPtr.Zero || result==IntPtr.Zero){description="WM_SETTEXT failed";return false;}
    IntPtr open=GetDlgItem(dialog,1);
    if(open==IntPtr.Zero || !PostMessage(open,0x00F5,IntPtr.Zero,IntPtr.Zero)){description="Open button click failed";return false;}
    description="File name set and Open clicked";return true;
  }
  public static IntPtr Find(int targetPid, out string description) {
    IntPtr found=IntPtr.Zero; var seen=new List<string>();
    Callback scan=(w,l)=>{uint pid;GetWindowThreadProcessId(w,out pid);if(pid!=(uint)targetPid)return true;
      var title=new StringBuilder(256);var cls=new StringBuilder(128);
      GetWindowText(w,title,title.Capacity);GetClassName(w,cls,cls.Capacity);
      if(title.Length>0)seen.Add(cls.ToString()+":"+title.ToString());
      if(title.ToString()=="Select private match checkpoint" && cls.ToString()=="#32770")found=w;
      return true;};
    EnumWindows((w,l)=>{scan(w,l);uint pid;GetWindowThreadProcessId(w,out pid);if(pid==(uint)targetPid)EnumChildWindows(w,scan,IntPtr.Zero);return true;},IntPtr.Zero);
    description=String.Join("; ",seen.ToArray());return found;
  }
}
"@
   }
   do{
    $seen=''
    $handle=[ResumePickerNativeWindows]::Find($procs[0].Id,[ref]$seen)
    if($t.Elapsed.TotalSeconds -gt 60 -or $procs[0].HasExited){throw "Native file dialog not found. Fixture windows: $seen"}
    Start-Sleep -Milliseconds 250
   }until($handle -ne [IntPtr]::Zero)
   $details=''
   if(![ResumePickerNativeWindows]::SelectFile($handle,$local,[ref]$details)){throw "Native picker interaction failed: $details"}
   Write-Host "NATIVE_FILENAME_SET $details"
   Write-Host "NATIVE_PICKER_INVOKED pid=$($procs[0].Id)"
   $t.Restart()
  }
  while(!(Test-Path (Join-Path $dir 'compat-lobby-ready.txt'))){
   if($procs[$i].HasExited -or $t.Elapsed.TotalSeconds -gt 60){throw "Slot $i failed to join: $run"}
   Start-Sleep -Milliseconds 200
  }
  Write-Host "LOBBY_JOIN slot=$i"
 }
 $result=Join-Path $run 'slot0\compat-lobby-result.txt'
 $t=[Diagnostics.Stopwatch]::StartNew()
 while(!(Test-Path $result)){
  if($t.Elapsed.TotalSeconds -gt $TimeoutSeconds){throw "No preflight result: $run"}
  Start-Sleep -Milliseconds 200
 }
 $actual=(Get-Content $result -Raw).Trim()
 $expected=if($Mode -in 'Export','ExportCrash','RejoinProof','LiveRebase','Verify','Resume','DelayedResume','FailedLoad','Transfer','Picker'){'COMPAT_PASS'}else{'COMPAT_BLOCKED'}
 if($actual -ne $expected){throw "Expected $expected got $($actual): $run"}
 if($RecoveryFrame){
  $t.Restart()
  do {
   $ready=0
   for($i=0;$i -lt $Players;$i++){
    $log=Get-ChildItem "$run\slot$i" -Filter 'private-resync-*.txt' -File | Select-Object -Last 1
    if($log -and (Get-Content $log.FullName -Raw) -match 'PRIVATE_LAN_RECOVERY_FAILED'){throw "USA05 recovery failure slot=$i : $run"}
    $trace="$run\slot$i\gui-recovery-frames.txt"
    if((Test-Path $trace) -and (Get-Content $trace -Tail 1) -eq 'GUI_RECOVERY_301_FRAMES_COMPLETE'){$ready++}
   }
   if($t.Elapsed.TotalSeconds -gt $TimeoutSeconds){throw "USA05 recovery timed out: $run"}
   Start-Sleep -Milliseconds 300
  }until($ready -eq $Players)
  $hash=(Get-FileHash "$run\slot0\gui-recovery-frames.txt").Hash
  foreach($i in 0..($Players-1)){
   $log=Get-ChildItem "$run\slot$i" -Filter 'private-resync-*.txt' -File | Select-Object -Last 1
   if((Get-Content $log.FullName -Raw) -notmatch 'PRIVATE_LAN_RECOVERY_PASS'){throw "Recovery was not verified slot=$i"}
   if((Get-FileHash "$run\slot$i\gui-recovery-frames.txt").Hash -ne $hash){throw "Post-recovery mismatch slot=$i"}
  }
  if($ExerciseSalvageArtillery){
   $shots=@(0..($Players-1)|ForEach-Object {
    (Select-String -Path "$run\slot$_\startup-trace.txt" -Pattern 'SALVAGE_ARTILLERY_TEST_FIRED'|Select-Object -Last 1).Line
   })
   if($shots.Count -ne $Players -or @($shots|Sort-Object -Unique).Count -ne 1 -or !$shots[0]){throw 'Artillery launch was not identical'}
   Write-Host $shots[0]
  }
  if($ExerciseSalvageCrew){
   $t.Restart()
   do {
    $ready=0
    foreach($i in 0..($Players-1)){
     $trace="$run\slot$i\startup-trace.txt"
     if(Test-Path $trace){
      $data=Get-Content $trace -Raw
      if($data -match 'SALVAGE_CREW_FAIL|SALVAGE_GARRISON_FAIL|SALVAGE_TEAM_DOWNED_FAIL|SALVAGE_LOTUS_TRANQ_FAIL|SALVAGE_RADAR_FAIL|SALVAGE_INTERRUPT_FAIL'){throw "Crew regression failed: $trace"}
      if($data -match 'SALVAGE_TEAM_DOWNED_PASS'){$ready++}
     }
    }
    if($t.Elapsed.TotalSeconds -gt 75){throw "Crew regression did not complete: $run"}
    Start-Sleep -Milliseconds 300
   }until($ready -eq $Players)
   foreach($i in 0..($Players-1)){
    $data=Get-Content "$run\slot$i\startup-trace.txt" -Raw
    foreach($marker in 'SALVAGE_SHARED_BARRACKS_QUEUE_PASS','SALVAGE_SHARED_BARRACKS_CANCEL_PASS','SALVAGE_CREW_BOARD_PASS','SALVAGE_CREW_RESTORE_PASS','SALVAGE_CREW_EXIT_PASS','SALVAGE_CREW_REBOARD_PASS','SALVAGE_CREW_DRIVE_PASS','SALVAGE_CREW_EVACUATE_PASS','SALVAGE_GARRISON_PASS','SALVAGE_LOTUS_TRANQ_HIT_PASS','SALVAGE_LOTUS_RECRUIT_PROGRESS_PASS','SALVAGE_LOTUS_RECRUIT_PASS','SALVAGE_LOTUS_TRANQ_SECOND_PASS','SALVAGE_LOTUS_TRANQ_PASS','SALVAGE_TEAM_DOWNED_PASS'){
     if($data -notmatch $marker){throw "Missing $marker slot=$i"}
    }
    foreach($marker in 'SALVAGE_RADAR_START_PASS','SALVAGE_RADAR_CAPTURE_PASS','SALVAGE_RADAR_RESTORE_PASS','SALVAGE_RADAR_LOST_PASS','SALVAGE_RADAR_RECAPTURE_PASS','SALVAGE_RADAR_DESTROYED_PASS'){
     if($data -notmatch $marker){throw "Missing $marker slot=$i"}
    }
    foreach($marker in 'SALVAGE_INTERRUPT_CAPTURE_PASS','SALVAGE_INTERRUPT_REVIVE_PASS'){
     if($data -notmatch $marker){throw "Missing $marker slot=$i"}
    }
    if($Players -eq 3){
     if($data -notmatch 'SALVAGE_INTERRUPT_LOTUS_PASS'){throw "Missing Lotus interrupt slot=$i"}
     foreach($marker in 'SALVAGE_BURTON_GARRISON_RANGE_PASS','SALVAGE_BURTON_EXIT_RANGE_PASS'){if($data -notmatch $marker){throw "Missing $marker slot=$i"}}
    }
    if($data -notmatch 'SALVAGE_OIL_CAPTURE before=(\d+) after=(\d+)' -or [int]$Matches[2] -le [int]$Matches[1]){throw "Oil capture did not deposit money slot=$i"}
    Select-String -Path "$run\slot$i\startup-trace.txt" -Pattern 'SALVAGE_CREW_|SALVAGE_GARRISON_|SALVAGE_BURTON_|SALVAGE_OIL_CAPTURE|SALVAGE_TEAM_DOWNED|SALVAGE_LOTUS_|SALVAGE_RADAR_|SALVAGE_INTERRUPT_' | ForEach-Object {$_.Line}
   }
  }
  Write-Host "USA05_RECOVERY_PASS players=$Players matching_frames=301 digest=$hash"
  return
 }
 if($Mode -in 'Export','ExportCrash','RejoinProof','LiveRebase'){
  $t.Restart()
  do{
   $filter=if($Mode -eq 'ExportCrash'){"private-autosave-*-f$ExportFrame.sav.txt"}else{"private-match-checkpoint-*-f$ExportFrame.sav.txt"}
   $sidecar=Get-ChildItem "$run\slot0\Save" -Filter $filter -File -ErrorAction SilentlyContinue|Select-Object -First 1
   if($t.Elapsed.TotalSeconds -gt $TimeoutSeconds){throw "No bound checkpoint exported: $run"}
   Start-Sleep -Milliseconds 200
  }until($sidecar)
  $meta=Get-Content $sidecar.FullName -Raw
  if($meta -notmatch '(?m)^rules_sha256=[a-f0-9]{64}\r?$' -or $meta -notmatch '(?m)^setup_sha256=[a-f0-9]{64}\r?$'){throw 'Export lacked authenticated lobby binding'}
  $file=$sidecar.FullName.Substring(0,$sidecar.FullName.Length-4)
  if($meta -notmatch "(?im)^sha256=$((Get-FileHash $file).Hash)\r?$"){throw 'Export hash verification failed'}
   if($meta -notmatch '(?m)^seed=-?\d+\r?$'){throw 'Original startup seed missing'}
   if($meta -notmatch '(?m)^match_id=[a-f0-9]{32}\r?$' -or $meta -notmatch '(?m)^identity_roster_sha256=[a-f0-9]{64}\r?$'){throw 'Identity binding missing'}
   foreach($i in 0..($Players-1)){
    $ident=Join-Path $run "slot$i\PrivateResume"
    if(!(Test-Path "$ident\identity.dpapi") -or @(Get-ChildItem $ident -Filter 'match-*.bin').Count -ne 1){throw "Missing identity/receipt for slot $i"}
   }
   $t.Restart()
   do {
    $count=@(0..($Players-1)|Where-Object {
     $trace="$run\slot$_\private-export-continuation.txt"
     (Test-Path $trace) -and @(Get-Content $trace).Count -eq 301
    }).Count
    if($t.Elapsed.TotalSeconds -gt $TimeoutSeconds){throw "Source continuation samples incomplete: $run"}
    Start-Sleep -Milliseconds 200
   }until($count -eq $Players)
   $hash=(Get-FileHash "$run\slot0\private-export-continuation.txt").Hash
   foreach($i in 0..($Players-1)){if((Get-FileHash "$run\slot$i\private-export-continuation.txt").Hash -ne $hash){throw "Source peer $i diverged"}}
   Write-Host "BOUND_CHECKPOINT_EXPORT_PASS $file"
   if($ExerciseMove){
    $states=@(Get-Content "$run\slot0\private-export-continuation.txt"|ForEach-Object {($_ -split " ",2)[1]}|Sort-Object -Unique)
    if($states.Count -lt 2 -or !(Select-String -Path "$run\slot1\startup-trace.txt" -Pattern "PRIVATE_JOURNAL_MOVE_SENT" -Quiet)){throw "Movement fixture did not exercise changing simulation state"}
    Write-Host "SOURCE_MOVEMENT_STATES=$($states.Count)"
   }
   Write-Host "SOURCE_CONTINUATION_PASS peers=$Players matching_frames=301 hash=$hash"
   if($ExerciseSalvageUSA05){
    $burton=if($Players -eq 3){1}else{0}
    foreach($i in 0..($Players-1)){
     $trace=Get-Content "$run\slot$i\startup-trace.txt" -Raw
     if($trace -notmatch "SALVAGE_USA05 frame=300 burton=$burton lotus=1 kell=1 convoy=1 convoyMoving=\d escorts=2 snipers=6"){throw "Unexpected USA05 opening roster on peer $i : $run"}
     if($trace -notmatch "SALVAGE_USA05 frame=\d+ .*convoy=1 convoyMoving=1"){throw "No moving convoy on peer $i : $run"}
    }
    Write-Host "USA05_ROSTER_AND_CONVOY_PASS peers=$Players"
   }
   if($ExerciseSalvage -or $ExerciseSalvageOpening){
    foreach($i in 0..($Players-1)){
     $trace=Get-Content "$run\slot$i\startup-trace.txt" -Raw
     if($trace -match 'SALVAGE_\w+_FAIL'){throw "Salvage failure on peer $i : $run"}
     foreach($phase in 'ZERO','PASSIVE_BLOCK','FRIENDLY_BLOCK','KILL','SPEND','REFUND'){
      if($trace -notmatch ("SALVAGE_ECONOMY_"+$phase+"_PASS")){throw "Missing salvage economy phase $phase on peer $i : $run"}
     }
     if($ExerciseSalvageOpening){
      foreach($phase in 'HEROES','PERSONAL_HEROES','FOREIGN_SELECTION','NO_AUTO_CAPTURE','COUNTDOWN','CAPTURE','SHARED'){
       if($trace -notmatch ("SALVAGE_OPENING_"+$phase+"_PASS")){throw "Missing opening phase $phase on peer $i : $run"}
      }
     }else{
      foreach($phase in 'CLAIM','CONTEST','MOVE','OWNER_BLOCKED','RELEASE','RECLAIM'){
       if($trace -notmatch ("SALVAGE_"+$phase+"_PASS")){throw "Missing salvage phase $phase on peer $i : $run"}
      }
     }
    }
    Write-Host 'SALVAGE_ECONOMY_PASS peers=3 phases=6'
    if($ExerciseSalvageOpening){Write-Host 'SALVAGE_OPENING_PASS peers=3 phases=7'}
    else{Write-Host 'SALVAGE_CONTROL_PASS peers=3 phases=6'}
   }
   if($Mode -eq 'LiveRebase'){
    $ports=@();$ready=@();$release=@()
    for($i=0;$i -lt $Players;$i++){
     $trace=Get-Content "$run\slot$i\private-live-rebase.txt" -Raw
     if($trace -notmatch "LIVE_REBASE_PASS frame=$ExportFrame port=(\d+) prepared=1 ready=1 released=1 slot=$i"){throw "Peer $i failed rebase"}
     $ports+=[int]$Matches[1]
     if($trace -notmatch 'RESUME_LOCAL_READY slot=\d+ tick=(\d+)'){throw "Peer $i not ready"};$ready+=[uint64]$Matches[1]
     if($trace -notmatch 'RESUME_BARRIER_RELEASE slot=\d+ tick=(\d+)'){throw "Peer $i no release"};$release+=[uint64]$Matches[1]
    }
    if(@($ports|Sort-Object -Unique).Count -ne 1 -or ($release|Measure-Object -Minimum).Minimum -lt ($ready|Measure-Object -Maximum).Maximum){throw 'Rebase port or release barrier differs'}
    Write-Host "LIVE_NETWORK_EPOCH_PASS peers=$Players frame=$ExportFrame udp_port=$($ports[0]) matching_frames=301 all_ready_before_release=True"
   }
   if($Mode -eq 'RejoinProof'){
    if($Players -lt 3){throw 'Rejoin proof fixture requires at least three peers'}
    if($meta -notmatch '(?m)^match_id=([a-f0-9]{32})') {throw 'Match id missing'}
    $matchId=$Matches[1]
    foreach($slot in 0..($Players-1)){
     if(!(Test-Path "$run\slot$slot\PrivateResume\rejoin-$matchId.dpapi")){throw "Missing reconnect ticket on slot $slot"}
     if((Get-Content "$run\slot$slot\private-rejoin.txt" -Raw) -notmatch "REJOIN_TICKET_SAVED slot=$slot"){throw "Ticket not recorded for slot $slot"}
    }
    $hostLog="$run\slot0\private-rejoin.txt"
    if((Get-Content $hostLog -Raw) -notmatch 'REJOIN_PROBE_LISTENING'){throw 'Original host not listening'}
    if($ExerciseAutoRejoin){
     foreach($i in 1..($Players-1)){
      if((Get-Content $hostLog -Raw) -notmatch "REJOIN_WATCH_AUTHENTICATED slot=$i"){
       throw "Original watcher not authenticated slot $i"
      }
      if((Get-Content "$run\slot$i\private-rejoin.txt" -Raw) -notmatch "REJOIN_WATCH_READY slot=$i"){
       throw "Original watcher did not verify host slot $i"
      }
     }
     Write-Host "REJOIN_WATCHERS_PASS count=$($Players-1)"
    }
    if($RejoinDelaySeconds){
     $delayTimer=[Diagnostics.Stopwatch]::StartNew()
     while($delayTimer.Elapsed.TotalSeconds -lt $RejoinDelaySeconds){
      if(@($procs|Where-Object {$_.HasExited}).Count){throw "Peer exited before delayed crash: $run"}
      Start-Sleep -Seconds 1
     }
     Write-Host "REJOIN_LATE_MATCH_WAIT_PASS seconds=$RejoinDelaySeconds"
    }
    $live=@($procs[0..($Players-1)]);$hostPid=$live[0].Id;$previousFrame=$ExportFrame+300
    for($round=1;$round -le $RejoinRounds;$round++){
    $last=if($AlternateRejoinSlot -and ($round%2 -eq 0)){$Players-2}else{$Players-1}
    $guest=$live[$last];$oldPid=$guest.Id
    $suffix=if($round -eq 1){''}else{"-epoch$round"}
    $port=[int]$env:GENERALS_RESYNC_PRIVATE_PORT+1+4*($round-1)
    $priorGuest=Get-Content "$run\slot$last\private-rejoin.txt" -Raw
    $priorHost=Get-Content $hostLog -Raw
    $beforeSnapshots=@(Get-ChildItem "$run\slot$last\PrivateResume" -Filter 'rejoin-live-*.sav'|ForEach-Object FullName)
    if($ExerciseAutoRejoin){
     $watchTimer=[Diagnostics.Stopwatch]::StartNew()
     do {
      if(@($live|Where-Object {$_.HasExited}).Count -or $watchTimer.Elapsed.TotalSeconds -gt 30){throw "Epoch $round watchers not ready"}
      $watchLog=Get-Content $hostLog -Raw
      $watchCount=@(1..($Players-1)|Where-Object {
       $watchLog -match "REJOIN_WATCH_AUTH_EPOCH slot=$_ generation=$($round-1) port=$port"
      }).Count
      Start-Sleep -Milliseconds 200
     }until($watchCount -eq $Players-1)
     foreach($i in 1..($Players-1)){
      if((Get-Content "$run\slot$i\private-rejoin.txt" -Raw) -notmatch "REJOIN_WATCH_EPOCH slot=$i generation=$($round-1) port=$port"){throw "Guest did not verify new watcher channel $i"}
     }
     Write-Host "REJOIN_EPOCH_WATCHERS_PASS generation=$($round-1) port=$port count=$watchCount"
    }

    $env:GENERALS_RESYNC_TEST_REJOIN_HOST=$null
    $env:GENERALS_RESYNC_TEST_REJOIN_MATCH=$matchId
    $env:GENERALS_RESYNC_TEST_COMPAT_LOBBY=$null
    $env:GENERALS_RESYNC_TEST_GUI_PLAY=$null
    $env:GENERALS_RESYNC_TEST_EXPORT_FRAME=$null
    if($ExerciseAutoRejoin){
     # A valid copied credential must not be able to replace a live original.
     # Use a separate isolated profile, so no running profile is modified.
     $dupDir="$run\duplicate-slot$last-epoch$round";New-Item -ItemType Directory $dupDir|Out-Null
     Copy-Item "$run\slot$last\PrivateResume" "$dupDir\PrivateResume" -Recurse
     Copy-Item "$run\slot$last\Options.ini" "$dupDir\Options.ini"
     $env:GENERALS_RESYNC_TEST_USERDATA=$dupDir
     $env:GENERALS_RESYNC_TEST_SLOT="$last"
     $env:GENERALS_RESYNC_TEST_REJOIN_LOAD=$null
     $dup=Start-Process $exe -WorkingDirectory $Runtime -ArgumentList '-win -nologo -noshellmap -useCwd' -PassThru
     $procs+=$dup;$timer=[Diagnostics.Stopwatch]::StartNew()
     $dupResult="$dupDir\private-rejoin-probe.txt"
     while(!(Test-Path $dupResult)){
      if($dup.HasExited -or $guest.HasExited -or $procs[0].HasExited -or $timer.Elapsed.TotalSeconds -gt 40){throw 'Live duplicate did not report'}
      Start-Sleep -Milliseconds 200
     }
     if((Get-Content $dupResult -Raw).Trim() -ne "REJOIN_PROOF_REJECTED slot=$last" -or $guest.HasExited -or $procs[0].HasExited -or
        ((Get-Content $hostLog -Raw).Substring($priorHost.Length)) -notmatch "REJOIN_SLOT_STILL_ACTIVE slot=$last" -or
        ((Get-Content $hostLog -Raw).Substring($priorHost.Length)) -match 'REJOIN_SNAPSHOT_SENT'){throw 'Live duplicate not safely rejected'}
     Stop-Process -Id $dup.Id -Force;$dup.WaitForExit(15000)|Out-Null
     Write-Host "REJOIN_ACTIVE_SLOT_DUPLICATE_REJECTED slot=$last original_pid=$oldPid"
    }
    Stop-Process -Id $oldPid -Force;if(!$guest.WaitForExit(15000)){throw 'Original guest did not terminate'}
    Write-Host "ORIGINAL_GUEST_CRASHED slot=$last pid=$oldPid original_host_pid=$hostPid"
    $env:GENERALS_RESYNC_TEST_USERDATA="$run\slot$last"
    $env:GENERALS_RESYNC_TEST_SLOT="$last"
    $resultFile="$run\slot$last\private-rejoin-probe.txt"
    $oldLoad="$run\slot$last\private-rejoin-load.txt"
    if(Test-Path $oldLoad){Move-Item $oldLoad "$run\slot$last\private-rejoin-load-before-epoch$round.txt"}
    $attempts=if($ExerciseAutoRejoin -and $round -gt 1){@('stale','wrong','valid')}else{@('wrong','valid')}
    foreach($attempt in $attempts){
     $wrong=$attempt -ne 'valid'
     if(Test-Path $resultFile){Remove-Item -LiteralPath $resultFile}
     $env:GENERALS_RESYNC_TEST_REJOIN_WRONG_PROOF=if($attempt -eq 'wrong'){'1'}else{$null}
     $env:GENERALS_RESYNC_TEST_REJOIN_STALE_GENERATION=if($attempt -eq 'stale'){'1'}else{$null}
     $env:GENERALS_RESYNC_TEST_REJOIN_LOAD=if(!$wrong){'1'}else{$null}
     $menuAttempt=$ExerciseRejoinMenu -and !$wrong
     if($menuAttempt){
      $menuLog="$run\slot$last\private-rejoin-menu.txt"
      if(Test-Path $menuLog){Move-Item $menuLog "$run\slot$last\private-rejoin-menu-before-epoch$round.txt"}
      $savedBase=$env:GENERALS_RESYNC_PRIVATE_PORT
      $env:GENERALS_RESYNC_PRIVATE_PORT=$null
      $env:GENERALS_RESYNC_TEST_REJOIN_MATCH=$null
      $env:GENERALS_RESYNC_TEST_REJOIN_LOAD=$null
      $env:GENERALS_RESYNC_TEST_REJOIN_MENU_CLICK='1'
      if($ExerciseReconnectReleaseGate){
       $savedTestProfile=$env:GENERALS_RESYNC_TEST_USERDATA
       $env:GENERALS_RESYNC_PRIVATE_USERDATA=$savedTestProfile
       $env:GENERALS_RESYNC_TEST_USERDATA=$null
      }
     }
     $replacement=Start-Process $exe -WorkingDirectory $Runtime -ArgumentList '-win -nologo -noshellmap -useCwd' -PassThru
     if($menuAttempt){
      $env:GENERALS_RESYNC_TEST_REJOIN_MENU_CLICK=$null
      $env:GENERALS_RESYNC_TEST_REJOIN_MATCH=$matchId
      $env:GENERALS_RESYNC_PRIVATE_PORT=$savedBase
      if($ExerciseReconnectReleaseGate){
       $env:GENERALS_RESYNC_TEST_USERDATA=$savedTestProfile
       $env:GENERALS_RESYNC_PRIVATE_USERDATA=$null
      }
     }
     $procs+=$replacement
     $timer=[Diagnostics.Stopwatch]::StartNew()
     while(!(Test-Path $resultFile)){
      if($replacement.HasExited -or $procs[0].HasExited -or $timer.Elapsed.TotalSeconds -gt 40){throw "Proof test failed to report wrong=$wrong"}
      Start-Sleep -Milliseconds 200
     }
     $expectedProof=if($wrong){"REJOIN_PROOF_REJECTED slot=$last"}else{"REJOIN_SNAPSHOT_RECEIVED_NOT_JOINED slot=$last"}
     if((Get-Content $resultFile -Raw).Trim() -ne $expectedProof){throw "Proof result mismatch: $(Get-Content $resultFile -Raw)"}
     if($replacement.Id -eq $oldPid -or $procs[0].HasExited -or $procs[0].Id -ne $hostPid){throw 'Host or original guest process identity invalid'}
     Write-Host "$expectedProof restarted_pid=$($replacement.Id) original_host_pid=$hostPid attempt=$attempt"
     if($attempt -eq 'stale'){
      if(((Get-Content $hostLog -Raw).Substring($priorHost.Length)) -notmatch "REJOIN_STALE_GENERATION_REJECTED slot=$last"){throw 'Stale generation was not rejected by current listener'}
      Write-Host "REJOIN_STALE_GENERATION_PASS slot=$last old_generation=$($round-2) current_generation=$($round-1)"
     }
     if(!$wrong){
      $loadLog="$run\slot$last\private-rejoin-load.txt";$timer.Restart()
      while(!(Test-Path $loadLog)){
       if($replacement.HasExited -or $procs[0].HasExited -or $timer.Elapsed.TotalSeconds -gt 60){throw 'Restarted slot load result missing'}
       Start-Sleep -Milliseconds 200
      }
      $loaded=Get-Content $loadLog -Raw
      if($loaded -notmatch "REJOIN_LOAD_PASS verified=1 load=0 state=1 network=1 held=1 slot=$last frame=(\d+)"){throw "Detached load failed: $loaded"}
      Write-Host "DETACHED_REJOIN_LOAD_PASS $($loaded.Trim())"
      if($menuAttempt){
       $menuEvidence=Get-Content $menuLog -Raw
       if($menuEvidence -notmatch "REJOIN_MENU_TICKET_DISCOVERED slot=$last" -or
          $menuEvidence -notmatch 'REJOIN_MENU_UI phase=0' -or
          $menuEvidence -notmatch 'REJOIN_MENU_BUTTON_CLICKED' -or
          $menuEvidence -notmatch "REJOIN_MENU_BOOTSTRAP_QUEUED slot=$last"){throw "Menu discovery/callback evidence missing: $menuEvidence"}
       Write-Host "REJOIN_MENU_CALLBACK_PASS slot=$last match_env=False load_env=False port_env=False"
      }
      if($ExerciseRejoinRelease){
       if($loaded -notmatch 'frame=(\d+) crc=([A-F0-9]{8}) rng=([A-F0-9]{8}) counter=(\d+)'){throw 'Missing verified state'}
       $releaseFrame=[int]$Matches[1];$crc=$Matches[2];$rng=$Matches[3];$counter=[int]$Matches[4]
       $snap=@(Get-ChildItem "$run\slot$last\PrivateResume" -Filter 'rejoin-live-*.sav'|Where-Object {$_.FullName -notin $beforeSnapshots})
       if($snap.Count -ne 1){throw 'Missing signed snapshot'}
       $sha=(Get-FileHash $snap[0].FullName).Hash
       $mask=('{0:X}' -f ((1 -shl $Players)-1));$newPort=$port+1
       if(!$ExerciseAutoRejoin){
        "$releaseFrame $crc $rng $counter $mask $newPort $sha"|Set-Content "$run\release-control.tmp" -Encoding ascii
        Move-Item "$run\release-control.tmp" "$run\release-control.txt"
       }else{
        if($env:GENERALS_RESYNC_TEST_REJOIN_CONTROL -or $env:GENERALS_RESYNC_TEST_REJOIN_EPOCH_KEY -or (Test-Path "$run\release-control.txt")){throw 'Automatic mode must not inject a key or control signal'}
        Write-Host "AUTO_REJOIN_NO_FIXTURE_SIGNAL key_injected=False control_file=False"
       }
       $timer.Restart()
       do {
        if($replacement.HasExited -or @(0..($Players-1)|Where-Object {$_ -ne $last -and $live[$_].HasExited}).Count){throw 'A surviving peer or replacement exited during release'}
        $complete=@(0..($Players-1)|Where-Object {
         $trace="$run\slot$_\private-rejoin-continuation$suffix.txt"
         (Test-Path $trace) -and @(Get-Content $trace).Count -eq 301
        }).Count
        if($timer.Elapsed.TotalSeconds -gt 90){throw 'Live rejoin continuation incomplete'}
        Start-Sleep -Milliseconds 200
       }until($complete -eq $Players)
       $ready=@();$release=@();$firstHash=(Get-FileHash "$run\slot0\private-rejoin-continuation$suffix.txt").Hash
       for($i=0;$i -lt $Players;$i++){
        $trace=Get-Content "$run\slot$i\private-rejoin-release$suffix.txt" -Raw
        $wasReplacement=[int]($i -eq $last)
                if($trace -notmatch "REJOIN_RELEASE_PASS slot=$i frame=$releaseFrame prepared=1 ready=1 released=1 replacement=$wasReplacement"){throw "Release incomplete for slot $i"}
        if($trace -notmatch "generation=$round udp_port=$newPort"){throw "Wrong epoch UDP port on slot $i"}
        if($trace -notmatch 'RESUME_LOCAL_READY slot=\d+ tick=(\d+)'){throw 'Ready evidence missing'};$ready+=[uint64]$Matches[1]
        if($trace -notmatch 'RESUME_BARRIER_RELEASE slot=\d+ tick=(\d+)'){throw 'Release evidence missing'};$release+=[uint64]$Matches[1]
        $continuation="$run\slot$i\private-rejoin-continuation$suffix.txt"
        $frames=@(Get-Content $continuation|ForEach-Object {[int]($_ -split ' ',2)[0]})
        if(($frames -join ',') -ne (($releaseFrame..($releaseFrame+300)) -join ',') -or (Get-FileHash $continuation).Hash -ne $firstHash){throw "Post-rejoin divergence slot $i"}
       }
       if(($release|Measure-Object -Minimum).Minimum -lt ($ready|Measure-Object -Maximum).Maximum){throw 'Released before all players ready'}
       foreach($i in 0..($Players-1)){
        $crcLog="$run\slot$i\private-rejoin-crc-messages$suffix.txt"
        if(!(Test-Path $crcLog) -or @(Get-Content $crcLog).Count -lt $Players -or (Select-String -Path $crcLog -Pattern 'tagged=0' -Quiet)){throw "Invalid post-release CRC messages slot $i"}
       }
       if($ExerciseRejoinMove){
        $move=Get-Content "$run\slot$last\startup-trace.txt" -Raw
                $moveProof=@([regex]::Matches($move,'REJOIN_MOVE_PASS frame=(\d+) unit=\d+ dx=.* dy=.*')|Where-Object {[int]$_.Groups[1].Value -ge $releaseFrame -and [int]$_.Groups[1].Value -le ($releaseFrame+300)})
        if(!$moveProof.Count){throw 'Missing replacement unit movement evidence in this epoch'}
        $dynamic=@(Get-Content "$run\slot0\private-rejoin-continuation$suffix.txt"|ForEach-Object {($_ -split ' ',2)[1]}|Sort-Object -Unique).Count
        if($dynamic -lt 2){throw 'No simulation state change after movement'}
        Write-Host "REJOIN_MOVE_PASS unique_simulation_states=$dynamic"
       }
       if($ExerciseAutoRejoin){
        $hostEvidence=(Get-Content $hostLog -Raw).Substring($priorHost.Length)
        if($hostEvidence -notmatch "REJOIN_ORIGINAL_CONNECTION_LOST slot=$last" -or $hostEvidence -notmatch "REJOIN_EPOCH_DISTRIBUTED slot=$last"){throw 'Host connection loss/epoch evidence missing'}
        foreach($i in 1..($Players-1)){
         if((Get-Content "$run\slot$i\private-rejoin.txt" -Raw) -notmatch "REJOIN_SIGNED_EPOCH_RECEIVED slot=$i"){throw "No signed epoch evidence slot $i"}
         if((Get-Content "$run\slot$i\private-rejoin-release$suffix.txt" -Raw) -notmatch 'automatic=1'){throw "Not automatic release slot $i"}
        }
        if((Get-Content "$run\slot0\private-rejoin-release$suffix.txt" -Raw) -notmatch 'automatic=1'){throw 'Host not automatic release'}
       }
       Write-Host "DIRECT_CRASH_REJOIN_PASS fixture_coordinated=$(!$ExerciseAutoRejoin) host_pid=$hostPid replacement_pid=$($replacement.Id) slot=$last frame=$releaseFrame matching_frames=301 sha256=$firstHash"
      }
     }
     if($wrong){Stop-Process -Id $replacement.Id -Force;$replacement.WaitForExit(15000)|Out-Null}
     else{$live[$last]=$replacement}
    }
    $rejoinGuestLog=(Get-Content "$run\slot$last\private-rejoin.txt" -Raw).Substring($priorGuest.Length)
    if(@([regex]::Matches($rejoinGuestLog,"REJOIN_SETUP_RULES_VERIFIED slot=$last")).Count -ne $attempts.Count){throw 'Restarted setup and rule digest validation missing'}
    $hostEvidence=(Get-Content $hostLog -Raw).Substring($priorHost.Length)
    if($hostEvidence -notmatch "REJOIN_IDENTITY_REJECTED slot=$last" -or $hostEvidence -notmatch "REJOIN_AUTHENTICATED_NOT_JOINED slot=$last"){throw 'Host proof logs missing'}
    Write-Host "CRASH_REJOIN_AUTHENTICATION_PASS original_host_pid=$hostPid slot=$last gameplay_rejoined=$ExerciseRejoinRelease"
    $received=@(Get-ChildItem "$run\slot$last\PrivateResume" -Filter 'rejoin-live-*.sav'|Where-Object {$_.FullName -notin $beforeSnapshots})
    if($received.Count -ne 1){throw "Expected one verified live snapshot, got $($received.Count)"}
    $meta=Get-Content ($received[0].FullName+'.txt') -Raw
    if($meta -notmatch '(?m)^frame=(\d+)' -or [int]$Matches[1] -le $previousFrame){throw 'Snapshot not taken from live match after original trace'}
    $frame=[int]$Matches[1];$sha=(Get-FileHash $received[0].FullName).Hash
    if($meta -notmatch "(?im)^sha256=$sha" -or $hostEvidence -notmatch "(?im)REJOIN_SNAPSHOT_SENT slot=$last frame=$frame .+ sha256=$sha"){throw 'Snapshot host/guest hash or frame differs'}
        Write-Host "LIVE_REJOIN_SNAPSHOT_PASS frame=$frame sha256=$sha gameplay_rejoined=$ExerciseRejoinRelease"
    $previousFrame=$frame+300
    if($ExerciseAutoRejoin){
     $nextPort=$port+4;$rearmTimer=[Diagnostics.Stopwatch]::StartNew()
     do {
      if(@($live|Where-Object {$_.HasExited}).Count -or $rearmTimer.Elapsed.TotalSeconds -gt 30){throw "Re-arm failed after epoch $round"}
      $rearmLog=Get-Content $hostLog -Raw
      $rearmed=@(1..($Players-1)|Where-Object {$rearmLog -match "REJOIN_WATCH_AUTH_EPOCH slot=$_ generation=$round port=$nextPort"}).Count
      Start-Sleep -Milliseconds 200
     }until($rearmed -eq $Players-1)
     foreach($i in 0..($Players-1)){
      if((Get-Content "$run\slot$i\private-rejoin.txt" -Raw) -notmatch "REJOIN_NEXT_TICKET_SAVED slot=$i generation=$round port=$nextPort"){throw "Next ticket missing slot $i"}
     }
     Write-Host "REJOIN_REARM_PASS generation=$round next_port=$nextPort authenticated_watchers=$rearmed"
    }
    }
    if($RejoinRounds -gt 1){Write-Host "REPEATED_CRASH_REJOIN_PASS rounds=$RejoinRounds original_host_pid=$hostPid alternating_slots=$AlternateRejoinSlot"}
    if($ExerciseRejoinMenu){
     # Copy the most recent protected ticket, then close only the isolated match.
     $offlineDir="$run\unavailable-menu";New-Item -ItemType Directory $offlineDir|Out-Null
     Copy-Item "$run\slot$last\PrivateResume" "$offlineDir\PrivateResume" -Recurse
     Copy-Item "$run\slot$last\Options.ini" "$offlineDir\Options.ini"
     foreach($p in $live){if(!$p.HasExited){Stop-Process -Id $p.Id -Force;$p.WaitForExit(15000)|Out-Null}}
     $env:GENERALS_RESYNC_TEST_USERDATA=$offlineDir
     $env:GENERALS_RESYNC_TEST_REJOIN_MATCH=$null
     $env:GENERALS_RESYNC_TEST_REJOIN_LOAD=$null
     $env:GENERALS_RESYNC_TEST_REJOIN_MENU_CLICK='retry'
     $env:GENERALS_RESYNC_PRIVATE_PORT=$null
     if($ExerciseReconnectReleaseGate){
      $env:GENERALS_RESYNC_PRIVATE_USERDATA=$offlineDir
      $env:GENERALS_RESYNC_TEST_USERDATA=$null
     }
     $offline=Start-Process $exe -WorkingDirectory $Runtime -ArgumentList '-win -nologo -noshellmap -useCwd' -PassThru
     $procs+=$offline;$timer=[Diagnostics.Stopwatch]::StartNew();$offlineLog="$offlineDir\private-rejoin-menu.txt"
     do{
      if($offline.HasExited -or $timer.Elapsed.TotalSeconds -gt 40){throw 'Unavailable-host retry timed out'}
      $evidence=if(Test-Path $offlineLog){Get-Content $offlineLog -Raw}else{''}
      Start-Sleep -Milliseconds 200
     }until(@([regex]::Matches($evidence,'REJOIN_MENU_FAILED phase=-2')).Count -ge 2 -and @([regex]::Matches($evidence,'REJOIN_MENU_UI phase=-2')).Count -ge 2)
     if((Test-Path "$offlineDir\private-rejoin-load.txt") -or $evidence -match 'REJOIN_MENU_BOOTSTRAP_QUEUED' -or $offline.HasExited){throw 'Offline reconnect incorrectly entered gameplay'}
     Write-Host "REJOIN_MENU_UNAVAILABLE_RETRY_PASS attempts=2 process_alive=True no_gameplay_load=True"
    }
   }
   if($Mode -eq 'ExportCrash'){
    $saveHash=(Get-FileHash $file).Hash;$metaHash=(Get-FileHash $sidecar.FullName).Hash
    $hostPid=$procs[0].Id
    if($procs[0].HasExited){throw 'Host exited before deliberate crash'}
    Stop-Process -Id $hostPid -Force
    if(!$procs[0].WaitForExit(15000)){throw 'Host did not terminate'}
    if((Get-FileHash $file).Hash -ne $saveHash -or (Get-FileHash $sidecar.FullName).Hash -ne $metaHash){throw 'Crash changed checkpoint'}
    $count=@(Get-ChildItem "$run\slot0\Save" -Filter 'private-autosave-*.sav.txt').Count
    if($ExportFrame -ge 3900 -and $count -ne 2){throw "Rolling retention expected 2 autosaves, found $count"}
    Write-Host "SOURCE_HOST_CRASHED pid=$hostPid checkpoint_intact=True autosaves=$count"
   }
}elseif($Mode -in 'Resume','DelayedResume','FailedLoad','Transfer','Picker'){
   $t.Restart()
   do{
    $count=@(0..($Players-1)|Where-Object {
     $status="$run\slot$_\private-fresh-resume.txt"
     (Test-Path $status) -and (Get-Content $status -Raw) -match 'FRESH_RESUME_(PASS|FAILED)'
    }).Count
    if($t.Elapsed.TotalSeconds -gt $TimeoutSeconds){throw "Resume barrier result incomplete: $run"}
    Start-Sleep -Milliseconds 200
   }until($count -eq $Players)
   $logs=@(0..($Players-1)|ForEach-Object {Get-Content "$run\slot$_\private-fresh-resume.txt" -Raw})
   if($Mode -eq 'FailedLoad'){
    foreach($i in 0..($Players-1)){
     if($logs[$i] -notmatch 'FRESH_RESUME_FAILED' -or $logs[$i] -match 'RESUME_BARRIER_RELEASE' -or (Test-Path "$run\slot$i\private-fresh-resume-frames.txt")){throw "Peer $i advanced despite restore failure"}
    }
    if($logs[-1] -notmatch 'RESUME_LOCAL_REJECTED' -or $logs[0] -match 'RESUME_BARRIER_ALL_READY'){throw 'Failure path did not reject release'}
    Write-Host "RESUME_BARRIER_FAILURE_PASS peers=$Players released=0 continuation_frames=0"
   }else{
    $readyTicks=@();$releaseTicks=@()
    foreach($i in 0..($Players-1)){
     if($logs[$i] -notmatch 'FRESH_RESUME_PASS preflight=1 load=0 state=1 network=1 barrier=1'){throw "Peer $i failed resume: $($logs[$i])"}
     if($logs[$i] -notmatch 'RESUME_LOCAL_READY slot=\d+ tick=(\d+)'){throw "Peer $i readiness not logged"}
     $readyTicks+=[uint64]$Matches[1]
     if($logs[$i] -notmatch 'RESUME_BARRIER_RELEASE slot=\d+ tick=(\d+)'){throw "Peer $i release not logged"}
     $releaseTicks+=[uint64]$Matches[1]
    }
    $maxReady=($readyTicks|Measure-Object -Maximum).Maximum
    $minRelease=($releaseTicks|Measure-Object -Minimum).Minimum
    if($minRelease -lt $maxReady -or @([regex]::Matches($logs[0],'RESUME_PEER_READY')).Count -ne ($Players-1) -or $logs[0] -notmatch 'RESUME_BARRIER_ALL_READY'){throw 'Early or incomplete barrier release'}
    if($Mode -eq 'DelayedResume'){
     if($logs[-1] -notmatch 'RESUME_BARRIER_PREPARED slot=\d+ tick=(\d+)'){throw 'Delayed peer preparation not logged'}
     if($readyTicks[-1]-[uint64]$Matches[1] -lt 5000){throw 'Deliberate delay was bypassed'}
    }
    $source=Join-Path (Split-Path (Split-Path $Checkpoint -Parent) -Parent) 'private-export-continuation.txt'
    $expectedHash=(Get-FileHash $source).Hash
    $t.Restart()
    do{
     $count=@(0..($Players-1)|Where-Object {
      $trace="$run\slot$_\private-fresh-resume-frames.txt"
      (Test-Path $trace) -and @(Get-Content $trace).Count -eq 301
     }).Count
     if($t.Elapsed.TotalSeconds -gt $TimeoutSeconds){throw "Resumed continuation samples incomplete: $run"}
     Start-Sleep -Milliseconds 200
    }until($count -eq $Players)
    foreach($i in 0..($Players-1)){
     if((Get-FileHash "$run\slot$i\private-fresh-resume-frames.txt").Hash -ne $expectedHash){
      $sourceLines=Get-Content $source;$actualLines=Get-Content "$run\slot$i\private-fresh-resume-frames.txt"
      $first=0;while($first -lt 301 -and $sourceLines[$first] -eq $actualLines[$first]){$first++}
      throw "Source-equivalence failed slot=$i row=$first expected=$($sourceLines[$first]) actual=$($actualLines[$first])"
     }
    }
    if($Mode -in 'Transfer','Picker'){
     foreach($i in 1..($Players-1)){
      $received=Get-ChildItem "$run\slot$i\PrivateResume" -Filter 'received-*.sav'|Select-Object -First 1
      if(!$received -or (Get-FileHash $received.FullName).Hash -ne (Get-FileHash $Checkpoint).Hash -or (Get-FileHash ($received.FullName+'.txt')).Hash -ne (Get-FileHash ($Checkpoint+'.txt')).Hash){throw "Guest $i transfer differs"}
      if((Get-Content "$run\slot$i\private-compatibility.txt" -Raw) -notmatch 'RESUME_TRANSFER_RECEIVED'){throw "Guest $i transfer not logged"}
     }
     if($Mode -eq 'Picker' -and (!(Test-Path "$run\slot0\gui-checkpoint-picker.txt") -or (Get-Content "$run\slot0\gui-checkpoint-picker.txt" -Raw) -notmatch 'PICKER_SELECTED')){throw 'Lobby picker callback did not select the checkpoint'}
     Write-Host "RESUME_TRANSFER_PASS guests=$($Players-1) save_and_sidecar_sha256=True"
    }
    Write-Host "RESUME_BARRIER_PASS mode=$Mode peers=$Players all_verified_before_release=True frames=301 source_equivalence=True"
   }
  }else{
  Start-Sleep -Seconds 2
  $hostLog=Get-Content "$run\slot0\private-compatibility.txt" -Raw
  if($Mode -eq 'Verify'){
   foreach($i in 0..($Players-1)){
    if((Get-Content "$run\slot$i\private-compatibility.txt" -Raw) -notmatch 'RESUME_PREFLIGHT_LOCAL_PASS'){throw "Peer $i did not validate local selection"}
   }
   if($hostLog -notmatch 'Checkpoint verified; resume start is not enabled'){throw 'Verified checkpoint did not block Start'}
}elseif($Mode -in 'WrongRoster','WrongSetup'){
   if($hostLog -notmatch 'RESUME_PREFLIGHT_REJECTED original player slots'){throw 'Roster rejection reason missing'}
}elseif($Mode -eq 'TamperedGuest'){
   if((Get-Content "$run\slot$($Players-1)\private-compatibility.txt" -Raw) -notmatch 'RESUME_PREFLIGHT_REJECTED checkpoint size or SHA-256 differs'){throw 'Tamper rejection reason missing'}
}elseif($Mode -eq 'MissingGuest'){
   if($hostLog -notmatch '@resume-checkpoint'){throw 'Missing checkpoint diagnosis absent'}
}elseif($Mode -eq 'MetadataConflict'){
   if($hostLog -notmatch '@resume-metadata'){throw 'Different metadata diagnosis absent'}
  }elseif($Mode -in 'TransferWrongIdentity','TransferWrongProof','TransferCorrupt'){
   $guest=Get-Content "$run\slot$($Players-1)\private-compatibility.txt" -Raw
   if($guest -notmatch 'RESUME_TRANSFER_REJECTED'){throw 'Transfer rejection reason missing'}
   if(Get-ChildItem "$run\slot$($Players-1)\PrivateResume" -Filter 'received-*.sav'){throw 'Rejected transfer left a checkpoint'}
  }elseif($Mode -in 'WrongIdentity','MissingReceipt'){
   if((Get-Content "$run\slot$($Players-1)\private-compatibility.txt" -Raw) -notmatch 'RESUME_PREFLIGHT_REJECTED original (match identity receipt/key missing|player identity or match receipt differs)'){throw 'Identity rejection reason missing'}
  }elseif($Mode -in 'WrongProof','TransferWrongProof'){
   if($hostLog -notmatch 'original player identity proof rejected'){throw 'Host proof rejection reason missing'}
  }elseif($Mode -eq 'MixedMode'){
   if($hostLog -notmatch '@resume-mode'){throw 'Resume mode disagreement diagnosis absent'}
  }
  if($hostLog -match 'AUTO_KEY_START_COMMITTED'){throw 'Checkpoint lobby started a match before coordinated load barrier exists'}
  Write-Host "RESUME_PREFLIGHT_$($Mode.ToUpperInvariant())_PASS peers=$Players actual=$actual"
 }
}finally{
 foreach($proc in $procs){
  try{if(!$proc.HasExited){Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue};$proc.WaitForExit(15000)|Out-Null}finally{$proc.Dispose()}
 }
 foreach($v in $vars){[Environment]::SetEnvironmentVariable($v,$saved[$v],'Process')}
 Remove-Item -LiteralPath $exe -Force -ErrorAction SilentlyContinue
}
