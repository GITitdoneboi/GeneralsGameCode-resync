[CmdletBinding()]
param(
  [ValidateRange(2,8)][int[]]$Players=@(3,4,5,6,7,8),
  [ValidateRange(1,10000)][int]$FollowFrames=300,
  [ValidateRange(1,100000)][int]$Frame=120,
  [string]$Map='Maps\Twilight Flame\Twilight Flame.map',
  [switch]$Graphical,[switch]$FaultPlayer,[switch]$WrongToken,[switch]$KeyFault,[switch]$LateToken,[switch]$SplitCRC
)
$ErrorActionPreference='Stop'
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
$binary=Join-Path $root 'build\resync\GeneralsMD\generalszh.exe'
$exe=Join-Path $runtime 'generalszh-multi-test.exe'
Copy-Item $binary $exe -Force
Copy-Item C:\msys64\mingw32\bin\libwinpthread-1.dll $runtime -Force
$dx=Join-Path $runtime 'd3dx8d.dll'
if(!(Test-Path $dx)){throw 'Stage the correct SDK or headless guard first.'}
$guard=[Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($dx)).Contains('Unexpected D3DX call')
if($Graphical -eq $guard){throw 'Incorrect graphics dependency for selected test mode.'}
$argsList=if($Graphical){'-win -novideo -noshellmap -useCwd'}else{'-headless -useCwd'}
$envVars=@('GENERALS_RESYNC_TEST_FRAME','GENERALS_RESYNC_TEST_MAP','GENERALS_RESYNC_TEST_FOLLOW','GENERALS_RESYNC_TEST_LAN','GENERALS_RESYNC_TEST_AUTO','GENERALS_RESYNC_TEST_FAULT_PLAYER','GENERALS_RESYNC_TEST_GRAPHICAL','GENERALS_RESYNC_TEST_PLAYERS','GENERALS_RESYNC_TEST_SLOT','GENERALS_RESYNC_TEST_FAULT_SLOT','GENERALS_RESYNC_TEST_PEER_ROLE','GENERALS_RESYNC_TEST_PEER_PORT','GENERALS_RESYNC_TEST_PEER_TOKEN','GENERALS_RESYNC_TEST_USERDATA','GENERALS_RESYNC_PRIVATE_TOKEN','GENERALS_RESYNC_PRIVATE_PORT','GENERALS_RESYNC_TEST_KEYFAULT','GENERALS_RESYNC_TEST_LATE_TOKEN','GENERALS_RESYNC_TEST_PRODUCTION_XFER','GENERALS_RESYNC_TEST_SPLIT_CRC')
$saved=@{};foreach($v in $envVars){$saved[$v]=[Environment]::GetEnvironmentVariable($v,'Process')}
try{
  foreach($n in $Players){
    $run=Join-Path $root ('build\multi-resync-tests\'+(Get-Date -Format 'yyyyMMdd-HHmmss')+"-$n-"+[Guid]::NewGuid().ToString('N').Substring(0,8))
    $listener=[Net.Sockets.TcpListener]::new([Net.IPAddress]::Loopback,0);$listener.Start();$port=$listener.LocalEndpoint.Port;$listener.Stop()
    $token=[Guid]::NewGuid().ToString('N')
    $env:GENERALS_RESYNC_TEST_FRAME="$Frame"
    $env:GENERALS_RESYNC_TEST_FOLLOW="$FollowFrames"
    $env:GENERALS_RESYNC_TEST_MAP=$Map
    $env:GENERALS_RESYNC_TEST_LAN='1'
    $env:GENERALS_RESYNC_TEST_SPLIT_CRC=if($SplitCRC){'1'}else{$null}
    $env:GENERALS_RESYNC_TEST_AUTO='1'
    $env:GENERALS_RESYNC_TEST_GRAPHICAL=if($Graphical){'1'}else{$null}
    $env:GENERALS_RESYNC_TEST_KEYFAULT=if($KeyFault){'1'}else{$null}
    $env:GENERALS_RESYNC_TEST_PRODUCTION_XFER=if($LateToken){'1'}else{$null}
    $env:GENERALS_RESYNC_TEST_FAULT_PLAYER=if($FaultPlayer){'1'}else{$null}
    $env:GENERALS_RESYNC_TEST_PLAYERS="$n"
    $env:GENERALS_RESYNC_TEST_FAULT_SLOT="$($n-1)"
    $env:GENERALS_RESYNC_TEST_PEER_PORT="$port"
    $env:GENERALS_RESYNC_TEST_PEER_TOKEN=$token
    $env:GENERALS_RESYNC_PRIVATE_PORT="$port"
    $procs=@()
    Write-Host "Starting $n independent peers, fault slot $($n-1), graphical=$Graphical, logs=$run"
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
        $procs+=Start-Process $exe -WorkingDirectory $runtime -ArgumentList $argsList -PassThru -RedirectStandardOutput (Join-Path $dir 'stdout.txt') -RedirectStandardError (Join-Path $dir 'stderr.txt')
      }
      $timer=[Diagnostics.Stopwatch]::StartNew()
      $keySent=$false
      while(@($procs|Where-Object {!$_.HasExited}).Count){
        if($KeyFault -and !$keySent){
          $target=$procs[$n-1];$target.Refresh()
          $traceFile=Join-Path $run "slot$($n-1)\startup-trace.txt"
          if($target.MainWindowHandle -ne 0 -and (Test-Path $traceFile)){
            $line=(Get-Content $traceFile -Tail 5 | Where-Object {$_ -match 'frame=(\d+) inGame=1'} | Select-Object -Last 1)
            if($line -match 'frame=(\d+) inGame=1' -and [int]$Matches[1] -ge $Frame){
              if(![RecoveryKeyTest]::PostMessage($target.MainWindowHandle,0x100,[UIntPtr]::new([uint32]0x77),[IntPtr]::new([int]1))){throw 'F8 WM_KEYDOWN delivery failed'}
              [RecoveryKeyTest]::PostMessage($target.MainWindowHandle,0x101,[UIntPtr]::new([uint32]0x77),[IntPtr]::new([int]1))|Out-Null
              $keySent=$true;Write-Host "F8 posted to graphical client slot $($n-1)"
            }
          }
        }
        if($timer.Elapsed.TotalSeconds -gt 240){throw 'Multi-peer timeout.'}
        Start-Sleep -Milliseconds 250
      }
      $logs=@()
      for($i=0;$i -lt $n;$i++){
        $result=Join-Path $run "slot$i\checkpoint-result.txt"
        if(!(Test-Path $result)){throw "Slot $i never reached native mismatch; logs $run"}
        $logs+=Get-Content $result -Raw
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
      $fault=Get-Content (Join-Path $run "slot$($n-1)\startup-trace.txt") -Raw
      if($KeyFault){
        if(!$keySent -or $fault -notmatch 'NATIVE_FAULT_INJECTED frame=(\d+).*source=F8'){throw 'Missing F8 fault trace'}
        if([int]$Matches[1] -ge $detected){throw 'F8 fault did not precede native mismatch'}
      }elseif($fault -notmatch "NATIVE_FAULT_INJECTED frame=$Frame\b"){throw 'Missing deliberate fault'}
      $ref=@(Get-Content (Join-Path $run 'slot0\checkpoint-frames.txt'))
      $sha=(Get-FileHash (Join-Path $run 'slot0\Save\resync-host.sav')).Hash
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
      Write-Host "MULTI_RECOVERY_PASS players=$n matching_frames=$($ref.Count) frames=$detected-$($detected+$FollowFrames) identical_snapshot_sha256=$sha"
    }finally{foreach($p in $procs){if(!$p.HasExited){Stop-Process -Id $p.Id -Force}}}
  }
}finally{foreach($v in $envVars){[Environment]::SetEnvironmentVariable($v,$saved[$v],'Process')}}
