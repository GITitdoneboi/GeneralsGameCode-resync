[CmdletBinding()]
param(
    [string]$SessionCode,
    [switch]$NewCode,
    [ValidateRange(1024,65535)][int]$Port=38088,
    [ValidateRange(0,2147483647)][int]$FaultFrame=0,
    [string]$RuntimeDirectory,
    [string]$Executable,
    [string]$UserDataDirectory,
    [switch]$Fullscreen
)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
if(!$RuntimeDirectory){$RuntimeDirectory=Join-Path $root 'build\graphical-runtime'}
if(!$Executable){$Executable=Join-Path $root 'build\resync\GeneralsMD\generalszh.exe'}
if(!$UserDataDirectory){$UserDataDirectory=Join-Path $root 'build\private-lan-userdata'}
if($NewCode -and $SessionCode){throw 'Choose either -NewCode or -SessionCode.'}
if($NewCode){$SessionCode=[Guid]::NewGuid().ToString('N')}
if(!$SessionCode){$SessionCode=Read-Host 'Enter the shared 32-character LAN recovery session code'}
if($SessionCode -notmatch '^[0-9a-fA-F]{32}$'){throw 'Session code must be exactly 32 hexadecimal characters.'}
$SessionCode=$SessionCode.ToLowerInvariant()
if(!(Test-Path -LiteralPath $RuntimeDirectory -PathType Container)){throw "Graphical game runtime is not staged: $RuntimeDirectory"}
if(!(Test-Path -LiteralPath $Executable -PathType Leaf)){throw "Build the patched game first: $Executable"}
$RuntimeDirectory=(Resolve-Path -LiteralPath $RuntimeDirectory).Path
$Executable=(Resolve-Path -LiteralPath $Executable).Path
if(!(Get-ChildItem -LiteralPath $RuntimeDirectory -Filter '*.big' -File)){throw 'Runtime must contain legally installed Zero Hour game data.'}
# Headless debug dependency is intentionally NOT a renderer. Never launch it as a game.
$imports=[Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($Executable))
if($imports -match 'd3dx8d\.dll'){
    $dx=Join-Path $RuntimeDirectory 'd3dx8d.dll'
    if(!(Test-Path -LiteralPath $dx -PathType Leaf)){throw 'This build needs genuine Microsoft D3DX8 debug SDK support. Use a supported MSVC build or a verified SDK dependency.'}
    $dxText=[Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($dx))
    if($dxText.Contains('Unexpected D3DX call')){throw 'Headless D3DX test guard detected. It cannot render the game.'}
}
$destination=Join-Path $RuntimeDirectory 'generalszh-private-lan.exe'
if($Executable -ne $destination){Copy-Item -LiteralPath $Executable -Destination $destination -Force}
New-Item -ItemType Directory -Path $UserDataDirectory -Force | Out-Null
$UserDataDirectory=(Resolve-Path -LiteralPath $UserDataDirectory).Path
New-Item -ItemType Directory -Path (Join-Path $UserDataDirectory 'Save') -Force | Out-Null
$envNames=@('GENERALS_RESYNC_PRIVATE_TOKEN','GENERALS_RESYNC_PRIVATE_PORT','GENERALS_RESYNC_PRIVATE_USERDATA','GENERALS_RESYNC_PRIVATE_FAULT_FRAME','GENERALS_RESYNC_PRIVATE_REQUESTED','GENERALS_RESYNC_PRIVATE_FAILED')
$envNames+=@(Get-ChildItem Env: | Where-Object Name -like 'GENERALS_RESYNC_TEST_*' | Select-Object -ExpandProperty Name)
$saved=@{}
foreach($name in $envNames){$saved[$name]=[Environment]::GetEnvironmentVariable($name,'Process');[Environment]::SetEnvironmentVariable($name,$null,'Process')}
try {
    $env:GENERALS_RESYNC_PRIVATE_TOKEN=$SessionCode
    $env:GENERALS_RESYNC_PRIVATE_PORT=[string]$Port
    $env:GENERALS_RESYNC_PRIVATE_USERDATA=$UserDataDirectory
    if($FaultFrame){$env:GENERALS_RESYNC_PRIVATE_FAULT_FRAME=[string]$FaultFrame}
    if($NewCode){Write-Host "Share this private session code with your friend: $SessionCode"}
    Write-Host "Experimental two-player LAN recovery enabled; TCP port $Port."
    Write-Host "Re-sync logs (UTC timestamps): $(Join-Path $UserDataDirectory 'private-resync-*.txt')"
    if($FaultFrame){Write-Warning "Deliberate client-side mismatch scheduled at simulation frame $FaultFrame."}
    $gameArgs=@('-useCwd')
    if(!$Fullscreen){$gameArgs+='-win'}
    Start-Process -FilePath $destination -WorkingDirectory $RuntimeDirectory -ArgumentList $gameArgs -PassThru
}
finally {
    foreach($name in $envNames){[Environment]::SetEnvironmentVariable($name,$saved[$name],'Process')}
}
