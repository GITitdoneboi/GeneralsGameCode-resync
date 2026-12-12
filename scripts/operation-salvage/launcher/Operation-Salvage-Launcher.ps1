[CmdletBinding()]
param([ValidateSet('Play','Repair','Check')][string]$Mode='Play',[switch]$Windowed,[switch]$Classic,[switch]$SafeMenu,[switch]$Offline,[switch]$Diagnostics,[string]$GameDirectory)
$ErrorActionPreference='Stop'
[Net.ServicePointManager]::SecurityProtocol=[Net.SecurityProtocolType]::Tls12
$ProgressPreference='SilentlyContinue'
$root=Join-Path $env:LOCALAPPDATA 'OperationSalvageLauncher'
$packages=Join-Path $root 'packages'
$objects=Join-Path $root 'objects'
$manifests=Join-Path $root 'manifests'
$profile=Join-Path $env:LOCALAPPDATA 'OperationSalvageLAN\087f551ca'
$repo='GITitdoneboi/Operation-Salvage'
$branch='salvage-player-release'
$mutex=New-Object Threading.Mutex($false,'Local\OperationSalvageUpdater')
$locked=$false
function Progress-Stage($n,$label){Write-Host "PROGRESS|$n|$label"}
function Hash-Matches($path,$hash){(Test-Path -LiteralPath $path -PathType Leaf) -and (Get-FileHash -LiteralPath $path).Hash -eq $hash}
function Read-Manifest($path){
 $m=Get-Content -LiteralPath $path -Raw|ConvertFrom-Json
 $required=@('generalszh-salvage-lan.exe','Play-Operation-Salvage.ps1','Find-ZeroHour.ps1','SalvageTitle.tga','SalvageLogo.tga','SalvageMenuTheme.mp3','SLV_CROSSBOW.w3d')
 $names=@($m.files.PSObject.Properties.Name)
 foreach($name in $required){if($name -notin $names){throw "Manifest missing $name"}}
 foreach($entry in $m.files.PSObject.Properties){if($entry.Name -notmatch '^[A-Za-z0-9][A-Za-z0-9_.-]*$' -or $entry.Value -notmatch '^[A-Fa-f0-9]{64}$'){throw 'Invalid manifest entry'}}
 return $m
}
function Get-RemoteFile($rev,$name,$dest){
 $url="https://raw.githubusercontent.com/$repo/$rev/$name"
 Invoke-WebRequest -UseBasicParsing -Uri $url -OutFile $dest -TimeoutSec 120
}
# TheSuperHackers @feature Copilot 12/12/2026 Check the installed launcher independently of the game package.
function Test-LauncherUpdate($launcherDirectory,$manifestPath){
 $m=Get-Content -LiteralPath $manifestPath -Raw|ConvertFrom-Json
 $required=@('Operation-Salvage-GUI.ps1','Operation-Salvage-Launcher.ps1','Operation-Salvage-Launcher.cmd','Find-ZeroHour.ps1','Original-Game-Repair.ps1','LauncherBackground.jpg','OperationSalvage.ico','LauncherInstaller.cs')
 $names=@($m.files.PSObject.Properties.Name)
 if($names.Count -ne $required.Count){throw 'Invalid launcher manifest file list'}
 foreach($name in $required){
  if($name -cnotin $names -or $m.files.$name -notmatch '^[A-Fa-f0-9]{64}$'){throw "Invalid launcher manifest entry: $name"}
 }
 foreach($name in $required){
  if(!(Hash-Matches (Join-Path $launcherDirectory $name) $m.files.$name)){return 'available'}
 }
 return 'current'
}
try{
 try{$locked=$mutex.WaitOne(0)}catch [Threading.AbandonedMutexException]{$locked=$true}
 if(!$locked){throw 'Another launcher is already running.'}
 if(Get-Process generalszh* -ErrorAction SilentlyContinue){throw 'Close the game before updating or launching.'}
 New-Item -ItemType Directory -Force $root,$packages,$objects,$manifests|Out-Null
 $last=Join-Path $root 'verified-release.txt'
 $previous=if(Test-Path $last){(Get-Content $last -Raw).Trim()}else{''}
 $candidate=$null;$online=$false
 if(!$Offline){
  Progress-Stage 5 'Checking GitHub'
  try{
   $meta=Invoke-RestMethod -Uri "https://api.github.com/repos/$repo/commits/$branch" -Headers @{'User-Agent'='Operation-Salvage-Launcher';'Accept'='application/vnd.github+json'} -TimeoutSec 25
   if($meta.sha -notmatch '^[a-f0-9]{40}$'){throw 'Invalid release ID'}
   $candidate=$meta.sha;$online=$true
  }catch{Write-Warning 'GitHub unavailable or repository not public. Trying cached release.'}
 }
 if($Mode -eq 'Check'){
  if($online){
   $launcherManifest=Join-Path $root ('launcher-manifest-'+[Guid]::NewGuid().ToString('N')+'.json')
   try{
    Get-RemoteFile $candidate 'launcher-manifest.json' $launcherManifest
    $launcherState=Test-LauncherUpdate $PSScriptRoot $launcherManifest
    Write-Host "LAUNCHER-UPDATE|$launcherState|$candidate"
   }catch{
    Write-Warning "Launcher update check unavailable: $($_.Exception.Message)"
    Write-Host 'LAUNCHER-UPDATE|unavailable|'
   }finally{if(Test-Path -LiteralPath $launcherManifest){Remove-Item -LiteralPath $launcherManifest -Force}}
  }else{Write-Host 'LAUNCHER-UPDATE|unavailable|'}
 }
 if(!$candidate){$candidate=$previous}
 if($candidate -notmatch '^[a-f0-9]{40}$'){throw 'No cached release. Connect to the public player repository and retry.'}
 while($true){
  try{
   $dir=Join-Path $packages $candidate
   $manifestPath=Join-Path $manifests ($candidate+'.json')
   $temp=Join-Path $root ('stage-'+[Guid]::NewGuid().ToString('N'))
   New-Item -ItemType Directory -Force $temp|Out-Null
   try{
    $legacy=$null
    if($online){
     Progress-Stage 10 'Fetching release manifest'
     $incoming=Join-Path $temp 'manifest.json'
     Get-RemoteFile $candidate 'manifest.json' $incoming
     $manifest=Read-Manifest $incoming

    }elseif(!(Test-Path $manifestPath)){
     # Migrate verified archives from previous versions without downloading again.
     $zip=Join-Path $root "archives\$candidate.zip"
     if(!(Test-Path $zip)){throw 'No trusted cached manifest. Reconnect to GitHub.'}
     Add-Type -AssemblyName System.IO.Compression.FileSystem
     $legacy=Join-Path $temp 'legacy'
     [IO.Compression.ZipFile]::ExtractToDirectory($zip,$legacy)
     if(!(Test-Path (Join-Path $legacy 'manifest.json'))){$legacy=(Get-ChildItem $legacy -Directory|Select-Object -First 1).FullName}
     $manifest=Read-Manifest (Join-Path $legacy 'manifest.json')
     Copy-Item (Join-Path $legacy 'manifest.json') $manifestPath
    }else{$manifest=Read-Manifest $manifestPath}
    New-Item -ItemType Directory -Force $dir|Out-Null
    $entries=@($manifest.files.PSObject.Properties);$i=0;$downloads=0;$reused=0;$fixed=0
    foreach($entry in $entries){
     $i++;$name=$entry.Name;$hash=$entry.Value.ToUpperInvariant()
     Progress-Stage (20+[int](65*$i/$entries.Count)) "Validating $name"
     $dest=Join-Path $dir $name;$object=Join-Path $objects $hash
     if(!(Hash-Matches $object $hash)){
      $source=$null
      foreach($p in @($dest,$(if($previous -match '^[a-f0-9]{40}$'){Join-Path (Join-Path $packages $previous) $name}),$(if($legacy){Join-Path $legacy $name}))){
       if($p -and (Hash-Matches $p $hash)){$source=$p;break}
      }
      if($source){Copy-Item -LiteralPath $source -Destination $object -Force;$reused++}
      else{
       if(!$online){throw "Missing verified cache for $name. Reconnect to GitHub to repair."}
       Write-Host "Downloading changed or missing file: $name"
       $download=Join-Path $temp ($name+'.partial')
       Get-RemoteFile $candidate $name $download
       if(!(Hash-Matches $download $hash)){throw "Downloaded checksum mismatch: $name"}
       Move-Item -LiteralPath $download -Destination $object -Force;$downloads++
      }
     }
     if(!(Hash-Matches $dest $hash)){Copy-Item -LiteralPath $object -Destination $dest -Force;$fixed++}
    }
     $expected=@($entries.Name)+@('manifest.json')
    foreach($extra in Get-ChildItem -LiteralPath $dir -Force|Where-Object {$_.Name -notin $expected}){
     $backup=Join-Path $root ('quarantine\'+[Guid]::NewGuid().ToString('N'))
     New-Item -ItemType Directory -Force $backup|Out-Null
     Move-Item -LiteralPath $extra.FullName -Destination $backup
     Write-Host "Quarantined $($extra.Name)"
    }
    Progress-Stage 90 'Final integrity verification'
    foreach($entry in $entries){if(!(Hash-Matches (Join-Path $dir $entry.Name) $entry.Value)){throw "Invalid file: $($entry.Name)"}}
    if($online){Copy-Item -LiteralPath $incoming -Destination $manifestPath -Force}
   Copy-Item -LiteralPath $manifestPath -Destination (Join-Path $dir 'manifest.json') -Force
   Set-Content -LiteralPath $last -Value $candidate -Encoding ASCII
    Progress-Stage 100 'Package verified'
    Write-Host "Verified release $($candidate.Substring(0,9)); $downloads downloaded, $fixed restored, $reused reused from existing files."
   }finally{if(Test-Path -LiteralPath $temp){Remove-Item -LiteralPath $temp -Recurse -Force}}
   break
  }catch{
   if(!$online -or $previous -notmatch '^[a-f0-9]{40}$'){throw}
   Write-Warning "Update verification failed: $($_.Exception.Message). Trying the last verified release."
   $candidate=$previous
   $online=$false
  }
 }
 if($Mode -eq 'Check'){return}
 $args2=@{ProfileRoot=$profile;GameDirectory=$GameDirectory;NoShortcut=$true;PrepareOnly=($Mode -eq 'Repair');Windowed=$Windowed;Classic=$Classic;SafeMenu=$SafeMenu}
 # TheSuperHackers @feature Copilot 12/12/2026 Forward opt-in diagnostics only when starting the game.
 $gameLauncher=Join-Path $dir 'Play-Operation-Salvage.ps1'
 if($Mode -eq 'Play' -and $Diagnostics){
  # TheSuperHackers @bugfix Copilot 12/12/2026 Report incompatible cached packages without disabling requested diagnostics.
  $command=Get-Command -Name $gameLauncher -CommandType ExternalScript -ErrorAction Stop
  if(!$command.Parameters.ContainsKey('Diagnostics') -or !$command.Parameters.ContainsKey('TrafficRecorderExperimental')){throw 'This game package does not support diagnostics and the traffic recorder. Turn off diagnostics or reconnect and check for a newer game update.'}
  $args2.Diagnostics=$true
  # TheSuperHackers @feature Copilot 13/12/2026 Require the selected experimental recorder to be supported by the game package.
  $args2.TrafficRecorderExperimental=$true
 }
 & $gameLauncher @args2
}finally{if($locked){$mutex.ReleaseMutex()};$mutex.Dispose()}

