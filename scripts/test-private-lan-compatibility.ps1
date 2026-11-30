[CmdletBinding()]
param([ValidateRange(2,8)][int]$Players=3,[switch]$DifferentExe,[switch]$DifferentFile,[switch]$DifferentMap,[switch]$DifferentMapRule,[ValidateRange(0,1000)][int]$SameCameraHeight=0)
$ErrorActionPreference='Stop'
$modes=@($DifferentExe,$DifferentFile,$DifferentMap,$DifferentMapRule)|Where-Object {$_}
if(@($modes).Count -gt 1 -or ($SameCameraHeight -and @($modes).Count)){throw 'Choose one compatibility fixture per invocation.'}
$root=Split-Path $PSScriptRoot -Parent
$runtime=Join-Path $root 'build\graphical-runtime'
$exe=Join-Path $runtime 'generalszh-compat-test.exe'
Copy-Item (Join-Path $root 'build\resync\GeneralsMD\generalszh.exe') $exe -Force
$run=Join-Path $root ('build\compat-lobby-tests\'+(Get-Date -Format 'yyyyMMdd-HHmmss')+"-$Players-"+[guid]::NewGuid().ToString('N').Substring(0,8))
New-Item -ItemType Directory $run -Force|Out-Null
$otherExe=$exe;$otherRuntime=$runtime
if($DifferentExe){
  $otherExe=Join-Path $runtime 'generalszh-compat-different.exe'
  Copy-Item $exe $otherExe -Force
  $f=[IO.File]::Open($otherExe,[IO.FileMode]::Append);$f.WriteByte(42);$f.Dispose()
}
if($DifferentFile -or $SameCameraHeight -or $DifferentMap -or $DifferentMapRule){
  $otherRuntime=Join-Path $run 'alternate-runtime';New-Item -ItemType Directory $otherRuntime|Out-Null
  foreach($entry in Get-ChildItem $runtime){
    if($entry.Name -eq 'Data'){continue}
    $target=Join-Path $otherRuntime $entry.Name
    if($entry.PSIsContainer){New-Item -ItemType Junction -Path $target -Target $entry.FullName|Out-Null}
    else{New-Item -ItemType HardLink -Path $target -Target $entry.FullName|Out-Null}
  }
  $data=Join-Path $otherRuntime 'Data';New-Item -ItemType Directory $data|Out-Null
  foreach($entry in Get-ChildItem (Join-Path $runtime 'Data')){
    $target=Join-Path $data $entry.Name
    if($entry.Name -eq 'INI'){Copy-Item $entry.FullName $target -Recurse}
    elseif($entry.PSIsContainer){New-Item -ItemType Junction -Path $target -Target $entry.FullName|Out-Null}
    else{New-Item -ItemType HardLink -Path $target -Target $entry.FullName|Out-Null}
  }
  if($DifferentFile){
    $ini=Join-Path $data 'INI\Weapon';New-Item -ItemType Directory $ini -Force|Out-Null
    Set-Content (Join-Path $ini 'ZZPrivateCompatibilityTest.ini') '; compatibility fixture' -Encoding ascii
  }
  if($DifferentMap -or $DifferentMapRule){
    $maps=Join-Path $otherRuntime 'Maps'
    if(Test-Path $maps){throw 'Refusing to add test files to an existing map directory'}
    $mapDir=Join-Path $maps 'Twilight Flame'
    New-Item -ItemType Directory $mapDir -Force|Out-Null
    if($DifferentMap){
      python (Join-Path $PSScriptRoot 'prepare-map-mismatch-fixture.py') (Join-Path $runtime 'MapsZH.big') (Join-Path $mapDir 'Twilight Flame.map')
      if($LASTEXITCODE -ne 0){throw 'Map fixture extraction failed'}
    }else{
      Set-Content (Join-Path $mapDir 'ZZPrivateCompatibilityTest.ini') '; map rule compatibility fixture' -Encoding ascii
    }
  }
  $otherExe=Join-Path $otherRuntime (Split-Path $otherExe -Leaf)
  if($SameCameraHeight){
    python (Join-Path $PSScriptRoot 'prepare-custom-camera-fixture.py') (Join-Path $runtime 'INIZH.big') (Join-Path $data 'INI\GameData.ini') $SameCameraHeight
    if($LASTEXITCODE -ne 0){throw 'Could not prepare custom camera fixture'}
    $runtime=$otherRuntime;$exe=$otherExe
  }
}
$envVars=@('GENERALS_RESYNC_TEST_COMPAT_LOBBY','GENERALS_RESYNC_TEST_GRAPHICAL','GENERALS_RESYNC_TEST_PLAYERS','GENERALS_RESYNC_PRIVATE_TOKEN','GENERALS_RESYNC_TEST_USERDATA','GENERALS_RESYNC_TEST_SLOT','GENERALS_RESYNC_TEST_PEER_ROLE')
$saved=@{};foreach($v in $envVars){$saved[$v]=[Environment]::GetEnvironmentVariable($v,'Process')}
$env:GENERALS_RESYNC_TEST_COMPAT_LOBBY='1'
$env:GENERALS_RESYNC_TEST_GRAPHICAL='1'
$env:GENERALS_RESYNC_TEST_PLAYERS="$Players"
$env:GENERALS_RESYNC_PRIVATE_TOKEN=[guid]::NewGuid().ToString('N')
$procs=@()
try{
  Write-Host "Real $Players-player graphical LAN lobby: $run"
  for($i=0;$i -lt $Players;$i++){
    $dir=Join-Path $run "slot$i";New-Item -ItemType Directory $dir|Out-Null
    'IdealStaticGameLOD = High','StaticGameLOD = High' | Set-Content (Join-Path $dir 'Options.ini') -Encoding ascii
    $env:GENERALS_RESYNC_TEST_USERDATA=$dir
    $env:GENERALS_RESYNC_TEST_SLOT="$i"
    $env:GENERALS_RESYNC_TEST_PEER_ROLE=if($i -eq 0){'host'}else{'client'}
    $launch=$exe;$cwd=$runtime
    if($i -eq ($Players-1)){$launch=$otherExe;$cwd=$otherRuntime}
    $procs+=Start-Process $launch -WorkingDirectory $cwd -ArgumentList '-win -nologo -noshellmap -useCwd' -PassThru -RedirectStandardOutput (Join-Path $dir 'stdout.txt') -RedirectStandardError (Join-Path $dir 'stderr.txt')
    $t=[Diagnostics.Stopwatch]::StartNew()
    while(!(Test-Path (Join-Path $dir 'compat-lobby-ready.txt'))){
      if($procs[$i].HasExited -or $t.Elapsed.TotalSeconds -gt 45){throw "Slot $i did not join lobby: $run"}
      Start-Sleep -Milliseconds 300
    }
    Write-Host "Slot $i joined"
  }
  $result=Join-Path $run 'slot0\compat-lobby-result.txt'
  $timer=[Diagnostics.Stopwatch]::StartNew()
  while(!(Test-Path $result)){if($timer.Elapsed.TotalSeconds -gt 120){throw "No compatibility result $run"};Start-Sleep -Milliseconds 300}
  Start-Sleep -Seconds 2
  $actual=(Get-Content $result -Raw).Trim()
  $expected=if($DifferentExe -or $DifferentFile -or $DifferentMap -or $DifferentMapRule){'COMPAT_BLOCKED'}else{'COMPAT_PASS'}
  $logs=@(Get-ChildItem $run -Recurse -Filter private-compatibility.txt|ForEach-Object{Write-Host $_.FullName;Get-Content $_.FullName})
  $logs|Write-Host
  if($actual -ne $expected){throw "Expected $expected got $actual"}
  for($i=0;$i -lt $Players;$i++){
    $report=Get-Content (Join-Path $run "slot$i\private-compatibility.txt") -Raw
    if($DifferentExe -and $report -notmatch '@executable'){throw "Slot $i missing executable diagnosis"}
    if($DifferentFile -and $report -notmatch 'zzprivatecompatibilitytest.ini'){throw "Slot $i missing differing file diagnosis"}
    if($DifferentMap -and $report -notmatch '@selected-map'){throw "Slot $i missing selected map diagnosis"}
    if($DifferentMapRule -and $report -notmatch '@map/zzprivatecompatibilitytest.ini'){throw "Slot $i missing map-specific file diagnosis"}
    if($SameCameraHeight){
      $height=(Get-Content (Join-Path $run "slot$i\compat-camera-height.txt") -Raw).Trim()
      if([double]$height -ne $SameCameraHeight){throw "Slot $i did not load requested camera height: $height"}
      Write-Host "Slot $i loaded MaxCameraHeight=$height"
    }
    if($report -notmatch $(if($expected -eq 'COMPAT_PASS'){'All players compatible'}else{'Compatibility failed'})){throw "Slot $i missing final result"}
  }
  Write-Host "$actual players=$Players"
}finally{
  foreach($proc in $procs){
    try { if(!$proc.HasExited){Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue};if(!$proc.WaitForExit(15000)){Write-Warning "Test process $($proc.Id) did not exit"} }
    finally {$proc.Dispose()}
  }
  foreach($v in $envVars){[Environment]::SetEnvironmentVariable($v,$saved[$v],'Process')}
}
