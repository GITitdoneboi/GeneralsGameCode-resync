param(
    [ValidateRange(1,2147483647)][uint32]$Frame=120,
    [ValidateRange(1,10000)][uint32]$FollowFrames=300,
    [string]$Map='Maps\MD_USA01\MD_USA01.map',
    [uint32]$TraceFrame=0, [switch]$Lan, [switch]$Baseline, [switch]$Auto, [switch]$FaultPlayer, [switch]$PrivateTransport, [switch]$WrongToken, [switch]$Graphical
)
$ErrorActionPreference='Stop'
if($Auto -and (!$Lan -or $Baseline)){throw '-Auto requires -Lan without -Baseline.'}
if($FaultPlayer -and !$Auto){throw '-FaultPlayer requires -Auto.'}
if($PrivateTransport -and !$Auto){throw '-PrivateTransport requires -Auto.'}
if($Graphical -and !$PrivateTransport){throw '-Graphical requires -PrivateTransport.'}
if($WrongToken -and !$PrivateTransport){throw '-WrongToken requires -PrivateTransport.'}
if($Lan -and !$PSBoundParameters.ContainsKey('Map')){$Map='Maps\Tournament Desert\Tournament Desert.map'}
$root=Split-Path $PSScriptRoot -Parent
$runtime=if($Graphical){Join-Path $root 'build\graphical-runtime'}else{Join-Path $root 'build\runtime'}
$binary=Join-Path $root 'build\resync\GeneralsMD\generalszh.exe'
if(!(Test-Path $binary)){throw 'Build the experimental engine first.'}
if(!(Test-Path (Join-Path $runtime 'INIZH.big'))){throw 'Stage your owned game data in build\runtime first.'}
$guard=Join-Path $runtime 'd3dx8d.dll'
if($Graphical){
    if(!(Test-Path $guard) -or [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($guard)).Contains('Unexpected D3DX call')){throw 'Graphical test requires genuine SDK runtime, not the headless guard.'}
}elseif(!(Test-Path $guard)){
    & 'C:\msys64\mingw32\bin\gcc.exe' -shared -O2 -o $guard (Join-Path $PSScriptRoot 'checkpoint-headless-dx8-guard.c')
    if($LASTEXITCODE -ne 0){throw 'Could not build headless guard.'}
}
Copy-Item 'C:\msys64\mingw32\bin\libwinpthread-1.dll' $runtime -Force
$exe=Join-Path $runtime 'generalszh-resync.exe'
Copy-Item $binary $exe -Force

