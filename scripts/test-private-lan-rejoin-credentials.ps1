[CmdletBinding()]
param(
 [Parameter(Mandatory=$true)][string]$Binary,
 [Parameter(Mandatory=$true)][string]$Runtime,
 [Parameter(Mandatory=$true)][string]$SourceProfile
)
$ErrorActionPreference='Stop'
$Binary=(Resolve-Path -LiteralPath $Binary).Path
$Runtime=(Resolve-Path -LiteralPath $Runtime).Path
$SourceProfile=(Resolve-Path -LiteralPath $SourceProfile).Path
foreach($path in @($Binary,$Runtime,$SourceProfile)){if($path -notlike '*\build\*'){throw 'Use isolated build paths only'}}
$tickets=@(Get-ChildItem "$SourceProfile\PrivateResume" -Filter 'rejoin-*.dpapi')
if($tickets.Count -ne 1 -or $tickets[0].Name -notmatch '^rejoin-([a-f0-9]{32})\.dpapi$'){throw 'Expected single reconnect ticket'}
$matchId=$Matches[1]
$root=Split-Path $PSScriptRoot -Parent
$run=Join-Path $root ('build\resume-lobby-tests\'+(Get-Date -Format 'yyyyMMdd-HHmmss')+'-CredentialNegative-'+[guid]::NewGuid().ToString('N').Substring(0,8))
New-Item -ItemType Directory $run|Out-Null
$changed=Join-Path $run 'runtime-changed-rules'
New-Item -ItemType Directory $changed|Out-Null
foreach($entry in Get-ChildItem $Runtime -Force){
 if($entry.Name -eq 'Data' -or $entry.Name -like 'generalszh*.exe'){continue}
 $target=Join-Path $changed $entry.Name
 if($entry.PSIsContainer){New-Item -ItemType Junction -Path $target -Target $entry.FullName|Out-Null}
 else{New-Item -ItemType HardLink -Path $target -Target $entry.FullName|Out-Null}
}
$data=Join-Path $changed 'Data';New-Item -ItemType Directory $data|Out-Null
if(Test-Path "$Runtime\Data"){
 foreach($entry in Get-ChildItem "$Runtime\Data" -Force){
  $target=Join-Path $data $entry.Name
  if($entry.Name -eq 'INI'){Copy-Item -LiteralPath $entry.FullName -Destination $target -Recurse}
  elseif($entry.PSIsContainer){New-Item -ItemType Junction -Path $target -Target $entry.FullName|Out-Null}
  else{New-Item -ItemType HardLink -Path $target -Target $entry.FullName|Out-Null}
 }
}
New-Item -ItemType Directory "$data\INI" -Force|Out-Null
'; isolated reconnect manifest regression: additional effective INI path'|Set-Content "$data\INI\PrivateRejoinFixture.ini" -Encoding ascii
$variables=@('GENERALS_RESYNC_TEST_USERDATA','GENERALS_RESYNC_TEST_REJOIN_MATCH','GENERALS_RESYNC_TEST_GRAPHICAL','GENERALS_RESYNC_TEST_REJOIN_WRONG_PROOF','GENERALS_RESYNC_TEST_REJOIN_HOST','GENERALS_RESYNC_TEST_COMPAT_LOBBY','GENERALS_RESYNC_TEST_GUI_PLAY','GENERALS_GFX')
$saved=@{};foreach($v in $variables){$saved[$v]=[Environment]::GetEnvironmentVariable($v,'Process')}
try{
 foreach($v in $variables){[Environment]::SetEnvironmentVariable($v,$null,'Process')}
 $env:GENERALS_GFX='vulkan';$env:GENERALS_RESYNC_TEST_GRAPHICAL='1';$env:GENERALS_RESYNC_TEST_REJOIN_MATCH=$matchId
 foreach($mode in 'TamperedTicket','ChangedRules'){
  $dir=Join-Path $run $mode;New-Item -ItemType Directory $dir|Out-Null
  Copy-Item -LiteralPath "$SourceProfile\PrivateResume" -Destination "$dir\PrivateResume" -Recurse
  'IdealStaticGameLOD = High','StaticGameLOD = High'|Set-Content "$dir\Options.ini" -Encoding ascii
  $env:GENERALS_RESYNC_TEST_USERDATA=$dir
  if($mode -eq 'TamperedTicket'){
   $ticket="$dir\PrivateResume\$($tickets[0].Name)";$bytes=[IO.File]::ReadAllBytes($ticket);$bytes[100]=$bytes[100] -bxor 1;[IO.File]::WriteAllBytes($ticket,$bytes)
   $work=$Runtime;$expected='REJOIN_TICKET_REJECTED'
  }else{$work=$changed;$expected='REJOIN_SETUP_RULES_REJECTED'}
  $exe=Join-Path $work ('generalszh-rejoin-credential-'+[guid]::NewGuid().ToString('N').Substring(0,8)+'.exe')
  Copy-Item -LiteralPath $Binary -Destination $exe
  if((Get-FileHash $exe).Hash -ne (Get-FileHash $Binary).Hash){throw 'Executable hash differs'}
  $proc=$null
  try{
   $proc=Start-Process $exe -WorkingDirectory $work -ArgumentList '-win -nologo -noshellmap -useCwd' -PassThru
   $timer=[Diagnostics.Stopwatch]::StartNew();$result="$dir\private-rejoin-probe.txt"
   while(!(Test-Path $result)){
    if($proc.HasExited -or $timer.Elapsed.TotalSeconds -gt 45){throw "No result for $mode"}
    Start-Sleep -Milliseconds 200
   }
   $actual=(Get-Content $result -Raw).Trim()
   if($actual -notmatch "^$expected slot="){throw "$mode expected $expected got $actual"}
   Write-Host "REJOIN_NEGATIVE_PASS case=$mode result=$actual"
  }finally{
   if($proc){if(!$proc.HasExited){Stop-Process -Id $proc.Id -Force};$proc.WaitForExit(15000)|Out-Null;$proc.Dispose()}
   Remove-Item -LiteralPath $exe -Force -ErrorAction SilentlyContinue
  }
 }
}finally{foreach($v in $variables){[Environment]::SetEnvironmentVariable($v,$saved[$v],'Process')}}
Write-Host "REJOIN_CREDENTIAL_NEGATIVES_PASS logs=$run"