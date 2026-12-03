[CmdletBinding()]
param(
 [Parameter(Mandatory=$true)][string]$Binary,
 [Parameter(Mandatory=$true)][string]$Runtime,
 [ValidateSet('Export','Verify','MissingGuest','TamperedGuest','MetadataConflict','WrongRoster','WrongSetup')][string]$Mode='Export',
 [string]$Checkpoint,
 [ValidateRange(2,8)][int]$Players=3,
 [ValidateRange(60,300)][int]$TimeoutSeconds=120
)
$ErrorActionPreference='Stop'
$Binary=(Resolve-Path -LiteralPath $Binary).Path
$Runtime=(Resolve-Path -LiteralPath $Runtime).Path
if($Runtime -notlike '*\build\*' -or $Binary -notlike '*\build\*'){throw 'Only isolated build/runtime paths are allowed'}
if($Mode -ne 'Export'){
 $Checkpoint=(Resolve-Path -LiteralPath $Checkpoint).Path
 if(!(Test-Path -LiteralPath ($Checkpoint+'.txt'))){throw 'Checkpoint metadata missing'}
}
$root=Split-Path $PSScriptRoot -Parent
$run=Join-Path $root ('build\resume-lobby-tests\'+(Get-Date -Format 'yyyyMMdd-HHmmss')+"-$Mode-"+[guid]::NewGuid().ToString('N').Substring(0,8))
New-Item -ItemType Directory $run -Force|Out-Null
$exe=Join-Path $Runtime ('generalszh-resume-lobby-'+[guid]::NewGuid().ToString('N').Substring(0,8)+'.exe')
Copy-Item -LiteralPath $Binary $exe
if((Get-FileHash $Binary).Hash -ne (Get-FileHash $exe).Hash){throw 'Fixture executable mismatch'}
$vars=@('GENERALS_RESYNC_TEST_AUTO_LOBBY_KEY','GENERALS_RESYNC_TEST_AUTO_LOBBY_OPTOUT_SLOT','GENERALS_RESYNC_TEST_COMPAT_LOBBY','GENERALS_RESYNC_TEST_GUI_PLAY','GENERALS_RESYNC_TEST_GRAPHICAL','GENERALS_RESYNC_TEST_PLAYERS','GENERALS_RESYNC_PRIVATE_TOKEN','GENERALS_RESYNC_TEST_USERDATA','GENERALS_RESYNC_TEST_SLOT','GENERALS_RESYNC_TEST_PEER_ROLE','GENERALS_RESYNC_TEST_AUTO','GENERALS_RESYNC_TEST_LAN','GENERALS_RESYNC_TEST_PERIODIC','GENERALS_RESYNC_TEST_FRAME','GENERALS_RESYNC_TEST_GUI_LOBBY','GENERALS_RESYNC_PRIVATE_FAULT_FRAME','GENERALS_RESYNC_TEST_JOURNAL','GENERALS_RESYNC_TEST_CHECKPOINT_CAPTURE_FRAME','GENERALS_RESYNC_TEST_EXPORT_FRAME','GENERALS_RESYNC_TEST_LOBBY_RESUME_FILE','GENERALS_RESYNC_TEST_RESUME_FILE')
$saved=@{};foreach($v in $vars){$saved[$v]=[Environment]::GetEnvironmentVariable($v,'Process')}
$procs=@()
try {
 foreach($v in $vars){[Environment]::SetEnvironmentVariable($v,$null,'Process')}
 $env:GENERALS_RESYNC_TEST_COMPAT_LOBBY='1'
 $env:GENERALS_RESYNC_TEST_GUI_PLAY='1'
 $env:GENERALS_RESYNC_TEST_GRAPHICAL='1'
 $env:GENERALS_RESYNC_TEST_AUTO_LOBBY_KEY='1'
 $env:GENERALS_RESYNC_TEST_PLAYERS="$Players"
 $env:GENERALS_RESYNC_TEST_EXPORT_FRAME=if($Mode -eq 'Export'){'90'}else{$null}
 Write-Host "RESUME_LOBBY_RUN mode=$Mode peers=$Players logs=$run"
 for($i=0;$i -lt $Players;$i++){
  $dir=Join-Path $run "slot$i"
  New-Item -ItemType Directory $dir|Out-Null
  'IdealStaticGameLOD = High','StaticGameLOD = High'|Set-Content (Join-Path $dir 'Options.ini') -Encoding ascii
  if($Mode -eq 'WrongSetup' -and $i -eq 0){
   # Cover the normal and numbered instance preferences used by the retail lobby.
   'StartingCash = 50000'|Set-Content (Join-Path $dir 'Network.ini') -Encoding ascii
   foreach($instance in 2..16){'StartingCash = 50000'|Set-Content (Join-Path $dir ('Network_Instance{0:00}.ini' -f $instance)) -Encoding ascii}
  }
  $env:GENERALS_RESYNC_TEST_USERDATA=$dir
  $env:GENERALS_RESYNC_TEST_SLOT="$i"
  $env:GENERALS_RESYNC_TEST_PEER_ROLE=if($i -eq 0){'host'}else{'client'}
  $env:GENERALS_RESYNC_TEST_LOBBY_RESUME_FILE=$null
  if($Mode -ne 'Export' -and !($Mode -eq 'MissingGuest' -and $i -eq $Players-1)){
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
   $env:GENERALS_RESYNC_TEST_LOBBY_RESUME_FILE=$local
  }
  $procs+=Start-Process $exe -WorkingDirectory $Runtime -ArgumentList '-win -nologo -noshellmap -useCwd' -PassThru -RedirectStandardOutput (Join-Path $dir 'stdout.txt') -RedirectStandardError (Join-Path $dir 'stderr.txt')
  $t=[Diagnostics.Stopwatch]::StartNew()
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
 $expected=if($Mode -in 'Export','Verify'){'COMPAT_PASS'}else{'COMPAT_BLOCKED'}
 if($actual -ne $expected){throw "Expected $expected got $($actual): $run"}
 if($Mode -eq 'Export'){
  $t.Restart()
  do{
   $sidecar=Get-ChildItem "$run\slot0\Save" -Filter 'private-match-checkpoint-*.sav.txt' -File -ErrorAction SilentlyContinue|Select-Object -First 1
   if($t.Elapsed.TotalSeconds -gt $TimeoutSeconds){throw "No bound checkpoint exported: $run"}
   Start-Sleep -Milliseconds 200
  }until($sidecar)
  $meta=Get-Content $sidecar.FullName -Raw
  if($meta -notmatch '(?m)^rules_sha256=[a-f0-9]{64}\r?$' -or $meta -notmatch '(?m)^setup_sha256=[a-f0-9]{64}\r?$'){throw 'Export lacked authenticated lobby binding'}
  $file=$sidecar.FullName.Substring(0,$sidecar.FullName.Length-4)
  if($meta -notmatch "(?im)^sha256=$((Get-FileHash $file).Hash)\r?$"){throw 'Export hash verification failed'}
  Write-Host "BOUND_CHECKPOINT_EXPORT_PASS $file"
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
