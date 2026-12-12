[CmdletBinding()]
param([string]$GameDirectory,[string]$ProfileRoot,[switch]$PrepareOnly,[switch]$Windowed,[switch]$NoShortcut,[switch]$Classic,[switch]$SafeMenu,[switch]$ObserveAI,[switch]$Diagnostics,[switch]$TrafficRecorderExperimental)
$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'Find-ZeroHour.ps1')
# TheSuperHackers @bugfix Nate 07/12/2026 Verify launcher files on older PowerShell releases.
function Get-LaunchFileHash([string]$Path){
 $algorithm=[System.Security.Cryptography.SHA256]::Create()
 $stream=[System.IO.File]::OpenRead($Path)
 try{
  [System.BitConverter]::ToString($algorithm.ComputeHash($stream)).Replace('-','')
 }finally{
  $stream.Dispose()
  $algorithm.Dispose()
 }
}
$manifest=Get-Content (Join-Path $PSScriptRoot 'manifest.json') -Raw | ConvertFrom-Json
foreach($file in $manifest.files.PSObject.Properties){
 $path=Join-Path $PSScriptRoot $file.Name
 if(!(Test-Path -LiteralPath $path -PathType Leaf) -or (Get-LaunchFileHash $path) -ne $file.Value){throw "Package verification failed: $($file.Name). Extract the complete archive again."}
}
if(!$ProfileRoot){
 $ProfileRoot=Join-Path $env:LOCALAPPDATA ('OperationSalvageLAN\'+$manifest.sourceRevision.Substring(0,9))
}
if($SafeMenu){$ProfileRoot += '-safe-menu'}
New-Item -ItemType Directory -Force -Path $ProfileRoot|Out-Null
$remember=Join-Path $ProfileRoot 'game-directory.txt'
if(!$GameDirectory -and (Test-Path $remember)){
 $candidate=(Get-Content -LiteralPath $remember -Raw).Trim()
 if(Test-ZeroHourDirectory $candidate){$GameDirectory=$candidate}
}
if(!$GameDirectory){
 $candidates=@(Find-ZeroHourInstallations)
 if($candidates.Count -eq 1){$GameDirectory=$candidates[0]}
 elseif($candidates.Count -gt 1){
  Write-Host 'Select a Zero Hour installation:'
  for($i=0;$i -lt $candidates.Count;$i++){Write-Host "$($i+1). $($candidates[$i])"}
  $choice=Read-Host 'Installation number, or B to browse'
  $index=0
  if([int]::TryParse($choice,[ref]$index) -and $index -ge 1 -and $index -le $candidates.Count){$GameDirectory=$candidates[$index-1]}
 }
 if(!$GameDirectory){
  Add-Type -AssemblyName System.Windows.Forms
  $dialog=New-Object Windows.Forms.FolderBrowserDialog
  try{
   $dialog.Description='Choose your installed Zero Hour folder containing INIZH.big and MapsZH.big'
   $dialog.ShowNewFolderButton=$false
   if($dialog.ShowDialog() -ne [Windows.Forms.DialogResult]::OK){return}
   $GameDirectory=$dialog.SelectedPath
  }finally{$dialog.Dispose()}
 }
}
$GameDirectory=(Resolve-Path -LiteralPath $GameDirectory).ProviderPath
if(!(Test-ZeroHourDirectory $GameDirectory)){throw 'This is not a Zero Hour installation.'}
foreach($f in 'INIZH.big','MapsZH.big','W3DZH.big','WindowZH.big','TerrainZH.big','TexturesZH.big','Data\Cursors\sccpointer.ani'){
 if(!(Test-Path -LiteralPath (Join-Path $GameDirectory $f) -PathType Leaf)){throw "Missing installed game file: $f"}
}
$GameDirectory|Set-Content -LiteralPath $remember -Encoding UTF8
$profile=Join-Path $ProfileRoot 'UserData'
New-Item -ItemType Directory -Force -Path $profile|Out-Null
# Install the optional original cosmetic weapon in the W3D search directory.
$bowSource=Join-Path $PSScriptRoot 'SLV_CROSSBOW.w3d'
if(Test-Path -LiteralPath $bowSource){
 $w3d=Join-Path $profile 'W3D'
 New-Item -ItemType Directory -Force -Path $w3d|Out-Null
 Copy-Item -LiteralPath $bowSource -Destination $w3d -Force
}
# Title art is installed only inside the isolated preview profile.
$textureFolder=Join-Path $profile 'Textures'
New-Item -ItemType Directory -Force $textureFolder|Out-Null
if(!$SafeMenu){
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'SalvageTitle.tga') -Destination (Join-Path $textureFolder 'SalvageTitle.tga') -Force
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'SalvageLogo.tga') -Destination (Join-Path $textureFolder 'SalvageLogo.tga') -Force
}else{
 foreach($name in 'SalvageTitle.tga','SalvageLogo.tga'){ $art=Join-Path $textureFolder $name; if(Test-Path $art){Move-Item $art ($art+'.disabled') -Force} }
}
# Use the supplied theme only in this build's isolated profile.
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'SalvageMenuTheme.mp3') -Destination (Join-Path $profile 'SalvageMenuTheme.mp3') -Force
$options=Join-Path $profile 'Options.ini'
$lines=if(Test-Path $options){@(Get-Content -LiteralPath $options)}else{@('IdealStaticGameLOD = High','StaticGameLOD = High')}
# Migrate old isolated profiles once. Users can still opt in to gameplay HUD
# diagnostics manually after this default has been applied.
if(!($lines -match '^\s*SalvageHudDefaultsVersion\s*=\s*2\s*$')){
 $lines=@($lines|Where-Object {$_ -notmatch '^\s*(RenderFpsFontSize|SystemTimeFontSize|GameTimeFontSize|NetworkLatencyFontSize|PlayerInfoListFontSize|SalvageHudDefaultsVersion)\s*='})+
  @('RenderFpsFontSize = 0','SystemTimeFontSize = 0','GameTimeFontSize = 0','NetworkLatencyFontSize = 0','PlayerInfoListFontSize = 0','SalvageHudDefaultsVersion = 2')
}
# Keep the display choice local to each player's isolated options profile.
$useWindowed=$Classic -or $Windowed -or [bool]($lines -match '^\s*SalvageDisplayMode\s*=\s*Windowed\s*$')
Add-Type -AssemblyName System.Windows.Forms
$screen=[Windows.Forms.Screen]::PrimaryScreen
if(!$useWindowed){
 $bounds=$screen.Bounds
 $res="Resolution = $($bounds.Width) $($bounds.Height)"
 $displayMode='Fullscreen'
}else{
 $work=$screen.WorkingArea
 $maxW=[Math]::Max(640,$work.Width-60)
 $maxH=[Math]::Max(480,$work.Height-100)
 $w=[Math]::Min(1600,$maxW); $h=[Math]::Min(900,$maxH)
 foreach($line in $lines){
  if($line -match '^\s*SalvageWindowedResolution\s*=\s*(\d+)\s+(\d+)\s*$'){
   $w=[Math]::Min($maxW,[Math]::Max(640,[int]$Matches[1]))
   $h=[Math]::Min($maxH,[Math]::Max(480,[int]$Matches[2]))
  }
 }
 $res="Resolution = $w $h"
 $displayMode='Windowed'
}
if($SafeMenu){$res='Resolution = 1024 768'}
$lines=@($lines|Where-Object {$_ -notmatch '^\s*(Resolution|SalvageDisplayMode)\s*='})+@($res,"SalvageDisplayMode = $displayMode")
$lines|Set-Content -LiteralPath $options -Encoding ASCII
if(!$NoShortcut){
 $desktop=[Environment]::GetFolderPath([Environment+SpecialFolder]::DesktopDirectory)
 if($desktop -and (Test-Path $desktop)){
  $ws=New-Object -ComObject WScript.Shell
  $shortcut=$ws.CreateShortcut((Join-Path $desktop 'Operation Salvage - USA 5 LAN.lnk'))
  $shortcut.TargetPath=Join-Path $PSScriptRoot 'Play-Operation-Salvage.cmd'
  $shortcut.WorkingDirectory=$PSScriptRoot
  $shortcut.IconLocation=(Join-Path $PSScriptRoot 'generalszh-salvage-lan.exe')+',0'
  $shortcut.Save()
 }
}
Write-Host "Operation Salvage LAN package verified: $($manifest.sourceRevision.Substring(0,9))"
Write-Host "Using installed game: $GameDirectory"
Write-Host "Isolated settings: $profile"
if($PrepareOnly){return}
# Never enable synthetic QA behavior in a friend's launch.
Get-ChildItem Env:|Where-Object {$_.Name -like 'GENERALS_RESYNC_TEST_*' -or $_.Name -like 'GENERALS_SALVAGE_*' -or $_.Name -like 'GENERALS_RESYNC_PRIVATE_*'}|ForEach-Object {Remove-Item "Env:$($_.Name)"}
$env:GENERALS_GFX='vulkan'
if($Classic -or $SafeMenu){$env:GENERALS_POST='0';$env:GENERALS_SHADOWS='0'}
$env:GENERALS_SALVAGE_LAN_PREVIEW='1'
if($ObserveAI){$env:GENERALS_SALVAGE_OBSERVE_AI='1'}
# TheSuperHackers @feature Copilot 12/12/2026 Enable diagnostic streaming only for explicitly selected launches.
if($Diagnostics -or $TrafficRecorderExperimental){$env:GENERALS_SALVAGE_DIAGNOSTICS='1'}
# TheSuperHackers @feature Copilot 13/12/2026 Enable the experimental recorder with diagnostics or its explicit CLI switch.
if($Diagnostics -or $TrafficRecorderExperimental){$env:GENERALS_SALVAGE_TRAFFIC_RECORDER_PROTOTYPE='1'}
$env:GENERALS_RESYNC_PRIVATE_USERDATA=$profile
# The windowed graphics device avoids exclusive fullscreen mode changes.
# WinMain removes the decorations for the default launch, but -Windowed
# remains available for a conventional desktop window.
if(!$useWindowed){$env:GENERALS_SALVAGE_BORDERLESS='1'}
$mode='-win'
$exe=Join-Path $PSScriptRoot 'generalszh-salvage-lan.exe'
$arguments=if($SafeMenu){"$mode -nologo -useCwd"}else{"$mode -nologo -noshellmap -useCwd"}
# Keep the launcher alive while the match runs. An unverified partial restore
# must never continue, but a clean new process can safely return to the menu.
do {
 $started=[DateTime]::UtcNow
 $process=Start-Process $exe -WorkingDirectory $GameDirectory -ArgumentList $arguments -PassThru
 try {
  $gamePid=$process.Id
  $process.WaitForExit()
  $gameExitCode=$process.ExitCode
 }finally{$process.Dispose()}
 $failure=Get-ChildItem -LiteralPath $profile -File -Filter "private-resync-*-pid$gamePid.txt" -ErrorAction SilentlyContinue |
    Where-Object {$_.LastWriteTimeUtc -ge $started.AddSeconds(-2) -and (Select-String -LiteralPath $_.FullName -Pattern '^PRIVATE_LAN_RECOVERY_FAILED$' -Quiet)} |
    Select-Object -First 1
 if($failure){Write-Host 'Match recovery failed safely. Returning to the clean main menu.'}
 elseif($gameExitCode -ne 0){throw ("Operation Salvage exited with code {0} (0x{0:X8})." -f $gameExitCode)}
}while($failure)