$run=Join-Path $root ('build\live-resync-tests\'+(Get-Date -Format 'yyyyMMdd-HHmmss')+'-'+[Guid]::NewGuid().ToString('N').Substring(0,8))
$hostDir=Join-Path $run 'host'; $clientDir=Join-Path $run 'client'
New-Item -ItemType Directory -Path (Join-Path $hostDir 'Save'),(Join-Path $clientDir 'Save') -Force|Out-Null
$token=[Guid]::NewGuid().ToString('N')
$listener=[Net.Sockets.TcpListener]::new([Net.IPAddress]::Loopback,0)
$listener.Start()
$port=$listener.LocalEndpoint.Port
$listener.Stop()
$vars=@('GENERALS_RESYNC_TEST_FRAME','GENERALS_RESYNC_TEST_USERDATA','GENERALS_RESYNC_TEST_MAP','GENERALS_RESYNC_TEST_FOLLOW','GENERALS_RESYNC_TEST_BASELINE','GENERALS_RESYNC_TEST_TRACE_FRAME','GENERALS_RESYNC_TEST_PEER_ROLE','GENERALS_RESYNC_TEST_PEER_PORT','GENERALS_RESYNC_TEST_PEER_TOKEN','GENERALS_RESYNC_TEST_LAN','GENERALS_RESYNC_TEST_AUTO','GENERALS_RESYNC_TEST_FAULT_PLAYER','GENERALS_RESYNC_PRIVATE_TOKEN','GENERALS_RESYNC_PRIVATE_PORT','GENERALS_RESYNC_TEST_GRAPHICAL','PATH')
$old=@{}
foreach($v in $vars){$old[$v]=[Environment]::GetEnvironmentVariable($v,'Process')}
$env:GENERALS_RESYNC_TEST_GRAPHICAL=if($Graphical){'1'}else{$null}
$gameArguments=if($Graphical){'-win -novideo -noshellmap -useCwd'}else{'-headless -useCwd'}
$env:GENERALS_RESYNC_TEST_FRAME="$Frame"
$env:GENERALS_RESYNC_TEST_MAP=$Map
$env:GENERALS_RESYNC_TEST_FOLLOW="$FollowFrames"
$env:GENERALS_RESYNC_TEST_BASELINE=if($Baseline){'1'}else{$null}
$env:GENERALS_RESYNC_TEST_LAN=if($Lan){'1'}else{$null}
$env:GENERALS_RESYNC_TEST_AUTO=if($Auto){'1'}else{$null}
$env:GENERALS_RESYNC_TEST_FAULT_PLAYER=if($FaultPlayer){'1'}else{$null}
$env:GENERALS_RESYNC_TEST_TRACE_FRAME="$TraceFrame"
$env:GENERALS_RESYNC_TEST_PEER_PORT="$port"
$env:GENERALS_RESYNC_TEST_PEER_TOKEN=$token
$env:GENERALS_RESYNC_PRIVATE_TOKEN=if($PrivateTransport){$token}else{$null}
$env:GENERALS_RESYNC_PRIVATE_PORT=if($PrivateTransport){"$port"}else{$null}
$env:PATH='C:\msys64\mingw32\bin;'+$env:PATH
$hostProc=$null;$clientProc=$null
try{
    Write-Host "Live recovery results: $run"
    $env:GENERALS_RESYNC_TEST_PEER_ROLE='host'
    $env:GENERALS_RESYNC_TEST_USERDATA=$hostDir
    $hostProc=Start-Process $exe -WorkingDirectory $runtime -ArgumentList $gameArguments -PassThru -RedirectStandardOutput (Join-Path $hostDir 'stdout.txt') -RedirectStandardError (Join-Path $hostDir 'stderr.txt')
    $env:GENERALS_RESYNC_TEST_PEER_ROLE='client'
    if($WrongToken){$env:GENERALS_RESYNC_PRIVATE_TOKEN=[Guid]::NewGuid().ToString('N')}
    $env:GENERALS_RESYNC_TEST_USERDATA=$clientDir
    $clientProc=Start-Process $exe -WorkingDirectory $runtime -ArgumentList $gameArguments -PassThru -RedirectStandardOutput (Join-Path $clientDir 'stdout.txt') -RedirectStandardError (Join-Path $clientDir 'stderr.txt')
    Write-Host "Two independent engines started: host PID $($hostProc.Id); client PID $($clientProc.Id); loopback port $port"
    $timeout=[Math]::Max(180000,($FollowFrames+120)*100)
    $timer=[Diagnostics.Stopwatch]::StartNew()
    while(!$hostProc.HasExited -or !$clientProc.HasExited){
        if($timer.ElapsedMilliseconds -gt $timeout){throw 'Live recovery timed out.'}
        Start-Sleep -Milliseconds 250
    }
    foreach($role in 'host','client'){
        $dir=Join-Path $run $role
        $result=Join-Path $dir 'checkpoint-result.txt'
        if(!(Test-Path $result)){throw "$role never reached checkpoint."}
        Write-Host "$role result:"
        Get-Content $result | ForEach-Object {Write-Host $_}
    }
    $h=Get-Content (Join-Path $hostDir 'checkpoint-result.txt') -Raw
    $c=Get-Content (Join-Path $clientDir 'checkpoint-result.txt') -Raw
    if($WrongToken){
        if($h -notmatch 'LIVE_RECOVERY_FAILED' -or $c -notmatch 'LIVE_RECOVERY_FAILED' -or
           $h -match 'LIVE_SNAPSHOT_SENT|LIVE_RECOVERY_PASS' -or $c -match 'LIVE_SNAPSHOT_RECEIVED|LIVE_RECOVERY_PASS' -or
           (Test-Path (Join-Path $clientDir 'resync-received.sav'))){throw 'Unauthenticated snapshot transfer was not rejected.'}
        Write-Host 'AUTH_REJECTION_PASS: different session keys refused before snapshot transfer.'
        exit 0
    }
    if($Auto){
        if($h -notmatch 'NATIVE_CRC_MISMATCH_DETECTED frame=(\d+)'){throw 'Host did not detect native mismatch.'}
        $detected=[uint32]$Matches[1]
        if($c -notmatch "NATIVE_CRC_MISMATCH_DETECTED frame=$detected\b"){throw 'Client did not detect native mismatch at same frame.'}
        if($detected -le $Frame){throw 'Native detection must follow the injected fault.'}
        if((Get-Content (Join-Path $clientDir 'startup-trace.txt') -Raw) -notmatch "NATIVE_FAULT_INJECTED frame=$Frame\b"){throw 'No fault injection evidence.'}
        if($h -match 'NATIVE_CRC_MISMATCH_AFTER_RESUME' -or $c -match 'NATIVE_CRC_MISMATCH_AFTER_RESUME'){throw 'Native mismatch recurred after recovery.'}
        $Frame=$detected
    }
    if($Lan -and !$Baseline -and $c -notmatch 'LIVE_NETWORK_PRESERVED local_slot=1'){throw 'Client connection not preserved.'}
    if(!$Baseline -and ($h -notmatch 'LIVE_MISMATCH_CONFIRMED' -or $c -notmatch 'LIVE_MISMATCH_INJECTED' -or
       $h -notmatch 'LIVE_HOST_RESUME' -or $c -notmatch 'LIVE_CLIENT_RESUME' -or
       $h -notmatch 'LIVE_RECOVERY_PASS' -or $c -notmatch 'LIVE_RECOVERY_PASS' -or
       $h -notmatch "FOLLOWUP_COMPLETE frame=$($Frame+$FollowFrames)" -or
       $c -notmatch "FOLLOWUP_COMPLETE frame=$($Frame+$FollowFrames)")){
        throw 'Recovery handshake or follow-up failed.'
    }
    if(!$Baseline){
    $source=Join-Path $hostDir 'Save\resync-host.sav'
    $received=Join-Path $clientDir 'resync-received.sav'
    $sha1=(Get-FileHash $source -Algorithm SHA256).Hash
    $sha2=(Get-FileHash $received -Algorithm SHA256).Hash
    if($sha1 -ne $sha2){throw 'Host and received snapshot bytes differ.'}
    }
    else {if($h -notmatch 'BASELINE_READY' -or $c -notmatch 'BASELINE_READY'){throw 'LAN baseline failed.'}}
    $a=@(Get-Content (Join-Path $hostDir 'checkpoint-frames.txt'))
    $b=@(Get-Content (Join-Path $clientDir 'checkpoint-frames.txt'))
    $expected=[int]$FollowFrames+1
    if($a.Count -ne $expected -or $b.Count -ne $expected){throw 'Incomplete follow-up trace.'}
    for($i=0;$i -lt $expected;$i++){
        if($a[$i] -ne $b[$i]){
            Write-Host "LIVE_CONSISTENCY_DIVERGED at frame $($Frame+$i)"
            Write-Host "Host: $($a[$i])"
            Write-Host "Client: $($b[$i])"
            exit 2
        }
    }
    Write-Host "LIVE_CONSISTENCY_PASS: $expected identical frame and RNG checksums, frames $Frame-$($Frame+$FollowFrames)."
    if(!$Baseline){Write-Host "Snapshot SHA256: $sha1"}
    exit 0
} finally {
    foreach($process in @($hostProc,$clientProc)){if($process -and !$process.HasExited){Stop-Process -Id $process.Id -Force}}
    foreach($v in $vars){[Environment]::SetEnvironmentVariable($v,$old[$v],'Process')}
}