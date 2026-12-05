[CmdletBinding()]
param(
  [ValidateRange(2,8)][int[]]$Players=@(3,4,5,6,7,8),
  [ValidateRange(1,10000)][int]$FollowFrames=300,
  [ValidateRange(1,100000)][int]$Frame=120,
  [ValidateRange(0,6)][int]$AIPlayers=0,
  [ValidateRange(60,7200)][int]$TimeoutSeconds=240,
  [ValidateRange(0,100000)][int]$ObjectIDGap=0,
  [ValidateRange(0,7)][int]$DropPeerAfterSnapshot=0,
  [ValidateRange(-1,7)][int]$DropPeerDuringRollback=-1,
  [ValidateRange(0,60)][int]$HostRestoreDelaySeconds=0,
  [ValidateRange(0,60)][int]$GuestRestoreDelaySeconds=0,
  [ValidateRange(0,2147483647)][int]$Seed=0,
  [ValidatePattern('^(Random|Faction[A-Za-z0-9]+)$')][string[]]$Factions,
  [switch]$RetryRestore,
  [ValidateRange(-1,7)][int]$FallbackRestoreSlot=-1,
  [switch]$RejectAllFallbacks,
  [ValidatePattern('^(all|[0-7])$')][string]$NormalizeRestore,
  [switch]$ResaveLoadedSnapshot,
  [string]$LoadOnlySnapshot,
  [ValidatePattern('^[0-9A-Fa-f]{8}$')][string]$ExpectedLoadCRC,
  [ValidatePattern('^[0-9A-Fa-f]{8}$')][string]$ExpectedLoadRNG,
  [string]$Map='Maps\Twilight Flame\Twilight Flame.map',
  [switch]$Graphical,[switch]$FaultPlayer,[switch]$WrongToken,[switch]$KeyFault,[switch]$LateToken,[switch]$SplitCRC,
  [ValidateSet('kick','retry','abort')][string]$RepeatDecision,
  [ValidateRange(1,7)][int]$RepeatSlot=0,
  [ValidateRange(-1,7)][int]$SecondFaultSlot=-1,
  [ValidateRange(1,7)][int]$PostKickFaultSlot=0,
  [ValidateRange(0,1000)][int]$SameCameraHeight=0,
  [switch]$HostFault,
  [switch]$TieFault,
  [ValidateRange(0,100000)][int]$HostExitFrame=0,
  [switch]$ExerciseHostDialog,
  [switch]$FullscreenHost,
  [switch]$CaptureDecisionScreenshot,
  [switch]$TintRestoreTest,
  [ValidateRange(0,100000)][int]$DiagnosticsExportFrame=0,
  [string]$FreshResumeCheckpoint,
  [switch]$CompareSavedContinuation,
  [ValidateRange(0,100)][int]$ReconnectStallSeconds=0,
  [ValidateRange(-1,7)][int]$TieAuthority=-1,
  [switch]$ExerciseTieDialog,
  [ValidateRange(0,100000)][int]$CaptureFrame=0,
  [switch]$Journal,
  [switch]$ReplayProbe,
  [switch]$LiveRollback,
  [switch]$PeriodicRollback,
  [switch]$PeriodicRealSchedule,
  [ValidateRange(-1,7)][int]$CorruptCheckpointSlot=-1,
  [ValidateRange(-1,7)][int]$CorruptJournalSlot=-1,
  [ValidateRange(0,1)][int]$CorruptJournalIndex=1,
  [ValidateRange(-1,7)][int]$HistoryBadSlot=-1,
  [string]$BinaryOverride,
  [string]$RuntimeOverride,
  [switch]$NoLegacyDependencies
)
$ErrorActionPreference='Stop'
if($NormalizeRestore -and (!$LateToken -or $LoadOnlySnapshot -or $FallbackRestoreSlot -ge 0 -or $RetryRestore -or $RepeatDecision -or $WrongToken -or $TieFault)){throw 'Normalized restore requires ordinary authenticated recovery.'}
if($NormalizeRestore -and $NormalizeRestore -ne 'all' -and ($Players|Where-Object {$_ -le [int]$NormalizeRestore})){throw 'Normalized restore slot out of range.'}
if($FreshResumeCheckpoint){
  if(!$LateToken -or !$Graphical -or $LoadOnlySnapshot -or $DiagnosticsExportFrame -or $WrongToken -or $ReconnectStallSeconds){throw 'Fresh resume requires normal authenticated graphical fixture'}
  $FreshResumeCheckpoint=(Resolve-Path -LiteralPath $FreshResumeCheckpoint).Path
  $meta=Get-Content ($FreshResumeCheckpoint+'.txt') -Raw
  if($meta -notmatch '(?m)^frame=(\d+)\r?$'){throw 'Missing saved frame metadata'}
  $resumeFrame=[int]$Matches[1]
  if($Frame -le $resumeFrame+300){throw 'Fault must occur after all 301 fresh-resume trace frames'}
  if($CompareSavedContinuation){
    $savedTrace=Join-Path (Split-Path (Split-Path $FreshResumeCheckpoint -Parent) -Parent) 'private-export-continuation.txt'
    if(!(Test-Path -LiteralPath $savedTrace)){throw 'Original saved continuation trace not found'}
  }
}elseif($CompareSavedContinuation){throw 'CompareSavedContinuation requires FreshResumeCheckpoint'}
if($ReconnectStallSeconds -and ($ReconnectStallSeconds -lt 65 -or !$DiagnosticsExportFrame -or $Frame -lt 360 -or $TimeoutSeconds -lt ($ReconnectStallSeconds+120) -or $RepeatDecision)){throw 'Reconnect stall test needs diagnostics, normal fault frame >= 360, 65-100 seconds, and sufficient timeout.'}
if($DiagnosticsExportFrame -and (!$Graphical -or !$LateToken -or $DiagnosticsExportFrame -lt 20 -or $DiagnosticsExportFrame -ge $Frame -or $LoadOnlySnapshot -or $WrongToken)){throw 'Diagnostics export requires a normal graphical authenticated match and a pre-fault frame.'}
if($TintRestoreTest -and (!$Graphical -or !$LateToken -or $RepeatDecision -or $TieFault -or $FollowFrames -lt 300)){throw 'TintRestoreTest requires a graphical donor re-sync and at least 300 follow-up frames.'}
if($LiveRollback -and (!$Journal -or !$TieFault -or $ReplayProbe)){throw 'LiveRollback requires a journal tie fixture.'}
if($HistoryBadSlot -ge 0 -and !$LiveRollback){throw 'HistoryBadSlot requires LiveRollback.'}
if($DropPeerDuringRollback -ge 0 -and (!$LiveRollback -or $HistoryBadSlot -ge 0 -or $CorruptCheckpointSlot -ge 0 -or $CorruptJournalSlot -ge 0 -or $DropPeerAfterSnapshot -or $TieAuthority -ge 0)){throw 'DropPeerDuringRollback needs intact historical rollback without another fault fixture.'}
if($PeriodicRealSchedule -and (!$PeriodicRollback -or $CaptureFrame -ne 300 -or $Frame -ne 2200)){throw 'Real schedule requires PeriodicRollback, CaptureFrame=300, Frame=2200.'}
if($PeriodicRollback -and (!$LiveRollback -or (!$PeriodicRealSchedule -and ($CaptureFrame -ne 120 -or $Frame -notin 220,260)) -or $HistoryBadSlot -ge 0)){throw 'PeriodicRollback requires an eligible live rollback fixture.'}
if(($CorruptCheckpointSlot -ge 0 -or $CorruptJournalSlot -ge 0) -and (!$PeriodicRollback -or $PeriodicRealSchedule -or $Frame -ne 260)){throw 'Corruption fixtures require accelerated periodic mode at frame 260.'}
$NoHistoricalCandidate=($CorruptCheckpointSlot -ge 0 -and $CorruptJournalSlot -ge 0 -and $CorruptJournalIndex -eq 0)
if($NoHistoricalCandidate -and $TieAuthority -lt 0){throw 'Test both invalid candidates with an explicit manual donor.'}
if($CorruptCheckpointSlot -ge 0 -and $CorruptJournalSlot -ge 0 -and !$NoHistoricalCandidate){throw 'Do not corrupt the same candidate twice.'}
if($ReplayProbe -and (!$Journal -or $Graphical -or $KeyFault -or $FaultPlayer)){throw 'Replay probe requires the headless Journal fixture.'}
if($Journal -and (!$CaptureFrame -or $Frame-$CaptureFrame -lt 100 -or $Frame-$CaptureFrame -gt 10000)){throw 'Journal needs a checkpoint and at least 100 frames before the fault, at most 10000.'}
if($CaptureFrame -and ($CaptureFrame -lt 20 -or $CaptureFrame -ge $Frame -or !$LateToken -or $LoadOnlySnapshot -or $WrongToken -or $HostExitFrame -or ($TieFault -and !$LiveRollback) -or $RepeatDecision)){throw 'Capture probe needs a normal later fault, LateToken, and a frame >=20 before Frame.'}
if($HostExitFrame -and (!$LateToken -or $Frame -lt ($HostExitFrame+120) -or $HostFault -or $TieFault -or $WrongToken -or $RepeatDecision -or $DropPeerAfterSnapshot -or $LoadOnlySnapshot -or $ObjectIDGap -or $KeyFault)){throw 'Host departure fixture requires a later independent native fault.'}
if($TieFault -and (!$LateToken -or $HostFault -or $KeyFault -or $FaultPlayer -or $WrongToken -or $RepeatDecision -or $DropPeerAfterSnapshot -or $LoadOnlySnapshot -or $ObjectIDGap)){throw 'Tie fixture requires native RNG injection and authenticated peers.'}
if($HostFault -and (!$LateToken -or $WrongToken -or $LoadOnlySnapshot -or $RepeatDecision -eq 'kick' -or $DropPeerAfterSnapshot -or $ObjectIDGap)){throw 'Host fault fixture requires authenticated majority recovery without guest-removal or load-only fixtures.'}
if($DropPeerAfterSnapshot -and (!$LateToken -or $WrongToken -or $RepeatDecision -or $LoadOnlySnapshot -or $ObjectIDGap -or $GuestRestoreDelaySeconds -lt 5)){throw 'DropPeerAfterSnapshot requires an authenticated normal fault, and guest delay of at least five seconds.'}
if($ObjectIDGap -and (!$LateToken -or $KeyFault -or $LoadOnlySnapshot -or $WrongToken -or $RepeatDecision)){throw 'ObjectIDGap requires a normal native fault with LateToken.'}
if(($ExpectedLoadCRC -or $ExpectedLoadRNG) -and (!$LoadOnlySnapshot -or !$ExpectedLoadCRC -or !$ExpectedLoadRNG)){throw 'ExpectedLoadCRC and ExpectedLoadRNG require each other and LoadOnlySnapshot.'}
if($RejectAllFallbacks -and $FallbackRestoreSlot -lt 0){throw 'RejectAllFallbacks requires FallbackRestoreSlot.'}
if($FallbackRestoreSlot -ge 0 -and (!$LateToken -or $RetryRestore -or $LoadOnlySnapshot -or $WrongToken -or $KeyFault -or $LiveRollback -or $RepeatDecision -or $DropPeerAfterSnapshot -or $TieFault)){throw 'FallbackRestoreSlot requires a normal authenticated mismatch fixture.'}
if($RetryRestore -and (!$LateToken -or $LoadOnlySnapshot -or $WrongToken -or $KeyFault -or $LiveRollback -or $RepeatDecision -or $DropPeerAfterSnapshot)){throw 'RetryRestore needs a normal authenticated mismatch fixture.'}
if($ResaveLoadedSnapshot -and !$LoadOnlySnapshot){throw 'ResaveLoadedSnapshot requires LoadOnlySnapshot.'}
if($LoadOnlySnapshot -and (!$LateToken -or $RepeatDecision -or $KeyFault -or $WrongToken -or $Frame -lt 21)){throw "Load-only requires LateToken, no alternate fault options and Frame >= 21."}
if($RepeatDecision -and (!$LateToken -or $WrongToken -or $FollowFrames -lt 600)){throw 'RepeatDecision requires -LateToken, valid tokens and at least 600 follow frames.'}
if($RepeatSlot -and !$RepeatDecision){throw 'RepeatSlot requires RepeatDecision.'}
if($SecondFaultSlot -ge 0 -and $RepeatDecision -ne 'abort'){throw 'A different second outlier is an abort test.'}
if($PostKickFaultSlot -and ($RepeatDecision -ne 'kick' -or $FollowFrames -lt 1100)){throw 'PostKickFaultSlot requires kick and at least 1100 follow frames.'}
if($ExerciseHostDialog -and (!$Graphical -or !$RepeatDecision)){throw 'ExerciseHostDialog requires Graphical and RepeatDecision.'}
if($FullscreenHost -and (!$Graphical -or !$ExerciseHostDialog)){throw 'FullscreenHost requires graphical host dialog testing.'}
if(($TieAuthority -ge 0 -or $ExerciseTieDialog) -and !$TieFault){throw 'Tie authority and dialog require TieFault.'}
if($ExerciseTieDialog -and !$Graphical){throw 'ExerciseTieDialog requires Graphical.'}
if($ExerciseHostDialog -or $ExerciseTieDialog){
  Add-Type @"
using System;
using System.Runtime.InteropServices;
public static class RecoveryDialogTest {
  [DllImport("user32.dll",CharSet=CharSet.Unicode)] public static extern IntPtr FindWindow(string cls,string title);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h,out uint pid);
  [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr h,int id);
  [DllImport("user32.dll")] public static extern bool IsWindowEnabled(IntPtr h);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
  [DllImport("user32.dll")] public static extern IntPtr GetWindow(IntPtr h,uint command);
  [DllImport("user32.dll")] public static extern int GetWindowLong(IntPtr h,int index);
  [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr h,out RECT rect);
  [DllImport("user32.dll")] static extern IntPtr WindowFromPoint(POINT point);
  [DllImport("user32.dll")] static extern IntPtr GetAncestor(IntPtr h,uint flags);
  [StructLayout(LayoutKind.Sequential)] struct RECT { public int left,top,right,bottom; }
  [StructLayout(LayoutKind.Sequential)] struct POINT { public int x,y; }
  public static int[] Bounds(IntPtr dialog) {
    RECT r;
    if(!GetWindowRect(dialog,out r))return null;
    return new int[]{r.left,r.top,r.right-r.left,r.bottom-r.top};
  }
  public static bool ButtonExposed(IntPtr dialog,IntPtr button) {
    RECT r;
    if(!IsWindowVisible(dialog)||!IsWindowVisible(button)||!GetWindowRect(button,out r))return false;
    POINT p=new POINT{x=(r.left+r.right)/2,y=(r.top+r.bottom)/2};
    return GetAncestor(WindowFromPoint(p),2)==dialog;
  }
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);
  [DllImport("user32.dll")] public static extern IntPtr SendMessage(IntPtr h,uint m,IntPtr w,IntPtr l);
}
"@
}
if($KeyFault -and (!$Graphical -or $FaultPlayer)){throw '-KeyFault requires -Graphical and RNG fault.'}
if($KeyFault){
  Add-Type @"
using System;
using System.Runtime.InteropServices;
public static class RecoveryKeyTest { [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h,uint m,UIntPtr w,IntPtr l); }
"@
}
$root=Split-Path $PSScriptRoot -Parent
$runtime=Join-Path $root $(if($Graphical){'build\graphical-runtime'}else{'build\runtime'})
if($RuntimeOverride){
  $runtime=(Resolve-Path -LiteralPath $RuntimeOverride).Path
  if($runtime -notlike '*\build\*'){throw 'Use an isolated build runtime'}
}
if($SameCameraHeight){
  if(!$Graphical -or $LoadOnlySnapshot){throw 'Shared camera recovery fixture requires a fresh graphical match.'}
  $sourceRuntime=$runtime
  $runtime=Join-Path $root ('build\\camera-active-runtime-'+(Get-Date -Format 'yyyyMMdd-HHmmss')+'-'+[guid]::NewGuid().ToString('N').Substring(0,8))
  New-Item -ItemType Directory $runtime|Out-Null
  foreach($entry in Get-ChildItem $sourceRuntime){
    if($entry.Name -eq 'Data' -or $entry.Name -like 'generalszh*.exe' -or $entry.Name -eq 'libwinpthread-1.dll'){continue}
    $target=Join-Path $runtime $entry.Name
    if($entry.PSIsContainer){New-Item -ItemType Junction -Path $target -Target $entry.FullName|Out-Null}
    else{New-Item -ItemType HardLink -Path $target -Target $entry.FullName|Out-Null}
  }
  $data=Join-Path $runtime 'Data';New-Item -ItemType Directory $data|Out-Null
  foreach($entry in Get-ChildItem (Join-Path $sourceRuntime 'Data')){
    $target=Join-Path $data $entry.Name
    if($entry.Name -eq 'INI'){Copy-Item $entry.FullName $target -Recurse}
    elseif($entry.PSIsContainer){New-Item -ItemType Junction -Path $target -Target $entry.FullName|Out-Null}
    else{New-Item -ItemType HardLink -Path $target -Target $entry.FullName|Out-Null}
  }
  python (Join-Path $PSScriptRoot 'prepare-custom-camera-fixture.py') (Join-Path $runtime 'INIZH.big') (Join-Path $data 'INI\\GameData.ini') $SameCameraHeight
  if($LASTEXITCODE -ne 0){throw 'Could not create isolated shared-camera fixture'}
  Write-Host "CAMERA_FIXTURE height=$SameCameraHeight runtime=$runtime sha256=$((Get-FileHash (Join-Path $data 'INI\\GameData.ini')).Hash)"
}
$binary=Join-Path $root 'build\resync\GeneralsMD\generalszh.exe'
if($BinaryOverride){$binary=(Resolve-Path -LiteralPath $BinaryOverride).Path;if($binary -notlike '*\build\*'){throw 'Use an isolated candidate binary'}}
$exe=Join-Path $runtime 'generalszh-multi-test.exe'
Copy-Item $binary $exe -Force
if((Get-FileHash $binary).Hash -ne (Get-FileHash $exe).Hash){throw 'Test copy hash mismatch'}
if($NoLegacyDependencies){
  foreach($name in 'd3dx8.dll','d3dx8d.dll','libwinpthread-1.dll'){
    if(Test-Path (Join-Path $runtime $name)){throw "Unexpected dependency in SDK-free test runtime: $name"}
  }
}else{
  Copy-Item C:\msys64\mingw32\bin\libwinpthread-1.dll $runtime -Force
  $dx=Join-Path $runtime 'd3dx8d.dll'
  if(!(Test-Path $dx)){throw 'Stage the correct SDK or headless guard first.'}
  $guard=[Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($dx)).Contains('Unexpected D3DX call')
  if($Graphical -eq $guard){throw 'Incorrect graphics dependency for selected test mode.'}
}
$argsList=if($Graphical){'-win -novideo -noshellmap -useCwd'}else{'-headless -useCwd'}
$envVars=@('GENERALS_RESYNC_TEST_FRAME','GENERALS_RESYNC_TEST_MAP','GENERALS_RESYNC_TEST_FOLLOW','GENERALS_RESYNC_TEST_LAN','GENERALS_RESYNC_TEST_AUTO','GENERALS_RESYNC_TEST_FAULT_PLAYER','GENERALS_RESYNC_TEST_GRAPHICAL','GENERALS_RESYNC_TEST_TINT_RESTORE','GENERALS_RESYNC_TEST_EXPORT_FRAME','GENERALS_RESYNC_TEST_RESUME_FILE','GENERALS_RESYNC_TEST_PLAYERS','GENERALS_RESYNC_TEST_SLOT','GENERALS_RESYNC_TEST_FAULT_SLOT','GENERALS_RESYNC_TEST_ALLOW_HOST_FAULT','GENERALS_RESYNC_TEST_FAULT_MASK','GENERALS_RESYNC_TEST_HOST_EXIT_FRAME','GENERALS_RESYNC_TEST_PEER_ROLE','GENERALS_RESYNC_TEST_PEER_PORT','GENERALS_RESYNC_TEST_PEER_TOKEN','GENERALS_RESYNC_TEST_USERDATA','GENERALS_RESYNC_PRIVATE_TOKEN','GENERALS_RESYNC_PRIVATE_PORT','GENERALS_RESYNC_TEST_KEYFAULT','GENERALS_RESYNC_TEST_LATE_TOKEN','GENERALS_RESYNC_TEST_PRODUCTION_XFER','GENERALS_RESYNC_TEST_SPLIT_CRC','GENERALS_RESYNC_TEST_REPEAT','GENERALS_RESYNC_TEST_KICK_DECISION','GENERALS_RESYNC_TEST_POST_KICK_FAULT','GENERALS_RESYNC_TEST_SECOND_FAULT_SLOT','GENERALS_RESYNC_TEST_AI_PLAYERS','GENERALS_RESYNC_TEST_LOAD_ONLY','GENERALS_RESYNC_TEST_NORMALIZE_RESTORE','GENERALS_RESYNC_TEST_RETRY_RESTORE','GENERALS_RESYNC_TEST_FALLBACK_SLOT','GENERALS_RESYNC_TEST_FALLBACK_ALL','GENERALS_RESYNC_TEST_LOAD_RESAVE','GENERALS_RESYNC_TEST_SEED','GENERALS_RESYNC_TEST_FACTIONS','GENERALS_RESYNC_TEST_HOST_RESTORE_DELAY_MS','GENERALS_RESYNC_TEST_GUEST_RESTORE_DELAY_MS','GENERALS_RESYNC_TEST_OBJECT_ID_GAP','GENERALS_RESYNC_TEST_FINISH_SIGNAL','GENERALS_RESYNC_TEST_TIE_DONOR','GENERALS_RESYNC_TEST_CHECKPOINT_CAPTURE_FRAME','GENERALS_RESYNC_TEST_JOURNAL','GENERALS_RESYNC_TEST_REPLAY_PROBE','GENERALS_RESYNC_TEST_LIVE_ROLLBACK','GENERALS_RESYNC_TEST_PERIODIC','GENERALS_RESYNC_TEST_CORRUPT_CHECKPOINT_SLOT','GENERALS_RESYNC_TEST_CORRUPT_JOURNAL_SLOT','GENERALS_RESYNC_TEST_CORRUPT_JOURNAL_INDEX','GENERALS_RESYNC_TEST_HISTORY_BAD_SLOT')
$saved=@{};foreach($v in $envVars){$saved[$v]=[Environment]::GetEnvironmentVariable($v,'Process')}
try{
  foreach($n in $Players){
    if($n+$AIPlayers -gt 8){throw "Too many total players: $n humans + $AIPlayers AI"}
    if($Factions -and $Factions.Count -ne ($n+$AIPlayers)){throw 'Specify exactly one faction per occupied slot.'}
    $env:GENERALS_RESYNC_TEST_HOST_RESTORE_DELAY_MS="$($HostRestoreDelaySeconds*1000)"
    $env:GENERALS_RESYNC_TEST_GUEST_RESTORE_DELAY_MS="$($GuestRestoreDelaySeconds*1000)"
    $env:GENERALS_RESYNC_TEST_OBJECT_ID_GAP="$ObjectIDGap"
    $env:GENERALS_RESYNC_TEST_SEED="$Seed"
    $env:GENERALS_RESYNC_TEST_FACTIONS=if($Factions){$Factions -join ','}else{$null}
    $env:GENERALS_RESYNC_TEST_AI_PLAYERS="$AIPlayers"
    if($FallbackRestoreSlot -ge $n){throw 'Fallback rejection slot outside roster.'}
    if($FallbackRestoreSlot -ge 0 -and $HostFault -and $n -lt 3){throw 'Host-fault alternate donor requires at least 3 players.'}
    $env:GENERALS_RESYNC_TEST_FALLBACK_SLOT=if($FallbackRestoreSlot -ge 0){[string]$FallbackRestoreSlot}else{$null}
    $env:GENERALS_RESYNC_TEST_FALLBACK_ALL=if($RejectAllFallbacks){'1'}else{$null}
    $env:GENERALS_RESYNC_TEST_RETRY_RESTORE=if($RetryRestore){'1'}else{$null}
    $env:GENERALS_RESYNC_TEST_NORMALIZE_RESTORE=if($NormalizeRestore){$NormalizeRestore}else{$null}
    $env:GENERALS_RESYNC_TEST_LOAD_RESAVE=if($ResaveLoadedSnapshot){'1'}else{$null}
    $env:GENERALS_RESYNC_TEST_LOAD_ONLY=if($LoadOnlySnapshot){(Resolve-Path -LiteralPath $LoadOnlySnapshot).Path}else{$null}
    $run=Join-Path $root ('build\multi-resync-tests\'+(Get-Date -Format 'yyyyMMdd-HHmmss')+"-$n-"+[Guid]::NewGuid().ToString('N').Substring(0,8))
    # Game lockstep uses UDP while recovery uses TCP. Probe both protocols
    # on the exact addresses, outside Windows' default dynamic port range.
    $port=0
    for($attempt=0;$attempt -lt 32 -and !$port;$attempt++){
      $candidate=Get-Random -Minimum 20000 -Maximum 49000
      $sockets=@()
      try{
        foreach($i in 0..($n-1)){
          $address=[Net.IPAddress]::Parse("127.0.0.$($i+1)")
          $udp=[Net.Sockets.Socket]::new([Net.Sockets.AddressFamily]::InterNetwork,[Net.Sockets.SocketType]::Dgram,[Net.Sockets.ProtocolType]::Udp)
          $sockets+=$udp
          $udp.ExclusiveAddressUse=$true
          $udp.Bind([Net.IPEndPoint]::new($address,$candidate))
        }
        $tcp=[Net.Sockets.Socket]::new([Net.Sockets.AddressFamily]::InterNetwork,[Net.Sockets.SocketType]::Stream,[Net.Sockets.ProtocolType]::Tcp)
        $sockets+=$tcp
        $tcp.ExclusiveAddressUse=$true
        $tcp.Bind([Net.IPEndPoint]::new([Net.IPAddress]::Loopback,$candidate))
        $port=$candidate
      }catch [Net.Sockets.SocketException]{}finally{foreach($socket in $sockets){$socket.Dispose()}}
    }
    if(!$port){throw 'No available test UDP/TCP port'}
    if($DropPeerAfterSnapshot -ge $n){throw 'DropPeerAfterSnapshot must identify a non-host peer in this run.'}
    if($DropPeerDuringRollback -ge $n){throw 'Rollback departure slot outside roster.'}
    $token=[Guid]::NewGuid().ToString('N')
    $env:GENERALS_RESYNC_TEST_FRAME="$Frame"
    $env:GENERALS_RESYNC_TEST_CHECKPOINT_CAPTURE_FRAME=if($CaptureFrame){[string]$CaptureFrame}else{$null}
    $env:GENERALS_RESYNC_TEST_JOURNAL=if($Journal){'1'}else{$null}
    $env:GENERALS_RESYNC_TEST_REPLAY_PROBE=if($ReplayProbe){'1'}else{$null}
    $env:GENERALS_RESYNC_TEST_LIVE_ROLLBACK=if($LiveRollback){'1'}else{$null}
    $env:GENERALS_RESYNC_TEST_PERIODIC=if($PeriodicRealSchedule){'real'}elseif($PeriodicRollback){'1'}else{$null}
    if($CorruptCheckpointSlot -ge $n){throw 'CorruptCheckpointSlot outside roster'}
    $env:GENERALS_RESYNC_TEST_CORRUPT_CHECKPOINT_SLOT=if($CorruptCheckpointSlot -ge 0){[string]$CorruptCheckpointSlot}else{$null}
    if($CorruptJournalSlot -ge $n){throw 'CorruptJournalSlot outside roster'}
    $env:GENERALS_RESYNC_TEST_CORRUPT_JOURNAL_SLOT=if($CorruptJournalSlot -ge 0){[string]$CorruptJournalSlot}else{$null}
    $env:GENERALS_RESYNC_TEST_CORRUPT_JOURNAL_INDEX=if($CorruptJournalSlot -ge 0){[string]$CorruptJournalIndex}else{$null}
    $env:GENERALS_RESYNC_TEST_HISTORY_BAD_SLOT=if($HistoryBadSlot -ge 0){[string]$HistoryBadSlot}else{$null}
    if($HistoryBadSlot -ge $n){throw 'HistoryBadSlot is outside current roster'}
    $env:GENERALS_RESYNC_TEST_FOLLOW="$FollowFrames"
    $env:GENERALS_RESYNC_TEST_MAP=$Map
    $env:GENERALS_RESYNC_TEST_LAN='1'
    $env:GENERALS_RESYNC_TEST_SPLIT_CRC=if($SplitCRC){'1'}else{$null}
    $env:GENERALS_RESYNC_TEST_AUTO='1'
    $env:GENERALS_RESYNC_TEST_GRAPHICAL=if($Graphical){'1'}else{$null}
    $env:GENERALS_RESYNC_TEST_TINT_RESTORE=if($TintRestoreTest){'1'}else{$null}
    $env:GENERALS_RESYNC_TEST_EXPORT_FRAME=if($DiagnosticsExportFrame){[string]$DiagnosticsExportFrame}else{$null}
    $env:GENERALS_RESYNC_TEST_RESUME_FILE=if($FreshResumeCheckpoint){$FreshResumeCheckpoint}else{$null}
    $env:GENERALS_RESYNC_TEST_KEYFAULT=if($KeyFault){'1'}else{$null}
    $env:GENERALS_RESYNC_TEST_PRODUCTION_XFER=if($LateToken){'1'}else{$null}
    $env:GENERALS_RESYNC_TEST_FAULT_PLAYER=if($FaultPlayer){'1'}else{$null}
    $env:GENERALS_RESYNC_TEST_PLAYERS="$n"
    if($HostExitFrame -and $n -lt 4){throw 'Host departure fixture needs at least three survivors.'}
    $env:GENERALS_RESYNC_TEST_HOST_EXIT_FRAME=if($HostExitFrame){[string]$HostExitFrame}else{$null}
    if($HostFault -and $n -lt 3){throw 'Host fault requires a strict majority of at least three humans.'}
    if($TieFault -and ($n -lt 4 -or $n%2)){throw 'Tie fixture requires an even 4-8 players.'}
    if($TieFault -and $TieAuthority -ge 0 -and $TieAuthority -ne 0 -and $TieAuthority -ne $n/2){throw 'Choose the lowest slot of a tied group, 0 or n/2.'}
    $env:GENERALS_RESYNC_TEST_TIE_DONOR=if($TieAuthority -ge 0 -and !$ExerciseTieDialog){[string]$TieAuthority}else{$null}
    $faultSlot=if($HostFault -or $TieFault){0}elseif($RepeatSlot){$RepeatSlot}else{$n-1}
    $env:GENERALS_RESYNC_TEST_ALLOW_HOST_FAULT=if($HostFault -or $TieFault){'1'}else{$null}
    $env:GENERALS_RESYNC_TEST_FAULT_MASK=if($TieFault){[string]((1 -shl ([int]($n/2)))-1)}else{$null}
    if($RepeatDecision -and ($faultSlot -ge $n -or ($RepeatDecision -eq 'kick' -and $n -lt 3))){throw 'Repeated mismatch requires a valid fault slot; kick requires at least 3 players.'}
    $env:GENERALS_RESYNC_TEST_FAULT_SLOT="$faultSlot"
    $env:GENERALS_RESYNC_TEST_REPEAT=if($RepeatDecision){'1'}else{$null}
    $env:GENERALS_RESYNC_TEST_KICK_DECISION=if($RepeatDecision -and !$ExerciseHostDialog){$RepeatDecision}else{$null}
    $secondSlot=if($SecondFaultSlot -ge 0){$SecondFaultSlot}else{$faultSlot}
    if($secondSlot -ge $n){throw 'Invalid second fault slot'}
    if($PostKickFaultSlot -and ($PostKickFaultSlot -ge $n -or $PostKickFaultSlot -eq $faultSlot)){throw 'Post-kick fault slot must be a surviving non-host player.'}
    $env:GENERALS_RESYNC_TEST_SECOND_FAULT_SLOT=if($RepeatDecision){"$secondSlot"}else{$null}
    $env:GENERALS_RESYNC_TEST_POST_KICK_FAULT=if($PostKickFaultSlot){"$PostKickFaultSlot"}else{$null}
    $finishSignal=Join-Path $run 'finish.signal'
    $env:GENERALS_RESYNC_TEST_FINISH_SIGNAL=$finishSignal
    $env:GENERALS_RESYNC_TEST_PEER_PORT="$port"
    $env:GENERALS_RESYNC_TEST_PEER_TOKEN=$token
    $env:GENERALS_RESYNC_PRIVATE_PORT="$port"
    $procs=@()
    Write-Host "Starting $n independent peers, $AIPlayers brutal AI, seed=$Seed, map=$Map, fault slot $faultSlot, graphical=$Graphical, port=$port, logs=$run"
    try{
      for($i=0;$i -lt $n;$i++){
        $dir=Join-Path $run "slot$i"
        New-Item -ItemType Directory -Path (Join-Path $dir 'Save') -Force|Out-Null
        $env:GENERALS_RESYNC_TEST_USERDATA=$dir
        $env:GENERALS_RESYNC_TEST_SLOT="$i"
        $env:GENERALS_RESYNC_TEST_PEER_ROLE=if($i -eq 0){'host'}else{'client'}
        $peerToken=if($WrongToken -and $i -eq ($n-1)){[Guid]::NewGuid().ToString('N')}else{$token}
        $env:GENERALS_RESYNC_PRIVATE_TOKEN=if($LateToken){$null}else{$peerToken}
        $env:GENERALS_RESYNC_TEST_LATE_TOKEN=if($LateToken){$peerToken}else{$null}
        $peerArgs=if($FullscreenHost -and $i -eq 0){'-novideo -noshellmap -useCwd'}else{$argsList}
        $procs+=Start-Process $exe -WorkingDirectory $runtime -ArgumentList $peerArgs -PassThru -RedirectStandardOutput (Join-Path $dir 'stdout.txt') -RedirectStandardError (Join-Path $dir 'stderr.txt')
      }
      $timer=[Diagnostics.Stopwatch]::StartNew()
      $keySent=$false
      $dialogClicked=$false
      $peerDropped=$false
      $finishSignalled=$false
      $stallCompleted=$false
      if($ReconnectStallSeconds -and !('PrivateReconnectStallTest' -as [type])){
        Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
public static class PrivateReconnectStallTest {
    [DllImport("ntdll.dll")] public static extern int NtSuspendProcess(IntPtr process);
    [DllImport("ntdll.dll")] public static extern int NtResumeProcess(IntPtr process);
}
"@
      }
      while(@($procs|Where-Object {!$_.HasExited}).Count){
        if($ReconnectStallSeconds -and !$stallCompleted){
          $hostFile=Get-ChildItem "$run\slot0" -File -Filter 'private-network-diagnostics-*.txt'|Select-Object -First 1
          if($hostFile){
            $sample=[string](Get-Content $hostFile.FullName -Tail 1)
            $match=[regex]::Match($sample,' frame=(\d+) ')
            if($match.Success -and [int]$match.Groups[1].Value -ge [math]::Max(90,$DiagnosticsExportFrame) -and [int]$match.Groups[1].Value -lt ($Frame-30)){
              $target=$procs[$n-1]
              if($target.HasExited){throw 'Stall target already exited'}
              $handle=$target.Handle
              $rc=[PrivateReconnectStallTest]::NtSuspendProcess($handle)
              if($rc -ne 0){throw "Suspending isolated peer failed status=$rc"}
              try{
                Write-Host "RECONNECT_STALL_BEGIN slot=$($n-1) pid=$($target.Id) frame=$($match.Groups[1].Value) seconds=$ReconnectStallSeconds"
                $stallTimer=[Diagnostics.Stopwatch]::StartNew()
                while($stallTimer.Elapsed.TotalSeconds -lt $ReconnectStallSeconds){
                  Start-Sleep -Seconds 5
                  Write-Host "RECONNECT_STALL_SAMPLE seconds=$([int]$stallTimer.Elapsed.TotalSeconds) $([string](Get-Content $hostFile.FullName -Tail 1))"
                }
                $last=[string](Get-Content $hostFile.FullName -Tail 1)
                if($last -notmatch 'sim_fps=0\.00 '){throw 'Host did not remain paused during temporary peer stall'}
              }finally{
                $rc=[PrivateReconnectStallTest]::NtResumeProcess($handle)
                if($rc -ne 0){throw "Resuming isolated peer failed status=$rc"}
                Write-Host 'RECONNECT_STALL_END'
              }
              $stallCompleted=$true
            }
          }
        }
        if($KeyFault -and !$keySent){
          $target=$procs[$faultSlot];$target.Refresh()
          $traceFile=Join-Path $run "slot$faultSlot\startup-trace.txt"
          if($target.MainWindowHandle -ne 0 -and (Test-Path $traceFile)){
            $line=(Get-Content $traceFile -Tail 5 | Where-Object {$_ -match 'frame=(\d+) inGame=1'} | Select-Object -Last 1)
            if($line -match 'frame=(\d+) inGame=1' -and [int]$Matches[1] -ge $Frame){
              if(![RecoveryKeyTest]::PostMessage($target.MainWindowHandle,0x100,[UIntPtr]::new([uint32]0x77),[IntPtr]::new([int]1))){throw 'F8 WM_KEYDOWN delivery failed'}
              [RecoveryKeyTest]::PostMessage($target.MainWindowHandle,0x101,[UIntPtr]::new([uint32]0x77),[IntPtr]::new([int]1))|Out-Null
              $keySent=$true;Write-Host "F8 posted to graphical client slot $faultSlot"
            }
          }
        }
        if($ExerciseHostDialog -and !$dialogClicked){
          $dialog=[RecoveryDialogTest]::FindWindow('#32770','Re-sync: repeated mismatch')
          if($dialog -ne [IntPtr]::Zero){
            [uint32]$owner=0
            [void][RecoveryDialogTest]::GetWindowThreadProcessId($dialog,[ref]$owner)
            if($owner -eq $procs[0].Id){
              $id=if($RepeatDecision -eq 'kick'){6}elseif($RepeatDecision -eq 'retry'){7}else{2}
              $button=[RecoveryDialogTest]::GetDlgItem($dialog,$id)
              if($button -eq [IntPtr]::Zero -or ![RecoveryDialogTest]::IsWindowEnabled($button)){throw 'Expected enabled host confirmation button not found'}
              if($n -eq 2){
                $kick=[RecoveryDialogTest]::GetDlgItem($dialog,6)
                if($kick -eq [IntPtr]::Zero -or [RecoveryDialogTest]::IsWindowEnabled($kick)){throw 'Kick must be disabled in two-player repeated mismatch dialog'}
                Write-Host 'TWO_PLAYER_KICK_DISABLED'
              }
              $visibilityTimer=[Diagnostics.Stopwatch]::StartNew()
              while(![RecoveryDialogTest]::ButtonExposed($dialog,$button) -and $visibilityTimer.Elapsed.TotalSeconds -lt 3){Start-Sleep -Milliseconds 100}
              if(![RecoveryDialogTest]::ButtonExposed($dialog,$button)){throw 'Host confirmation button is obscured by another window'}
              $gameOwner=[RecoveryDialogTest]::GetWindow($dialog,4)
              if($gameOwner -eq [IntPtr]::Zero){throw 'Host decision dialog has no game owner'}
              if(([RecoveryDialogTest]::GetWindowLong($gameOwner,-20) -band 8) -ne 0){throw 'Game owner remains topmost while dialog awaits input'}
              if(([RecoveryDialogTest]::GetWindowLong($dialog,-20) -band 8) -eq 0){throw 'Decision dialog is not topmost'}
              Write-Host "HOST_CONFIRMATION_DIALOG_EXPOSED foreground=$([RecoveryDialogTest]::GetForegroundWindow() -eq $dialog) fullscreen_host=$FullscreenHost"
              if($CaptureDecisionScreenshot){
                Add-Type -AssemblyName System.Drawing
                $bounds=[RecoveryDialogTest]::Bounds($dialog)
                if(!$bounds){throw 'Could not determine decision screenshot bounds'}
                Start-Sleep -Milliseconds 300
                $bitmap=[Drawing.Bitmap]::new($bounds[2],$bounds[3])
                $graphics=[Drawing.Graphics]::FromImage($bitmap)
                try{
                  $graphics.CopyFromScreen($bounds[0],$bounds[1],0,0,$bitmap.Size)
                  $path=Join-Path $run 'host-decision.png'
                  $bitmap.Save($path,[Drawing.Imaging.ImageFormat]::Png)
                  Write-Host "DECISION_SCREENSHOT=$path"
                }finally{$graphics.Dispose();$bitmap.Dispose()}
              }
              if(![RecoveryDialogTest]::PostMessage($dialog,0x111,[IntPtr]::new($id),$button)){throw 'Dialog button command failed'}
              $dialogClicked=$true;Write-Host "HOST_CONFIRMATION_DIALOG_CLICKED action=$RepeatDecision"
            }
          }
        }
        if($ExerciseTieDialog -and !$dialogClicked){
          $dialog=[RecoveryDialogTest]::FindWindow('#32770','Re-sync: choose game state')
          if($dialog -ne [IntPtr]::Zero){
            [uint32]$owner=0
            [void][RecoveryDialogTest]::GetWindowThreadProcessId($dialog,[ref]$owner)
            if($owner -eq $procs[0].Id){
              $list=[RecoveryDialogTest]::GetDlgItem($dialog,1001)
              if($list -eq [IntPtr]::Zero){throw 'Tie group list not found'}
              $count=[RecoveryDialogTest]::SendMessage($list,0x18B,[IntPtr]::Zero,[IntPtr]::Zero).ToInt32()
              if($count -ne 2){throw "Expected two genuine state groups, got $count"}
              $id=2
              if($TieAuthority -ge 0){
                $index=-1
                for($j=0;$j -lt $count;$j++){
                  if([RecoveryDialogTest]::SendMessage($list,0x199,[IntPtr]::new($j),[IntPtr]::Zero).ToInt32() -eq $TieAuthority){$index=$j}
                }
                if($index -lt 0){throw 'Requested state group missing from dialog'}
                [void][RecoveryDialogTest]::SendMessage($list,0x186,[IntPtr]::new($index),[IntPtr]::Zero)
                [void][RecoveryDialogTest]::SendMessage($dialog,0x111,[IntPtr]::new(66537),$list)
                $id=1
              }
              $button=[RecoveryDialogTest]::GetDlgItem($dialog,$id)
              if($button -eq [IntPtr]::Zero -or ![RecoveryDialogTest]::PostMessage($dialog,0x111,[IntPtr]::new($id),$button)){throw 'Tie dialog button command failed'}
              $dialogClicked=$true
              Write-Host "TIE_DIALOG_CLICKED donor=$TieAuthority groups=$count"
            }
          }
        }
        if($DropPeerAfterSnapshot -and !$peerDropped){
          $faultPath=Join-Path $run "slot$DropPeerAfterSnapshot\checkpoint-result.txt"
          if((Test-Path $faultPath) -and (Get-Content $faultPath -Raw) -match 'TEST_GUEST_RESTORE_DELAY_MS='){
            $target=$procs[$DropPeerAfterSnapshot]
            if($target.HasExited){throw 'Disconnect target already exited'}
            Stop-Process -Id $target.Id -Force
            $peerDropped=$true
            Write-Host "TEST_PEER_DROPPED_BEFORE_ACK slot=$DropPeerAfterSnapshot"
          }
        }
        if($DropPeerDuringRollback -ge 0 -and !$peerDropped){
          $faultPath=Join-Path $run "slot$DropPeerDuringRollback\checkpoint-result.txt"
          if(Test-Path $faultPath){
            $observed=Get-Content $faultPath -Raw
            if($observed -match 'PRIVATE_LAN_ROLLBACK_BEGIN checkpoint='){
              if($observed -match 'PRIVATE_LAN_ROLLBACK_LOCAL_READY'){throw 'Rollback target finished before departure fixture'}
              $target=$procs[$DropPeerDuringRollback]
              if($target.HasExited){throw 'Rollback target already exited'}
              Stop-Process -Id $target.Id -Force
              $peerDropped=$true
              Write-Host "TEST_PEER_DROPPED_DURING_ROLLBACK slot=$DropPeerDuringRollback"
            }
          }
        }
        if(!$finishSignalled){
          $completed=0
          for($j=0;$j -lt $n;$j++){
            $logFile=Join-Path $run "slot$j\checkpoint-result.txt"
            if((Test-Path $logFile) -and (Get-Content $logFile -Raw) -match 'FOLLOWUP_COMPLETE frame=|PRIVATE_LAN_REMOVED_BY_HOST|NATIVE_HOST_EXIT_SENT frame='){
              $completed++
            }
          }
          if($completed -eq $n){
            [IO.File]::WriteAllText($finishSignal,'complete')
            $finishSignalled=$true
            Write-Host "COORDINATED_TEST_FINISH peers=$n"
          }
        }
        if($timer.Elapsed.TotalSeconds -gt $TimeoutSeconds){throw 'Multi-peer timeout.'}
        Start-Sleep -Milliseconds 250
      }
      $logs=@()
      for($i=0;$i -lt $n;$i++){
        $result=Join-Path $run "slot$i\checkpoint-result.txt"
        if(!(Test-Path $result)){throw "Slot $i never reached native mismatch; logs $run"}
        $logs+=Get-Content $result -Raw
        $delay=if($i -eq 0){$HostRestoreDelaySeconds}else{$GuestRestoreDelaySeconds}
        $role=if($i -eq 0){'HOST'}else{'GUEST'}
        if($delay -and $logs[-1] -notmatch "TEST_$($role)_RESTORE_DELAY_MS=$($delay*1000)"){throw "Slot $i did not exercise requested restore delay"}

        if($ObjectIDGap){
          $errors=Get-Content (Join-Path $run "slot$i\stderr.txt") -Raw
          if($errors -notmatch 'RECOVERY_OBJECT_ID_COUNTER saved=(\d+) in_use_next=(\d+)'){throw "Slot $i missing object counter audit"}
          if([int64]$Matches[1] -le [int64]$Matches[2]){throw "Slot $i had no live-ID gap at recovery"}
        }
        if($Factions){
          $trace=Get-Content (Join-Path $run "slot$i\startup-trace.txt") -Raw
          for($j=0;$j -lt $Factions.Count;$j++){
            if($trace -notmatch "STRESS_FACTION slot=$j name=$([regex]::Escape($Factions[$j]))\b"){throw "Slot $i did not use expected faction $j"}
          }
        }
      }
      if($DropPeerAfterSnapshot){
        if(!$peerDropped){throw 'Disconnect fixture did not terminate its target before ACK'}
        for($i=0;$i -lt $n;$i++){
          $l=$logs[$i]
          if($l -match 'LIVE_HOST_RESUME|LIVE_CLIENT_RESUME|PRIVATE_LAN_ALL_READY|PRIVATE_LAN_RECOVERY_PASS'){throw "Peer $i resumed despite a missing authenticated ACK"}
          if($i -ne $DropPeerAfterSnapshot -and $l -notmatch 'PRIVATE_LAN_RECOVERY_FAILED'){throw "Survivor $i did not fail closed"}
        }
        if($logs[$DropPeerAfterSnapshot] -notmatch 'LIVE_SNAPSHOT_RECEIVED'){throw 'Disconnect target did not receive snapshot'}
        if($logs[0] -match "PRIVATE_LAN_ACK slot=$DropPeerAfterSnapshot\b"){throw 'Disconnect target acknowledged before failure'}
        Write-Host "PEER_DROP_BEFORE_ACK_PASS players=$n target=$DropPeerAfterSnapshot"
        continue
      }
      if($DropPeerDuringRollback -ge 0){
        if(!$peerDropped){throw 'No isolated peer was terminated during rollback'}
        for($i=0;$i -lt $n;$i++){
          $l=$logs[$i]
          if($l -match 'LIVE_HOST_RESUME|LIVE_CLIENT_RESUME|PRIVATE_LAN_ROLLBACK_ALL_READY|PRIVATE_LAN_RECOVERY_PASS'){throw "Peer $i resumed without complete rollback barrier"}
          if($i -ne $DropPeerDuringRollback -and $l -notmatch 'PRIVATE_LAN_RECOVERY_FAILED'){throw "Survivor $i did not fail closed"}
        }
        if($logs[$DropPeerDuringRollback] -notmatch 'PRIVATE_LAN_ROLLBACK_BEGIN' -or $logs[$DropPeerDuringRollback] -match 'PRIVATE_LAN_ROLLBACK_LOCAL_READY'){throw 'Target was not interrupted before local ready'}
        Write-Host "ROLLBACK_PEER_DROP_FAIL_CLOSED_PASS players=$n target=$DropPeerDuringRollback"
        continue
      }
      if($HostExitFrame){
        if($logs[0] -notmatch "NATIVE_HOST_EXIT_SENT frame=$HostExitFrame\b" -or $logs[0] -match 'PRIVATE_LAN_RECOVERY_PASS'){throw 'Original host did not leave normally at the requested frame'}
        $coordinator=1;$mask=(1 -shl $n)-2;$maskHex='{0:X2}' -f $mask
        $h=$logs[$coordinator]
        if($h -notmatch 'NATIVE_CRC_MISMATCH_DETECTED frame=(\d+)'){throw 'New coordinator did not detect mismatch'}
        $detected=[int]$Matches[1]
        if($detected -le $Frame -or $h -notmatch "PRIVATE_LAN_ALL_READY peers=$($n-2) frame=$detected\b" -or $h -notmatch 'LIVE_HOST_RESUME'){throw 'New coordinator did not collect every survivor ACK'}
        $ref=@(Get-Content (Join-Path $run 'slot1\checkpoint-frames.txt'))
        if($ref.Count -ne $FollowFrames+1){throw 'Incomplete migrated coordinator trace'}
        $sha=(Get-FileHash (Join-Path $run 'slot1\Save\resync-host.sav')).Hash
        for($i=1;$i -lt $n;$i++){
          $l=$logs[$i]
          if($l -notmatch "PRIVATE_LAN_COORDINATOR slot=1 roster=$maskHex" -or
             $l -notmatch "PRIVATE_LAN_AUTHORITY donor=1 votes=$($n-2) total=$($n-1) outlier=$($n-1) two_player_fallback=0" -or
             $l -notmatch 'PRIVATE_LAN_RECOVERY_PASS' -or $l -notmatch "FOLLOWUP_COMPLETE frame=$($detected+$FollowFrames)\b"){throw "Survivor $i did not verify migrated recovery"}
          if($i -ne $coordinator){
            if((Get-FileHash (Join-Path $run "slot$i\resync-received.sav")).Hash -ne $sha){throw "Survivor $i snapshot mismatch"}
            $trace=@(Get-Content (Join-Path $run "slot$i\checkpoint-frames.txt"))
            if($trace.Count -ne $ref.Count){throw "Survivor $i trace length differs"}
            for($f=0;$f -lt $ref.Count;$f++){if($ref[$f] -ne $trace[$f]){throw "Survivor $i diverges at frame $($detected+$f)"}}
          }
        }
        Write-Host "HOST_MIGRATION_RECOVERY_PASS original_players=$n survivors=$($n-1) coordinator=1 mask=$maskHex matching_frames=$($ref.Count)"
        continue
      }
      if($CaptureFrame -and !$PeriodicRollback){
        $signature=$null
        for($i=0;$i -lt $n;$i++){
          $capture=Get-Content (Join-Path $run "slot$i\checkpoint-capture.txt") -Raw
          if($capture -notmatch "CHECKPOINT_CAPTURE_PASS frame=$CaptureFrame crc=([0-9A-F]{8}) rng=([0-9A-F]{8}) counter=(\d+)"){throw "Missing valid checkpoint capture slot $i"}
          $current="$($Matches[1]) $($Matches[2]) $($Matches[3])"
          if($null -eq $signature){$signature=$current}elseif($signature -ne $current){throw "Checkpoint states disagree: expected $signature got $current slot $i"}
          $save=Join-Path $run "slot$i\Save\resync-periodic.sav"
          if(!(Test-Path $save) -or (Get-Item $save).Length -le 0){throw "Missing nonempty checkpoint file slot $i"}
        }
        Write-Host "CHECKPOINT_CAPTURE_AGREEMENT players=$n frame=$CaptureFrame signature=$signature"
      }
      if($ReplayProbe){
        $expected=$Frame-$CaptureFrame+1
        $sha=(Get-FileHash (Join-Path $run 'slot0\historical-reference.bin')).Hash
        for($i=0;$i -lt $n;$i++){
          if($logs[$i] -notmatch "HISTORICAL_REPLAY_PASS first=$CaptureFrame target=$Frame matched=$expected commands=([1-9]\d*) elapsed_ms=\d+ network_preserved=1" -or $logs[$i] -match 'HISTORICAL_REPLAY_FAILED|HISTORICAL_REPLAY_DIVERGED|LIVE_CLIENT_RESUME|LIVE_HOST_RESUME'){
            throw "Historical replay did not match every reference frame on slot $i. See $run"
          }
          if((Get-FileHash (Join-Path $run "slot$i\historical-reference.bin")).Hash -ne $sha){throw "Reference trace differed on slot $i"}
        }
        Write-Host "HISTORICAL_REPLAY_TEST_PASS players=$n first=$CaptureFrame target=$Frame matching_frames=$expected reference_sha256=$sha"
        continue
      }
      if($LiveRollback -and $HistoryBadSlot -lt 0 -and !$NoHistoricalCandidate){
        if($logs[0] -notmatch 'NATIVE_CRC_MISMATCH_DETECTED frame=(\d+)'){throw 'Missing native mismatch'}
        $detected=[int]$Matches[1]
        if($detected -le $Frame -or $logs[0] -notmatch "PRIVATE_LAN_DECISION action=3 target=-1" -or
           $logs[0] -notmatch "PRIVATE_LAN_ROLLBACK_ALL_READY peers=$($n-1) frame=$detected\b"){throw 'Historical replay barrier was not committed'}
        $ref=@(Get-Content (Join-Path $run 'slot0\checkpoint-frames.txt'))
        if($ref.Count -ne $FollowFrames+1){throw 'Missing post-rollback trace'}
        $selected=$CaptureFrame
        $journalName='private-command-journal.bin'
        $commandCount='([1-9]\d*)'
        if($PeriodicRollback){
          $firstFrame=if($PeriodicRealSchedule){300}else{120}
          $secondFrame=if($PeriodicRealSchedule){2100}else{240}
          $selected=if($Frame -eq 220 -or $CorruptCheckpointSlot -ge 0 -or ($CorruptJournalSlot -ge 0 -and $CorruptJournalIndex -eq 1)){$firstFrame}else{$secondFrame}
          $index=if($selected -eq $firstFrame){0}else{1}
          $journalName="private-command-journal-$index.bin"
          $commandCount=if($selected -eq $firstFrame){'([1-9]\d*)'}else{'(\d+)'}
          $first=@();$second=@()
          for($i=0;$i -lt $n;$i++){
            $capture=Get-Content (Join-Path $run "slot$i\private-periodic-checkpoint.txt") -Raw
            if($capture -notmatch "PERIODIC_CHECKPOINT_PASS slot=0 frame=$firstFrame crc=([0-9A-F]{8}) rng=([0-9A-F]{8}) counter=(\d+)"){throw "Missing first live checkpoint slot $i"}
            $first+="$( $Matches[1] ) $( $Matches[2] ) $( $Matches[3] )"
            if($capture -notmatch "PERIODIC_CHECKPOINT_PASS slot=1 frame=$secondFrame crc=([0-9A-F]{8}) rng=([0-9A-F]{8}) counter=(\d+)"){throw "Missing second live checkpoint slot $i"}
            $second+="$( $Matches[1] ) $( $Matches[2] ) $( $Matches[3] )"
            if($CorruptCheckpointSlot -eq $i){
              if($capture -notmatch 'PERIODIC_CHECKPOINT_TEST_CORRUPTED slot=1 frame=240 ok=1' -or $logs[$i] -notmatch 'PRIVATE_LAN_HISTORY_LOCAL_SNAPSHOT_INVALID index=1 checkpoint=240'){throw 'Missing local integrity rejection'}
            }elseif($logs[$i] -match 'PRIVATE_LAN_HISTORY_LOCAL_SNAPSHOT_INVALID'){throw "Unexpected snapshot rejection on slot $i"}
          }
          if(@($first|Select-Object -Unique).Count -ne 1){throw 'First checkpoint not unanimous'}
          $uniqueSecond=@($second|Select-Object -Unique).Count
          if(($Frame -eq 220 -and $uniqueSecond -lt 2) -or ($Frame -eq 260 -and $uniqueSecond -ne 1)){throw "Unexpected second checkpoint groups $uniqueSecond"}
          Write-Host "PERIODIC_CHECKPOINT_SELECTION players=$n selected=$selected first_groups=1 second_groups=$uniqueSecond"
          if($CorruptCheckpointSlot -ge 0){Write-Host "CHECKPOINT_CORRUPTION_REJECTED slot=$CorruptCheckpointSlot chosen=$selected"}
          if($CorruptJournalSlot -ge 0){
            $badFrame=if($CorruptJournalIndex){240}else{120}
            if($logs[$CorruptJournalSlot] -notmatch "PRIVATE_LAN_TEST_JOURNAL_CORRUPTED index=$CorruptJournalIndex checkpoint=$badFrame ok=1" -or
               $logs[$CorruptJournalSlot] -notmatch "PRIVATE_LAN_HISTORY_LOCAL_JOURNAL_INVALID index=$CorruptJournalIndex checkpoint=$badFrame reason=structure_or_digest"){throw 'Missing non-destructive journal rejection'}
            Write-Host "JOURNAL_CORRUPTION_REJECTED slot=$CorruptJournalSlot chosen=$selected"
          }
        }
        $journalHash=(Get-FileHash (Join-Path $run "slot0\$journalName")).Hash
        for($i=0;$i -lt $n;$i++){
          $l=$logs[$i]
          if($l -notmatch 'PRIVATE_LAN_AUTHORITY donor=-1 votes=0' -or
             $l -notmatch "PRIVATE_LAN_ROLLBACK_LOCAL_READY checkpoint=$selected target=$detected frames=$($detected-$selected) commands=$commandCount" -or
             $l -notmatch 'PRIVATE_LAN_RECOVERY_PASS' -or $l -notmatch "FOLLOWUP_COMPLETE frame=$($detected+$FollowFrames)\b" -or
             $l -match 'LIVE_SNAPSHOT_SENT|LIVE_SNAPSHOT_RECEIVED|LIVE_DONOR_SNAPSHOT|PRIVATE_LAN_KICKED|NATIVE_CRC_MISMATCH_AFTER_RESUME'){throw "Slot $i did not resume from historical replay"}
          $expectedResume=if($i){'LIVE_CLIENT_RESUME'}else{'LIVE_HOST_RESUME'}
          if($l -notmatch "$expectedResume frame=$detected\b"){throw "Slot $i not released"}
          if((Get-FileHash (Join-Path $run "slot$i\$journalName")).Hash -ne $journalHash){throw "Slot $i historical journal differed"}
          $trace=@(Get-Content (Join-Path $run "slot$i\checkpoint-frames.txt"))
          if($trace.Count -ne $ref.Count){throw "Slot $i trace length differs"}
          for($j=0;$j -lt $ref.Count;$j++){if($trace[$j] -ne $ref[$j]){throw "Slot $i diverged after rollback at $($detected+$j)"}}
          $fault=Get-Content (Join-Path $run "slot$i\startup-trace.txt") -Raw
          if(($i -lt $n/2) -ne ($fault -match "NATIVE_FAULT_INJECTED frame=$Frame\b")){throw "Unexpected tie fault participation slot $i"}
        }
        Write-Host "LIVE_HISTORICAL_ROLLBACK_PASS players=$n checkpoint=$selected target=$detected matching_frames=$($ref.Count) journal_sha256=$journalHash"
        continue
      }
      if($NoHistoricalCandidate){
        if($logs[$CorruptCheckpointSlot] -notmatch 'PRIVATE_LAN_HISTORY_LOCAL_SNAPSHOT_INVALID index=1 checkpoint=240' -or
           $logs[$CorruptJournalSlot] -notmatch 'PRIVATE_LAN_TEST_JOURNAL_CORRUPTED index=0 checkpoint=120 ok=1' -or
           $logs[$CorruptJournalSlot] -notmatch 'PRIVATE_LAN_HISTORY_LOCAL_JOURNAL_INVALID index=0 checkpoint=120 reason=structure_or_digest'){throw 'Both invalid candidates were not independently rejected'}
        foreach($l in $logs){if($l -match 'PRIVATE_LAN_ROLLBACK_BEGIN|PRIVATE_LAN_ROLLBACK_LOCAL_READY|PRIVATE_LAN_ROLLBACK_ALL_READY'){throw 'Rejected history caused a destructive rollback'}}
        Write-Host "INVALID_HISTORIES_MANUAL_FALLBACK donor=$TieAuthority"
      }
      if($LiveRollback -and $HistoryBadSlot -ge 0){
        foreach($l in $logs){if($l -match 'PRIVATE_LAN_ROLLBACK_BEGIN|PRIVATE_LAN_ROLLBACK_LOCAL_READY|PRIVATE_LAN_ROLLBACK_ALL_READY'){throw 'Unanimous history was not enforced'}}
        Write-Host "HISTORY_DISAGREEMENT_NO_ROLLBACK slot=$HistoryBadSlot"
      }
      if($TieFault){
        if($ExerciseTieDialog -and !$dialogClicked){throw 'Actual tie dialog was not exercised'}
        for($i=0;$i -lt $n;$i++){
          $l=$logs[$i]
          if($l -notmatch 'PRIVATE_LAN_AUTHORITY donor=-1 votes=0'){throw "Slot $i failed to detect no strict majority"}
          $trace=Get-Content (Join-Path $run "slot$i\startup-trace.txt") -Raw
          if(($i -lt $n/2) -ne ($trace -match "NATIVE_FAULT_INJECTED frame=$Frame\b")){throw "Unexpected tie fault participation on slot $i"}
          if($TieAuthority -lt 0){
            if($l -notmatch 'PRIVATE_LAN_RECOVERY_FAILED' -or $l -match 'LIVE_SNAPSHOT_SENT|LIVE_SNAPSHOT_RECEIVED|LIVE_DONOR_SNAPSHOT|LIVE_HOST_RESUME|LIVE_CLIENT_RESUME|PRIVATE_LAN_RECOVERY_PASS|PRIVATE_LAN_MANUAL_AUTHORITY'){throw "Tie did not fail closed on slot $i"}
          }else{
            if($l -notmatch "PRIVATE_LAN_MANUAL_AUTHORITY donor=$TieAuthority votes=$($n/2) total=$n\b" -or $l -match 'PRIVATE_LAN_KICKED|PRIVATE_LAN_KICK_REMOVED'){throw "Slot $i did not accept the same explicit authority without kicking"}
          }
        }
        if($TieAuthority -lt 0){
          if($logs[0] -notmatch 'PRIVATE_LAN_DECISION action=2 target=-1'){throw 'Tie did not commit abort'}
          Write-Host "MAJORITY_TIE_FAIL_CLOSED_PASS players=$n"
          continue
        }
        if($logs[0] -notmatch 'PRIVATE_LAN_DECISION action=0 target=-1'){throw 'Tie did not commit manual retry'}
      }
      if($NormalizeRestore -and $NormalizeRestore -ne 'all'){
          foreach($l in $logs){
              if($l -notmatch "PRIVATE_LAN_CANDIDATE_DECISION round=$($n-1) donor=\d+ action=0" -or
                 $l -notmatch 'PRIVATE_LAN_RECOVERY_FAILED' -or
                 $l -match 'PRIVATE_LAN_NORMALIZED_CONSENSUS|LIVE_HOST_RESUME|LIVE_CLIENT_RESUME|PRIVATE_LAN_ALL_READY|PRIVATE_LAN_RECOVERY_PASS'){
                  throw "Disagreeing restored states did not fail closed: $run"
              }
          }
          if($logs[[int]$NormalizeRestore] -notmatch 'PRIVATE_LAN_RESTORE_NORMALIZED'){throw 'No actual divergent restored state observed'}
          Write-Host "NORMALIZED_RESTORE_DISAGREEMENT_REJECTED players=$n modified_slot=$NormalizeRestore"
          continue
      }
      if($NormalizeRestore -eq 'all'){
          $adopted=$null
          foreach($l in $logs){
              if($l -notmatch 'PRIVATE_LAN_NORMALIZED_CONSENSUS donor=\d+ original=([0-9A-F]{8}) adopted=([0-9A-F]{8}) rng=([0-9A-F]{8}) counter=(\d+)'){throw "Missing normalized consensus: $run"}
              if($Matches[1] -eq $Matches[2]){throw 'Fixture did not really change the restored CRC'}
              $tuple="$($Matches[2])/$($Matches[3])/$($Matches[4])"
              if($null -eq $adopted){$adopted=$tuple}elseif($adopted -ne $tuple){throw 'Adopted states differed'}
          }
          Write-Host "NORMALIZED_RESTORE_CONSENSUS players=$n adopted=$adopted"
      }
      if($FallbackRestoreSlot -ge 0){
          $expectedDonor=if($HostFault){2}else{1}
          foreach($l in $logs){
              if($l -notmatch 'PRIVATE_LAN_ORIGINAL_BACKUP slot=\d+ available=1 stable=1' -or
                 $l -notmatch 'PRIVATE_LAN_CANDIDATE_DECISION round=0 donor=\d+ action=2'){throw "Original backup or alternate decision not verified: $run"}
          }
          if([regex]::Matches($logs[$FallbackRestoreSlot],"TEST_CANDIDATE_VERIFICATION_REJECTED round=0 slot=$FallbackRestoreSlot\b").Count -ne 2){throw "First candidate did not exhaust both local restore attempts: $run"}
          if($RejectAllFallbacks){
              foreach($l in $logs){
                  if($l -notmatch "PRIVATE_LAN_CANDIDATE_DECISION round=$($n-1) donor=\d+ action=0" -or
                     $l -notmatch 'PRIVATE_LAN_RECOVERY_FAILED' -or
                     $l -match 'PRIVATE_LAN_CANDIDATE_COMMITTED|LIVE_HOST_RESUME|LIVE_CLIENT_RESUME|PRIVATE_LAN_ALL_READY|PRIVATE_LAN_RECOVERY_PASS'){
                      throw "Exhausted candidates did not fail closed: $run"
                  }
              }
              Write-Host "ALL_CANDIDATES_REJECTED_PASS players=$n rejected_slot=$FallbackRestoreSlot candidates=$n"
              continue
          }
          foreach($l in $logs){
              if($l -notmatch "PRIVATE_LAN_CANDIDATE_COMMITTED round=1 donor=$expectedDonor\b"){throw "Alternate original donor not committed: $run"}
          }
          if($logs[0] -notmatch "LIVE_DONOR_SNAPSHOT_RECEIVED slot=$expectedDonor .*round=1" -or
             $logs[$expectedDonor] -notmatch "LIVE_DONOR_SNAPSHOT_SENT slot=$expectedDonor .*round=1"){throw "Alternate original backup upload/relay not observed: $run"}
          Write-Host "ALTERNATE_DONOR_VERIFIED rejecting_slot=$FallbackRestoreSlot donor=$expectedDonor peers=$n"
      }
      if($RetryRestore){
          foreach($l in $logs){if($l -notmatch 'TEST_RESTORE_FIRST_VERIFICATION_REJECTED' -or $l -notmatch 'PRIVATE_LAN_RESTORE_RETRY role=(host|guest) attempt=2'){throw "Expected automatic restore retry not observed: $run"}}
          Write-Host "RESTORE_RETRY_VERIFIED peers=$n"
      }
      if($LoadOnlySnapshot){
        $logs|Write-Host
          if($ResaveLoadedSnapshot){foreach($l in $logs){if($l -notmatch 'LOAD_RESAVE code=0'){throw "Restored snapshot was not saved: $run"}}}
          foreach($l in $logs){if($l -notmatch 'LOAD_ONLY_PASS frame='){throw "Saved checkpoint failed load-only probe: $run"}}
          if(@($logs|Select-Object -Unique).Count -ne 1){throw "Load-only checksums differ: $run"}
          if($ExpectedLoadCRC -and ($logs[0] -notmatch "crc=$ExpectedLoadCRC rng=$ExpectedLoadRNG")){throw "Loaded checkpoint differs from authoritative CRC/RNG: $run"}
          Write-Host "LOAD_ONLY_MATCH players=$n ai=$AIPlayers authoritativeVerified=$([bool]$ExpectedLoadCRC)"
          continue
      }
      if($LateToken -and !$WrongToken){
        foreach($l in $logs){
            if($l -notmatch 'PRIVATE_LAN_CRC_HISTORY_BEGIN' -or
               $l -notmatch 'CRC_SAMPLE source=[0-9]+ observed=[0-9]+ first_seen=[0-9]+ expected=[0-9A-F]+ received=[0-9A-F]+ outcome=different'){
                throw "Missing native checksum history for detected divergence: $run"
            }
        }
      }
      if($AIPlayers -and !$KeyFault){
        $audit=Get-Content (Join-Path $run "slot$faultSlot\startup-trace.txt") -Raw
        if($audit -notmatch 'NATIVE_LATE_GAME_AUDIT frame=([0-9]+) objects=([0-9]+)'){throw "Missing active-world audit: $run"}
        Write-Host "ACTIVE_WORLD_AUDIT frame=$($Matches[1]) objects=$($Matches[2]) humans=$n ai=$AIPlayers"
      }
      if($RepeatDecision){
        $fault=Get-Content (Join-Path $run "slot$secondSlot\startup-trace.txt") -Raw
        if($ExerciseHostDialog -and !$dialogClicked){throw "Actual dialog was not exercised"}
        if($fault -notmatch 'NATIVE_REPEAT_FAULT_INJECTED frame=(\d+)'){throw 'Second actual fault missing'}
        $secondFault=[int]$Matches[1]
        $m=[regex]::Matches($logs[0],'NATIVE_CRC_MISMATCH_DETECTED frame=(\d+)')
        $recoveries=if($PostKickFaultSlot){3}else{2}
        if($m.Count -ne $recoveries){throw "Expected $recoveries native mismatch detections, got $($m.Count)"}
        $first=[int]$m[0].Groups[1].Value;$second=[int]$m[1].Groups[1].Value
        if($secondFault -le $first -or $second -le $secondFault -or $second-$first -ge 300){throw 'Second fault not within rapid-repeat window'}
        $action=if($RepeatDecision -eq 'kick'){1}elseif($RepeatDecision -eq 'abort'){2}else{0}
        if($logs[0] -notmatch "PRIVATE_LAN_DECISION action=$action target=.* frame=$second\b"){throw 'Host decision not recorded'}
        if($RepeatDecision -eq 'abort'){
            foreach($l in $logs){
                if($l -notmatch 'PRIVATE_LAN_RECOVERY_FAILED' -or [regex]::Matches($l,'PRIVATE_LAN_RECOVERY_PASS').Count -ne 1){throw 'Abort did not fail closed on every peer'}
            }
            Write-Host "REPEAT_ABORT_PASS players=$n"
            continue
        }
        $expectedMask=(1 -shl $n)-1
        if($RepeatDecision -eq 'kick'){$expectedMask=$expectedMask -bxor (1 -shl $faultSlot)}
        $maskHex='{0:X2}' -f $expectedMask
        $ref=@(Get-Content (Join-Path $run 'slot0\checkpoint-frames.txt'))
        $sha=if($HostFault){
          $expectedAuthority="PRIVATE_LAN_AUTHORITY donor=1 votes=$($n-1) total=$n outlier=0 two_player_fallback=0"
          foreach($l in $logs){if($l -notmatch $expectedAuthority){throw 'Missing majority agreement on guest authority'}}
          if($logs[0] -notmatch 'LIVE_DONOR_SNAPSHOT_RECEIVED slot=1' -or $logs[1] -notmatch 'LIVE_DONOR_SNAPSHOT_SENT slot=1'){throw 'Guest snapshot upload/relay not verified'}
          $donorSha=(Get-FileHash (Join-Path $run 'slot1\Save\resync-donor.sav')).Hash
          if((Get-FileHash (Join-Path $run 'slot0\resync-received.sav')).Hash -ne $donorSha){throw 'Host did not receive donor snapshot'}
          $donorSha
        }else{(Get-FileHash (Join-Path $run 'slot0\Save\resync-host.sav')).Hash}
        $compareStart=$second
        if($PostKickFaultSlot){
          $compareStart=[int]$m[2].Groups[1].Value
          $thirdFault=(Get-Content (Join-Path $run "slot$PostKickFaultSlot\startup-trace.txt") -Raw)
          if($thirdFault -notmatch 'NATIVE_POST_KICK_FAULT_INJECTED frame=(\d+)'){throw 'Third actual fault not recorded'}
          $thirdFaultFrame=[int]$Matches[1]
          if($thirdFaultFrame -le $second+300 -or $compareStart -le $thirdFaultFrame){throw 'Third mismatch did not occur after the kick cooldown'}
          if($logs[0] -notmatch "PRIVATE_LAN_DECISION action=0 target=-1 old_mask=$maskHex new_mask=$maskHex frame=$compareStart\b"){throw 'Third recovery did not use reduced roster'}
        }
        $post=@($ref|Where-Object {[int]($_.Split(' ')[0]) -ge $compareStart})
        if($post.Count -lt 301){throw "Fewer than 301 post-decision frames: $($post.Count)"}
        for($i=0;$i -lt $n;$i++){
            $l=$logs[$i]
            if($RepeatDecision -eq 'kick' -and $i -eq $faultSlot){
                if($l -notmatch "PRIVATE_LAN_KICKED slot=$faultSlot frame=$second mask=$maskHex" -or
                    $l -notmatch 'PRIVATE_LAN_REMOVED_BY_HOST' -or [regex]::Matches($l,'LIVE_CLIENT_RESUME').Count -ne 1 -or
                    [regex]::Matches($l,'LIVE_SNAPSHOT_RECEIVED').Count -ne 1){throw 'Removed peer did not exit before the second snapshot'}
                continue
            }
            if([regex]::Matches($l,'PRIVATE_LAN_RECOVERY_PASS').Count -ne $recoveries -or $l -notmatch 'FOLLOWUP_COMPLETE'){throw "Survivor $i did not resume twice"}
            if($RepeatDecision -eq 'kick' -and ($l -notmatch "PRIVATE_LAN_KICK_REMOVED slot=$faultSlot mask=$maskHex" -or
                $l -notmatch 'PRIVATE_LAN_KICK_RESUME')){throw "Survivor $i missing synchronized kick"}
            if($RepeatDecision -eq 'kick'){
                $audit=Get-Content (Join-Path $run "slot$i\startup-trace.txt") -Raw
                if($audit -notmatch "NATIVE_KICK_AUDIT frame=\d+ slot=$faultSlot dead=1 connected=0"){throw "Slot $i did not verify defeated/disconnected player"}
            }
            if($i){
                if((Get-FileHash (Join-Path $run "slot$i\resync-received.sav")).Hash -ne $sha){throw "Survivor $i received a different second snapshot"}
                $trace=@(Get-Content (Join-Path $run "slot$i\checkpoint-frames.txt")|Where-Object {[int]($_.Split(' ')[0]) -ge $compareStart})
                if($trace.Count -ne $post.Count){throw "Survivor $i post-decision trace length differs"}
                for($f=0;$f -lt $post.Count;$f++){if($trace[$f] -ne $post[$f]){throw "Survivor $i diverged: host=$($post[$f]) peer=$($trace[$f])"}}
            }
        }
        Write-Host "REPEAT_$($RepeatDecision.ToUpperInvariant())_PASS players=$n target=$faultSlot mask=$maskHex post_decision_matching_frames=$($post.Count) frames=$compareStart-$($compareStart+$post.Count-1) recoveries=$recoveries"
        continue
      }
      if($WrongToken){
        foreach($l in $logs){if($l -notmatch 'PRIVATE_LAN_RECOVERY_FAILED' -or $l -match 'LIVE_SNAPSHOT_SENT|LIVE_SNAPSHOT_RECEIVED|LIVE_HOST_RESUME|LIVE_CLIENT_RESUME'){throw 'Failed closed authentication check did not pass.'}}
        Write-Host "MULTI_AUTH_REJECTION_PASS players=$n"
        continue
      }
      $h=$logs[0]
      if($h -notmatch 'NATIVE_CRC_MISMATCH_DETECTED frame=(\d+)'){throw 'Missing host native detection'}
      $detected=[int]$Matches[1]
      if($detected -le $Frame){throw 'Mismatch preceded fault'}
      if($h -notmatch "PRIVATE_LAN_ALL_AUTHENTICATED peers=$($n-1)\b" -or $h -notmatch "PRIVATE_LAN_ALL_READY peers=$($n-1) frame=$detected\b"){throw 'Missing authenticated multi-peer barrier'}
      $fault=Get-Content (Join-Path $run "slot$faultSlot\startup-trace.txt") -Raw
      if($KeyFault){
        if(!$keySent -or $fault -notmatch 'NATIVE_FAULT_INJECTED frame=(\d+).*source=F8'){throw 'Missing F8 fault trace'}
        if([int]$Matches[1] -ge $detected){throw 'F8 fault did not precede native mismatch'}
      }elseif($fault -notmatch "NATIVE_FAULT_INJECTED frame=$Frame\b"){throw 'Missing deliberate fault'}
      $ref=@(Get-Content (Join-Path $run 'slot0\checkpoint-frames.txt'))
      $sha=if($FallbackRestoreSlot -ge 0){
          $alternateSha=(Get-FileHash (Join-Path $run "slot$expectedDonor\Save\resync-donor.sav")).Hash
          if((Get-FileHash (Join-Path $run 'slot0\resync-received.sav')).Hash -ne $alternateSha){throw 'Coordinator did not load exact alternate original snapshot'}
          $alternateSha
      }elseif($TieAuthority -gt 0){
          if($logs[0] -notmatch "LIVE_DONOR_SNAPSHOT_RECEIVED slot=$TieAuthority\b" -or $logs[$TieAuthority] -notmatch "LIVE_DONOR_SNAPSHOT_SENT slot=$TieAuthority\b"){throw 'Selected tie donor upload/relay not verified'}
          $donorSha=(Get-FileHash (Join-Path $run "slot$TieAuthority\Save\resync-donor.sav")).Hash
          if((Get-FileHash (Join-Path $run 'slot0\resync-received.sav')).Hash -ne $donorSha){throw 'Coordinator did not receive selected tie snapshot'}
          $donorSha
        }elseif($HostFault){
          $expectedAuthority="PRIVATE_LAN_AUTHORITY donor=1 votes=$($n-1) total=$n outlier=0 two_player_fallback=0"
          foreach($l in $logs){if($l -notmatch $expectedAuthority){throw 'Missing majority agreement on guest authority'}}
          if($logs[0] -notmatch 'LIVE_DONOR_SNAPSHOT_RECEIVED slot=1' -or $logs[1] -notmatch 'LIVE_DONOR_SNAPSHOT_SENT slot=1'){throw 'Guest snapshot upload/relay not verified'}
          $donorSha=(Get-FileHash (Join-Path $run 'slot1\Save\resync-donor.sav')).Hash
          if((Get-FileHash (Join-Path $run 'slot0\resync-received.sav')).Hash -ne $donorSha){throw 'Host did not receive donor snapshot'}
          $donorSha
        }else{(Get-FileHash (Join-Path $run 'slot0\Save\resync-host.sav')).Hash}
      if($ref.Count -ne $FollowFrames+1){throw 'Incomplete host trace'}
      for($i=0;$i -lt $n;$i++){
        $l=$logs[$i]
        if($l -notmatch "NATIVE_CRC_MISMATCH_DETECTED frame=$detected\b" -or $l -notmatch 'PRIVATE_LAN_RECOVERY_PASS' -or $l -match 'NATIVE_CRC_MISMATCH_AFTER_RESUME' -or $l -notmatch "FOLLOWUP_COMPLETE frame=$($detected+$FollowFrames)\b"){throw "Slot $i failed recovery/followup"}
        if($SplitCRC -and (Get-Content (Join-Path $run "slot$i\startup-trace.txt") -Raw) -notmatch 'CRC_SAMPLE_SPLIT'){throw "Slot $i did not demonstrate split CRC command lists"}
        if($i){
          if($l -notmatch "LIVE_NETWORK_PRESERVED local_slot=$i\b" -or $l -notmatch 'LIVE_CLIENT_RESUME'){throw "Slot $i network not preserved"}
          if((Get-FileHash (Join-Path $run "slot$i\resync-received.sav")).Hash -ne $sha){throw "Slot $i snapshot mismatch"}
          $trace=@(Get-Content (Join-Path $run "slot$i\checkpoint-frames.txt"))
          if($trace.Count -ne $ref.Count){throw "Slot $i trace length differs"}
          for($f=0;$f -lt $ref.Count;$f++){if($trace[$f] -ne $ref[$f]){throw "Slot $i diverged at $($detected+$f): host=$($ref[$f]), peer=$($trace[$f])"}}
        }
        $dumps=@(Get-ChildItem (Join-Path $run "slot$i\CrashDumps") -File -ErrorAction SilentlyContinue)
        if($Graphical -and $dumps.Count){throw "Slot $i created graphical crash dump"}
      }
      if($TieFault){Write-Host "MAJORITY_MANUAL_TIE_PASS players=$n donor=$TieAuthority matching_frames=$($ref.Count)"}
      if($FreshResumeCheckpoint){
        $resumeHash=$null
        for($i=0;$i -lt $n;$i++){
          $status=Get-Content "$run\slot$i\private-fresh-resume.txt" -Raw
          if($status -notmatch "FRESH_RESUME_PASS preflight=1 load=0 state=1 network=1 barrier=1 frame=$resumeFrame\b"){throw "Fresh resume state failed slot=$i"}
          $tracePath="$run\slot$i\private-fresh-resume-frames.txt"
          $trace=@(Get-Content $tracePath)
          if($trace.Count -ne 301 -or $trace[0] -notmatch "^$resumeFrame " -or $trace[-1] -notmatch "^$($resumeFrame+300) "){throw "Incomplete fresh-resume trace slot=$i"}
          $hash=(Get-FileHash $tracePath -Algorithm SHA256).Hash
          if($i -eq 0){$resumeHash=$hash}elseif($hash -ne $resumeHash){throw "Fresh resume trace divergence slot=$i"}
        }
        if($CompareSavedContinuation -and (Get-FileHash $savedTrace -Algorithm SHA256).Hash -ne $resumeHash){throw 'Fresh-resume trace differs from original uninterrupted match'}
        Write-Host "FRESH_RESUME_PASS players=$n frames=$resumeFrame-$($resumeFrame+300) matching_frames=301 sha256=$resumeHash source_equivalence=$CompareSavedContinuation"
      }
      if($ReconnectStallSeconds){if(!$stallCompleted){throw 'Reconnect stall was not exercised'};Write-Host "RECONNECT_STALL_PASS seconds=$ReconnectStallSeconds players=$n matching_frames=$($ref.Count)"}
      if($DiagnosticsExportFrame){
        for($i=0;$i -lt $n;$i++){
          $diagnostics=@(Get-ChildItem "$run\slot$i" -File -Filter 'private-network-diagnostics-*.txt')
          if($diagnostics.Count -ne 1){throw "Missing or duplicate match diagnostics slot=$i"}
          $samples=@(Get-Content $diagnostics[0].FullName|Where-Object {$_ -match ' frame=\d+ sample_ms=\d+ sim_fps='})
          if(!$samples.Count -or !($samples -match 'draw_fps=\d+\.\d+ router=\d local=\d ack_ms=')){throw "Missing sampled metrics slot=$i"}
          $exports=@(Get-ChildItem "$run\slot$i\Save" -File -Filter 'private-match-checkpoint-*.sav')
          if($i -ne 0){
            if($exports.Count){throw "Unexpected noncoordinator checkpoint slot=$i"}
          }else{
            if($exports.Count -ne 1){throw 'Expected exactly one coordinator checkpoint'}
            $meta=Get-Content ($exports[0].FullName+'.txt') -Raw
            $digest=(Get-FileHash $exports[0].FullName -Algorithm SHA256).Hash
            if($meta -notmatch '(?m)^type=LOCAL_PEER_CHECKPOINT_ONLY\r?$' -or $meta -notmatch "(?m)^sha256=$digest\r?$" -or $meta -notmatch "(?m)^bytes=$($exports[0].Length)\r?$"){throw 'Checkpoint metadata or SHA-256 disagrees'}
            if((Get-Content "$run\slot0\private-manual-checkpoints.txt" -Raw) -notmatch 'MANUAL_CHECKPOINT_PASS'){throw 'Checkpoint export was not confirmed'}
            Write-Host "DIAGNOSTICS_CHECKPOINT_PASS bytes=$($exports[0].Length) sha256=$digest"
          }
        }
      }
      if($TintRestoreTest){
        $fixture=@{}
        foreach($line in Get-Content "$run\slot0\checkpoint-result.txt"){
          if($line -match '^TINT_FIXTURE object=(\d+) mode=(\d+) pending=(\d+) tint=(\d+)$'){
            $fixture[[int]$Matches[2]]=[int]$Matches[1]
          }
        }
        if($fixture.Count -ne 3){throw 'Tint restore fixture missing'}
        for($i=0;$i -lt $n;$i++){
          $restored=Get-Content "$run\slot$i\private-tint-restore-test.txt" -Raw
          $follow=Get-Content "$run\slot$i\checkpoint-result.txt" -Raw
          if($restored -notmatch "(?m)^object=$($fixture[0]) disabled=0 tint=0 pending=0 effective=1\r?$"){throw "Stale disabled status tint was not released slot=$i"}
          if($restored -notmatch "(?m)^object=$($fixture[1]) disabled=0 tint=1 pending=1 effective=1\r?$"){throw "Active status tint was lost slot=$i"}
          if($restored -notmatch "(?m)^object=$($fixture[2]) disabled=0 tint=0 pending=0 effective=1\r?$"){throw "Finite tint flash was lost slot=$i"}
          if($follow -notmatch "(?m)^TINT_FOLLOWUP object=$($fixture[0]) disabled=0 flag=0 pending=0 effective=0 color=0\.000,0\.000,0\.000\r?$"){throw "Stale disabled tint did not disappear slot=$i"}
        }
        Write-Host "TINT_RESTORE_PASS players=$n stale=$($fixture[0]) active_status=$($fixture[1]) finite_flash=$($fixture[2])"
      }
      Write-Host "MULTI_RECOVERY_PASS players=$n matching_frames=$($ref.Count) frames=$detected-$($detected+$FollowFrames) identical_snapshot_sha256=$sha"
    }finally{
        foreach($p in $procs){
          try{if(!$p.HasExited){Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue};if(!$p.WaitForExit(15000)){Write-Warning "Test process $($p.Id) did not exit"}}
          finally{$p.Dispose()}
        }
    }
  }
}finally{foreach($v in $envVars){[Environment]::SetEnvironmentVariable($v,$saved[$v],'Process')}}
