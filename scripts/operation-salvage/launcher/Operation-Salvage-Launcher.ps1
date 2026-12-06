[CmdletBinding()]
param([ValidateSet('Play','Repair','Check')][string]$Mode='Play',[switch]$Windowed,[switch]$Classic,[switch]$SafeMenu,[switch]$Offline)
$ErrorActionPreference='Stop'
$root=Join-Path $env:LOCALAPPDATA 'OperationSalvageLauncher'
$cache=Join-Path $root 'release-cache'
$packages=Join-Path $root 'packages'
$remote='https://github.com/GITitdoneboi/GeneralsGameCode-resync.git'
$branch='salvage-player-release'
$profile=Join-Path $env:LOCALAPPDATA 'OperationSalvageLAN\087f551ca'
$mutex=New-Object Threading.Mutex($false,'Local\OperationSalvageUpdater')
$locked=$false
function Invoke-ReleaseGit([string[]]$Arguments){
 & git.exe @Arguments
 if($LASTEXITCODE -ne 0){throw "Git operation failed: $($Arguments[0])"}
}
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
 $locked=$mutex.WaitOne(0)
 if(!$locked){throw 'Another launcher is already running.'}
 if($Mode -ne 'Check' -and (Get-Process generalszh* -ErrorAction SilentlyContinue)){throw 'Close the game before updating or launching.'}
 if(!(Get-Command git -ErrorAction SilentlyContinue)){throw 'Install Git for Windows (https://git-scm.com/download/win), then restart this launcher.'}
 New-Item -ItemType Directory -Force $root,$packages|Out-Null
 if(!(Test-Path (Join-Path $cache 'HEAD'))){Invoke-ReleaseGit @('init','--bare',$cache)|Out-Host}
 $ref='refs/heads/verified-release'
 if(!$Offline){
  Write-Host 'Checking GitHub for the latest player release...'
  try{Invoke-ReleaseGit @('--git-dir',$cache,'fetch','--no-tags',$remote,"+refs/heads/${branch}:refs/heads/downloaded-release")|Out-Host}
  catch{Write-Warning 'GitHub unavailable or access denied. Using last verified release if available.'}
 }
 $candidate=& git --git-dir $cache rev-parse --verify refs/heads/downloaded-release 2>$null
 if($LASTEXITCODE -ne 0 -or $Offline){$candidate=& git --git-dir $cache rev-parse --verify $ref 2>$null}
 if($LASTEXITCODE -ne 0 -or $candidate -notmatch '^[a-f0-9]{40}$'){throw 'No cached release. Connect to GitHub with repository read access.'}
 $dir=Join-Path $packages $candidate
 $temp=Join-Path $root ('stage-'+[Guid]::NewGuid().ToString('N'))
 $zip=$temp+'.zip'
 try{
  # Reconstruct from Git objects each time, so even a modified local manifest cannot bypass validation.
  Invoke-ReleaseGit @('--git-dir',$cache,'archive','--format=zip',"--output=$zip",$candidate)|Out-Null
  Add-Type -AssemblyName System.IO.Compression.FileSystem; [IO.Compression.ZipFile]::ExtractToDirectory($zip,$temp)
  Verify $temp
  New-Item -ItemType Directory -Force $dir|Out-Null
  $fixed=0
  foreach($file in Get-ChildItem -LiteralPath $temp -File){
   $dest=Join-Path $dir $file.Name
   if(!(Test-Path -LiteralPath $dest -PathType Leaf) -or (Get-FileHash -LiteralPath $dest).Hash -ne (Get-FileHash -LiteralPath $file.FullName).Hash){
    Copy-Item -LiteralPath $file.FullName -Destination $dest -Force
    Write-Host "Restored $($file.Name)"
    $fixed++
   }
  }
  # Remove unexpected overrides from managed payload (never from base game or profile).
  $expected=@((Get-ChildItem -LiteralPath $temp -Force).Name)
  foreach($extra in Get-ChildItem -LiteralPath $dir -Force|Where-Object {$_.Name -notin $expected}){
   $backup=Join-Path $root ('quarantine\'+[Guid]::NewGuid().ToString('N'))
   New-Item -ItemType Directory -Force $backup|Out-Null
   Move-Item -LiteralPath $extra.FullName -Destination $backup
   Write-Host "Quarantined $($extra.Name)"
  }
  Verify $dir
  Invoke-ReleaseGit @('--git-dir',$cache,'update-ref',$ref,$candidate)|Out-Null
  Write-Host "Verified release $($candidate.Substring(0,9)); $fixed file(s) restored."
 }finally{
  if(Test-Path -LiteralPath $temp){Remove-Item -LiteralPath $temp -Recurse -Force}
  if(Test-Path -LiteralPath $zip){Remove-Item -LiteralPath $zip -Force}
 }
 if($Mode -eq 'Check'){return}
 $args2=@{ProfileRoot=$profile;NoShortcut=$true;PrepareOnly=($Mode -eq 'Repair');Windowed=$Windowed;Classic=$Classic;SafeMenu=$SafeMenu}
 & (Join-Path $dir 'Play-Operation-Salvage.ps1') @args2
}finally{if($locked){$mutex.ReleaseMutex()};$mutex.Dispose()}





