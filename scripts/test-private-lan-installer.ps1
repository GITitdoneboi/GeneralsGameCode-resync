[CmdletBinding()]
param([Parameter(Mandatory=$true)][string]$PackageDirectory)
$ErrorActionPreference='Stop'
$PackageDirectory=(Resolve-Path -LiteralPath $PackageDirectory).ProviderPath
. (Join-Path $PackageDirectory 'Find-ZeroHour.ps1')
$manifest=Get-Content (Join-Path $PackageDirectory 'manifest.json') -Raw | ConvertFrom-Json
if($manifest.requiresLegacySdk -ne $false){throw 'Use the SDK-free candidate for installer tests'}
$expected=$manifest.files.'generalszh-private-lan.exe'
$root=Join-Path ([IO.Path]::GetTempPath()) ('ZHIT-'+[guid]::NewGuid().ToString('N').Substring(0,8))
try {
    $vendor=Join-Path $root 'EA Games'
    $launcher=Join-Path $vendor 'Command and Conquer Generals Zero Hour'
    $game=Join-Path $launcher 'Command and Conquer Generals Zero Hour'
    $desktop=Join-Path $root 'Simulated Desktop'
    New-Item -ItemType Directory -Path $game,$desktop -Force|Out-Null
    'ORIGINAL DATA' | Set-Content (Join-Path $game 'INIZH.big') -Encoding ascii
    'ORIGINAL LOADER' | Set-Content (Join-Path $game 'generals.exe') -Encoding ascii
    'NOT GAME DATA' | Set-Content (Join-Path $launcher 'generals.exe') -Encoding ascii
    $originalData=(Get-FileHash (Join-Path $game 'INIZH.big')).Hash
    $originalExe=(Get-FileHash (Join-Path $game 'generals.exe')).Hash
    $found=@(Find-ZeroHourInstallations -AdditionalRoots @($vendor,$launcher,$game) -SkipSystemDiscovery)
    if($found.Count -ne 1 -or $found[0] -ne $game){throw 'Nested EA discovery or deduplication failed'}
    'DETECT_NESTED_EA_PASS'
    $steam=Join-Path $root 'Steam'
    $library=Join-Path $root 'Steam Library'
    $steamGame=Join-Path $library 'steamapps\common\Command and Conquer Generals Zero Hour'
    New-Item -ItemType Directory -Path (Join-Path $steam 'steamapps'),$steamGame -Force|Out-Null
    Copy-Item (Join-Path $game 'INIZH.big'),(Join-Path $game 'generals.exe') -Destination $steamGame
    $line=' "path" "'+$library.Replace('\','\\')+'"'
    @('"libraryfolders"','{',' "1"',' {',$line,' }','}') | Set-Content (Join-Path $steam 'steamapps\libraryfolders.vdf') -Encoding ascii
    $libraries=@(Get-SteamLibraryRoots $steam)
    if($libraries -notcontains $library){throw 'Steam secondary library parser failed'}
    $found=@(Find-ZeroHourInstallations -AdditionalRoots @($vendor,(Join-Path $library 'steamapps\common')) -SkipSystemDiscovery)
    if($found.Count -ne 2 -or $found -notcontains $game -or $found -notcontains $steamGame){throw 'Multiple-install discovery failed'}
    'DETECT_STEAM_MULTIPLE_PASS'
    # Do not touch the actual desktop or game installation.
    $installer=Join-Path $PackageDirectory 'Install-Private-LAN.ps1'
    $linkName='Play Zero Hour - Private LAN.lnk'
    $dest=Join-Path $game 'PrivateLANRecovery'
    $desktopLink=Join-Path $desktop $linkName
    $shell=New-Object -ComObject WScript.Shell
    function Assert-Installed([string]$Camera){
        if((Get-FileHash (Join-Path $dest 'generalszh-private-lan.exe')).Hash -ne $expected){throw 'Installed binary hash mismatch'}
        if((Get-FileHash (Join-Path $game 'INIZH.big')).Hash -ne $originalData -or (Get-FileHash (Join-Path $game 'generals.exe')).Hash -ne $originalExe){throw 'Original game files modified'}
        foreach($link in (Join-Path $dest $linkName),$desktopLink){
            if(!(Test-Path -LiteralPath $link -PathType Leaf)){throw "Missing shortcut: $link"}
            $shortcut=$shell.CreateShortcut($link)
            if($shortcut.TargetPath -ne (Join-Path $dest 'generalszh-private-lan.exe') -or $shortcut.WorkingDirectory -ne $game -or $shortcut.Arguments -notmatch '(^|\s)-useCwd(\s|$)'){throw "Incorrect shortcut: $link"}
            if(($shortcut.Arguments -match '(^|\s)-lanview600(\s|$)') -ne ($Camera -eq '600')){throw 'Incorrect camera flag'}
        }
        if(Test-Path (Join-Path $game 'Data\INI\GameData.ini')){throw 'Installer changed game rules'}
    }
    & $installer -GameDirectory $game -CameraHeight Default -DesktopShortcutDirectory $desktop
    Assert-Installed Default
    'INSTALL_DEFAULT_DESKTOP_PASS'
    & $installer -GameDirectory $game -CameraHeight 600 -DesktopShortcutDirectory $desktop
    Assert-Installed 600
    if(@(Get-ChildItem -LiteralPath $game -Directory -Filter 'PrivateLANRecovery.backup-*').Count -ne 1){throw 'Previous installation not preserved'}
    if(@(Get-ChildItem -LiteralPath $desktop -Filter '*.lnk').Count -ne 1){throw 'Desktop shortcut duplicated on upgrade'}
    'UPGRADE_CAMERA_600_DESKTOP_PASS'
    # Preserve a pre-existing shortcut when a second installation is chosen.
    & $installer -GameDirectory $steamGame -CameraHeight Default -DesktopShortcutDirectory $desktop
    Assert-Installed 600
    if(@(Get-ChildItem -LiteralPath $desktop -Filter '*.lnk').Count -ne 2){throw 'Second installation shortcut incorrectly overwritten'}
    & $installer -GameDirectory $steamGame -CameraHeight 600 -DesktopShortcutDirectory $desktop
    if(@(Get-ChildItem -LiteralPath $desktop -Filter "*.lnk").Count -ne 2){throw "Second installation upgrade duplicated shortcut"}
    'MULTIPLE_INSTALL_SHORTCUT_PASS'
    'SEAMLESS_INSTALLER_ALL_PASS'
}finally{
    if(Test-Path -LiteralPath $root){Remove-Item -LiteralPath $root -Recurse -Force}
}
