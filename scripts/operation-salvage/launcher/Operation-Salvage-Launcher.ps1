[CmdletBinding()]
param([ValidateSet('Play','Repair','Check')][string]$Mode='Play',[switch]$Windowed,[switch]$Classic,[switch]$SafeMenu,[switch]$Offline,[string]$GameDirectory)
$ErrorActionPreference='Stop'
[Net.ServicePointManager]::SecurityProtocol=[Net.SecurityProtocolType]::Tls12
$root=Join-Path $env:LOCALAPPDATA 'OperationSalvageLauncher'
$packages=Join-Path $root 'packages'
$archives=Join-Path $root 'archives'
$profile=Join-Path $env:LOCALAPPDATA 'OperationSalvageLAN\087f551ca'
$repo='GITitdoneboi/Operation-Salvage'
$branch='salvage-player-release'
$mutex=New-Object Threading.Mutex($false,'Local\OperationSalvageUpdater')
$locked=$false
function Progress-Stage($n,$label){Write-Host "PROGRESS|$n|$label"}
function Verify($dir){
 $manifest=Get-Content -LiteralPath (Join-Path $dir 'manifest.json') -Raw|ConvertFrom-Json
 $required=@('generalszh-salvage-lan.exe','Play-Operation-Salvage.ps1','Find-ZeroHour.ps1','SalvageTitle.tga','SalvageLogo.tga','SalvageMenuTheme.mp3','SLV_CROSSBOW.w3d')
 $names=@($manifest.files.PSObject.Properties.Name)
 foreach($name in $required){if($name -notin $names){throw "Manifest missing $name"}}
 foreach($entry in $manifest.files.PSObject.Properties){
  if($entry.Name -notmatch '^[A-Za-z0-9][A-Za-z0-9_.-]*$' -or $entry.Value -notmatch '^[A-Fa-f0-9]{64}$'){throw 'Invalid manifest entry'}
  $p=Join-Path $dir $entry.Name
  if(!(Test-Path -LiteralPath $p -PathType Leaf) -or (Get-FileHash -LiteralPath $p).Hash -ne $entry.Value){throw "Invalid file: $($entry.Name)"}
 }
}
try{
 try{$locked=$mutex.WaitOne(0)}catch [Threading.AbandonedMutexException]{$locked=$true}
 if(!$locked){throw 'Another launcher is already running.'}
 if(Get-Process generalszh* -ErrorAction SilentlyContinue){throw 'Close the game before updating or launching.'}
 New-Item -ItemType Directory -Force $root,$packages,$archives|Out-Null
 $last=Join-Path $root 'verified-release.txt'
 $candidate=$null
 if(!$Offline){
  Progress-Stage 5 'Checking GitHub'
  try{
   $meta=Invoke-RestMethod -Uri "https://api.github.com/repos/$repo/commits/$branch" -Headers @{'User-Agent'='Operation-Salvage-Launcher';'Accept'='application/vnd.github+json'} -TimeoutSec 25
   if($meta.sha -notmatch '^[a-f0-9]{40}$'){throw 'Invalid release ID'}
   $candidate=$meta.sha
  }catch{Write-Warning 'GitHub unavailable or repository not yet public. Trying cached release.'}
 }
 if(!$candidate -and (Test-Path $last)){$candidate=(Get-Content $last -Raw).Trim()}
 if($candidate -notmatch '^[a-f0-9]{40}$'){throw 'No cached release. Make the player repository public and retry.'}
 $dir=Join-Path $packages $candidate
 $zip=Join-Path $archives ($candidate+'.zip')
 $temp=Join-Path $root ('stage-'+[Guid]::NewGuid().ToString('N'))
 $download=$zip+'.partial'
 try{
  if(!(Test-Path $zip)){
   if($Offline){throw 'No cached archive.'}
   Progress-Stage 10 'Downloading player build'
   $ProgressPreference='SilentlyContinue'
   Invoke-WebRequest -UseBasicParsing -Uri "https://codeload.github.com/$repo/zip/$candidate" -OutFile $download -TimeoutSec 120
   Move-Item -LiteralPath $download -Destination $zip -Force
  }
  Progress-Stage 35 'Extracting cached release'
  Add-Type -AssemblyName System.IO.Compression.FileSystem
  [IO.Compression.ZipFile]::ExtractToDirectory($zip,$temp)
  $payload=$temp
  if(!(Test-Path (Join-Path $payload 'manifest.json'))){
   $sub=@(Get-ChildItem -LiteralPath $temp -Directory)
   if($sub.Count -ne 1){throw 'Unexpected release directory layout'}
   $payload=$sub[0].FullName
  }
  Progress-Stage 40 'Validating release checksums'
  Verify $payload
  New-Item -ItemType Directory -Force $dir|Out-Null
  $fixed=0; $files=@(Get-ChildItem -LiteralPath $payload -File); $i=0
  foreach($file in $files){
   $i++; Progress-Stage (45+[int](40*$i/$files.Count)) "Checking $($file.Name)"
   $dest=Join-Path $dir $file.Name
   if(!(Test-Path -LiteralPath $dest -PathType Leaf) -or (Get-FileHash -LiteralPath $dest).Hash -ne (Get-FileHash -LiteralPath $file.FullName).Hash){
    Copy-Item -LiteralPath $file.FullName -Destination $dest -Force
    Write-Host "Restored $($file.Name)"; $fixed++
   }
  }
  $expected=@((Get-ChildItem -LiteralPath $payload -Force).Name)
  foreach($extra in Get-ChildItem -LiteralPath $dir -Force|Where-Object {$_.Name -notin $expected}){
   $backup=Join-Path $root ('quarantine\'+[Guid]::NewGuid().ToString('N'))
   New-Item -ItemType Directory -Force $backup|Out-Null
   Move-Item -LiteralPath $extra.FullName -Destination $backup
   Write-Host "Quarantined $($extra.Name)"
  }
  Progress-Stage 90 'Final integrity verification'
  Verify $dir
  Set-Content -LiteralPath $last -Value $candidate -Encoding ASCII
  Progress-Stage 100 'Package verified'
  Write-Host "Verified release $($candidate.Substring(0,9)); $fixed file(s) restored."
 }catch{if(Test-Path $zip){$bad=$zip+'.invalid-'+[Guid]::NewGuid().ToString('N'); Move-Item $zip $bad -ErrorAction SilentlyContinue};throw}
 finally{
  if(Test-Path -LiteralPath $temp){Remove-Item -LiteralPath $temp -Recurse -Force}
  if(Test-Path -LiteralPath $download){Remove-Item -LiteralPath $download -Force}
 }
 if($Mode -eq 'Check'){return}
 $args2=@{ProfileRoot=$profile;GameDirectory=$GameDirectory;NoShortcut=$true;PrepareOnly=($Mode -eq 'Repair');Windowed=$Windowed;Classic=$Classic;SafeMenu=$SafeMenu}
 & (Join-Path $dir 'Play-Operation-Salvage.ps1') @args2
}finally{if($locked){$mutex.ReleaseMutex()};$mutex.Dispose()}



