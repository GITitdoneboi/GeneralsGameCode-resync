[CmdletBinding()]
param([Parameter(Mandatory=$true)][string]$PackageDirectory)
$ErrorActionPreference='Stop'
$PackageDirectory=(Resolve-Path -LiteralPath $PackageDirectory).ProviderPath
. (Join-Path $PackageDirectory 'Find-ZeroHour.ps1')
. (Join-Path $PackageDirectory 'Set-CameraHeight.ps1')
$manifest=Get-Content (Join-Path $PackageDirectory 'manifest.json') -Raw | ConvertFrom-Json
if($manifest.requiresLegacySdk -ne $false){throw 'Use the SDK-free candidate for installer tests'}
$expected=$manifest.files.'generalszh-private-lan.exe'
$root=Join-Path ([IO.Path]::GetTempPath()) ('ZHIT-'+[guid]::NewGuid().ToString('N').Substring(0,8))
function Set-BigUInt32([byte[]]$Bytes,[int]$Offset,[uint32]$Value){
    for($i=0;$i -lt 4;$i++){$Bytes[$Offset+$i]=[byte](($Value -shr (24-8*$i)) -band 255)}
}
function New-BigFixture([string]$Path,[byte[]]$Ini){
    $entryName=[Text.Encoding]::ASCII.GetBytes('Data\INI\GameData.ini')
    $start=16+8+$entryName.Length+1
    $bytes=New-Object byte[] ($start+$Ini.Length)
    [Array]::Copy([Text.Encoding]::ASCII.GetBytes('BIGF'),0,$bytes,0,4)
    Set-BigUInt32 $bytes 4 $bytes.Length
    Set-BigUInt32 $bytes 8 1
    Set-BigUInt32 $bytes 12 $start
    Set-BigUInt32 $bytes 16 $start
    Set-BigUInt32 $bytes 20 $Ini.Length
    [Array]::Copy($entryName,0,$bytes,24,$entryName.Length)
    [Array]::Copy($Ini,0,$bytes,$start,$Ini.Length)
    [IO.File]::WriteAllBytes($Path,$bytes)
}
function Assert-Bytes([string]$Path,[byte[]]$Bytes){
    if([Convert]::ToBase64String([IO.File]::ReadAllBytes($Path)) -ne [Convert]::ToBase64String($Bytes)){throw "Unexpected bytes: $Path"}
}
try {
    $vendor=Join-Path $root 'EA Games'
    $launcher=Join-Path $vendor 'Command and Conquer Generals Zero Hour'
    $game=Join-Path $launcher 'Command and Conquer Generals Zero Hour'
    $desktop=Join-Path $root 'Simulated Desktop'
    New-Item -ItemType Directory -Path $game,$desktop -Force|Out-Null
    $encoding=[Text.Encoding]::GetEncoding(28591)
    $packedText="GameData"+[char]13+[char]10+"  MaxCameraHeight = 310.0 ; stock"+[char]13+[char]10+"  OtherSetting = 42"+[char]13+[char]10+"End"+[char]13+[char]10
    $looseText=$packedText.Replace('310.0','450.0').Replace('stock',('custom '+[char]233))
    $packedBytes=$encoding.GetBytes($packedText)
    $looseBytes=$encoding.GetBytes($looseText)
    $loose600=$encoding.GetBytes($looseText.Replace('450.0','600.0'))
    $packed600=$encoding.GetBytes($packedText.Replace('310.0','600.0'))
    New-BigFixture (Join-Path $game 'INIZH.big') $packedBytes
    'ORIGINAL LOADER' | Set-Content (Join-Path $game 'generals.exe') -Encoding ascii
    'NOT GAME DATA' | Set-Content (Join-Path $launcher 'generals.exe') -Encoding ascii
    $ini=Join-Path $game 'Data\INI\GameData.ini'
    New-Item -ItemType Directory (Split-Path $ini -Parent) -Force|Out-Null
    [IO.File]::WriteAllBytes($ini,$looseBytes)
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
    $installer=Join-Path $PackageDirectory 'Install-Private-LAN.ps1'
    $linkName='Play Zero Hour - Private LAN.lnk'
    $dest=Join-Path $game 'PrivateLANRecovery'
    $desktopLink=Join-Path $desktop $linkName
    $shell=New-Object -ComObject WScript.Shell
    function Assert-Installed([string]$Game,[string]$Link){
        $d=Join-Path $Game 'PrivateLANRecovery'
        if((Get-FileHash (Join-Path $d 'generalszh-private-lan.exe')).Hash -ne $expected){throw 'Installed binary hash mismatch'}
        if((Get-FileHash (Join-Path $Game 'INIZH.big')).Hash -ne $originalData -or (Get-FileHash (Join-Path $Game 'generals.exe')).Hash -ne $originalExe){throw 'Original BIG or executable modified'}
        foreach($lnk in (Join-Path $d $linkName),$Link){
            if(!(Test-Path -LiteralPath $lnk -PathType Leaf)){throw "Missing shortcut: $lnk"}
            $shortcut=$shell.CreateShortcut($lnk)
            if($shortcut.TargetPath -ne (Join-Path $d 'generalszh-private-lan.exe') -or $shortcut.WorkingDirectory -ne $Game -or $shortcut.Arguments -notmatch '(^|\s)-useCwd(\s|$)' -or $shortcut.Arguments -match 'lanview'){throw "Incorrect shortcut: $lnk"}
        }
    }
    & $installer -GameDirectory $game -CameraHeight Default -DesktopShortcutDirectory $desktop
    Assert-Installed $game $desktopLink
    Assert-Bytes $ini $looseBytes
    'INSTALL_DEFAULT_DESKTOP_PASS'
    & $installer -GameDirectory $game -CameraHeight 600 -DesktopShortcutDirectory $desktop
    Assert-Installed $game $desktopLink
    Assert-Bytes $ini $loose600
    $backup=@(Get-ChildItem $dest -Filter 'GameData.ini.before-camera600-*.bak')
    if($backup.Count -ne 1){throw 'Missing original INI backup'}
    Assert-Bytes $backup[0].FullName $looseBytes
    if(@(Get-ChildItem -LiteralPath $game -Directory -Filter 'PrivateLANRecovery.backup-*').Count -ne 1){throw 'Previous installation not preserved'}
    if(@(Get-ChildItem -LiteralPath $desktop -Filter '*.lnk').Count -ne 1){throw 'Desktop shortcut duplicated on upgrade'}
    'UPGRADE_LOOSE_CAMERA_600_BACKUP_PASS'
    & $installer -GameDirectory $steamGame -CameraHeight Default -DesktopShortcutDirectory $desktop
    Assert-Installed $game $desktopLink
    $steamIni=Join-Path $steamGame 'Data\INI\GameData.ini'
    if(Test-Path $steamIni){throw 'Default installation improperly created an INI'}
    if(@(Get-ChildItem -LiteralPath $desktop -Filter '*.lnk').Count -ne 2){throw 'Second installation shortcut incorrectly overwritten'}
    $secondLink=(Get-ChildItem $desktop -Filter '*.lnk' | Where-Object Name -ne $linkName).FullName
    & $installer -GameDirectory $steamGame -CameraHeight 600 -DesktopShortcutDirectory $desktop
    Assert-Installed $steamGame $secondLink
    Assert-Bytes $steamIni $packed600
    $backup=@(Get-ChildItem (Join-Path $steamGame 'PrivateLANRecovery') -Filter 'GameData.ini.before-camera600-*.bak')
    if($backup.Count -ne 1){throw 'Missing archived INI backup'}
    Assert-Bytes $backup[0].FullName $packedBytes
    if(@(Get-ChildItem -LiteralPath $desktop -Filter '*.lnk').Count -ne 2){throw 'Second installation upgrade duplicated shortcut'}
    'PACKED_CAMERA_600_EXTRACT_PASS'
    & $installer -GameDirectory $steamGame -CameraHeight 600 -DesktopShortcutDirectory $desktop
    Assert-Bytes $steamIni $packed600
    if(@(Get-ChildItem (Join-Path $steamGame 'PrivateLANRecovery') -Filter 'GameData.ini.before-camera600-*.bak').Count -ne 1){throw 'Already-600 INI backup was not preserved exactly once'}
    $retained=@(Get-ChildItem (Join-Path $steamGame "PrivateLANRecovery") -Filter "GameData.ini.before-camera600-*.bak")
    Assert-Bytes $retained[0].FullName $packedBytes
    'CAMERA_600_IDEMPOTENT_PASS'
    $ambiguous=$encoding.GetBytes($packedText+"MaxCameraHeight = 500.0")
    [IO.File]::WriteAllBytes($steamIni,$ambiguous)
    $failed=$false
    try{$null=Get-Camera600Change $steamGame}catch{$failed=$true}
    if(!$failed){throw 'Ambiguous INI was not rejected'}
    Assert-Bytes $steamIni $ambiguous
    'AMBIGUOUS_CAMERA_INI_REJECTED'
    'SEAMLESS_INSTALLER_ALL_PASS'
}finally{
    if(Test-Path -LiteralPath $root){Remove-Item -LiteralPath $root -Recurse -Force}
}
