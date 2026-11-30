[CmdletBinding()]
param(
    [string]$SessionCode,
    [switch]$NewCode,
    [ValidateRange(1024,65535)][int]$Port=38088,
    [ValidateRange(0,2147483647)][int]$FaultFrame=0,
    [switch]$Fullscreen,
    [string]$UserDataDirectory
)
$ErrorActionPreference='Stop'
$game=Split-Path $PSScriptRoot -Parent
if(!(Test-Path -LiteralPath (Join-Path $game 'INIZH.big'))){throw 'Place this installed patch inside your Zero Hour folder using Install-Private-LAN.cmd.'}
$exe=Join-Path $PSScriptRoot 'generalszh-private-lan.exe'
$manifest=Get-Content -LiteralPath (Join-Path $PSScriptRoot 'manifest.json') -Raw|ConvertFrom-Json
$sdkFree=($manifest.requiresLegacySdk -is [bool] -and $manifest.requiresLegacySdk -eq $false)
$files=@('generalszh-private-lan.exe')
if(!$sdkFree){$files+='libwinpthread-1.dll'}
foreach($file in $files){
    $path=Join-Path $PSScriptRoot $file
    if(!(Test-Path -LiteralPath $path) -or (Get-FileHash -LiteralPath $path).Hash -ne $manifest.files.PSObject.Properties[$file].Value){throw "Patch file missing or altered: $file. Reinstall the patch."}
}
if(!$sdkFree){
    $dx=Join-Path $PSScriptRoot 'd3dx8d.dll'
    if(!(Test-Path -LiteralPath $dx) -or (Get-FileHash -LiteralPath $dx).Hash -ne 'F6E4B6004BA3A6AA8D47F5D273E668123891DA09DD3D907CE29D4AAAE8BA984E'){throw 'Verified Microsoft SDK DLL missing. Reinstall the patch.'}
}
if($NewCode -and $SessionCode){throw 'Use either -NewCode or -SessionCode.'}
if($NewCode){$SessionCode=[Guid]::NewGuid().ToString('N')}
if(!$SessionCode){$SessionCode=Read-Host 'Enter host session code (32 hexadecimal characters)'}
if($SessionCode -notmatch '^[0-9a-fA-F]{32}$'){throw 'Invalid 32-character session code.'}
if(!$UserDataDirectory){$UserDataDirectory=Join-Path $env:LOCALAPPDATA 'ZeroHourPrivateLAN\UserData'}
New-Item -ItemType Directory -Path (Join-Path $UserDataDirectory 'Save') -Force|Out-Null
$UserDataDirectory=(Resolve-Path -LiteralPath $UserDataDirectory).Path
$envNames=@('GENERALS_RESYNC_PRIVATE_TOKEN','GENERALS_RESYNC_PRIVATE_PORT','GENERALS_RESYNC_PRIVATE_USERDATA','GENERALS_RESYNC_PRIVATE_FAULT_FRAME','GENERALS_RESYNC_PRIVATE_REQUESTED','GENERALS_RESYNC_PRIVATE_FAILED')
$envNames+=@(Get-ChildItem Env:|Where-Object Name -like 'GENERALS_RESYNC_TEST_*'|Select-Object -ExpandProperty Name)
$saved=@{}
foreach($name in $envNames){$saved[$name]=[Environment]::GetEnvironmentVariable($name,'Process');[Environment]::SetEnvironmentVariable($name,$null,'Process')}
try {
    $env:GENERALS_RESYNC_PRIVATE_TOKEN=$SessionCode.ToLowerInvariant()
    $env:GENERALS_RESYNC_PRIVATE_PORT=[string]$Port
    $env:GENERALS_RESYNC_PRIVATE_USERDATA=$UserDataDirectory
    if($FaultFrame){$env:GENERALS_RESYNC_PRIVATE_FAULT_FRAME=[string]$FaultFrame}
    if($NewCode){Write-Host "Share this code privately with the client: $SessionCode"}
    Write-Host "Recovery enabled on private two-player LAN. TCP port $Port."
    Write-Host "Log directory: $UserDataDirectory"
    if($FaultFrame){Write-Warning "Deliberate client-side fault at simulation frame $FaultFrame."}
    $argsList=@('-useCwd','-novideo','-noshellmap')
    if(!$Fullscreen){$argsList+='-win'}
    Start-Process -FilePath $exe -WorkingDirectory $game -ArgumentList $argsList -PassThru
} finally {
    foreach($name in $envNames){[Environment]::SetEnvironmentVariable($name,$saved[$name],'Process')}
}
