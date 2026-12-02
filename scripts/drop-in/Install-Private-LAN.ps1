[CmdletBinding()]
param(
    [string]$GameDirectory,
    [ValidateSet('Default','600')][string]$CameraHeight,
    [string]$SdkArchive,[switch]$DownloadSdk,
    [switch]$NoDesktopShortcut,[string]$DesktopShortcutDirectory,
    [ValidateSet('None','Widescreen')][string]$VisualAddons='Widescreen',
    [string]$WidescreenArchive,
    [switch]$ElevationChild
)
$ErrorActionPreference='Stop'
$archiveSHA='73F6791E0AE7F8A1D74F71D8EBE517A79C0CBF03FD344424696FD7A3816D2D02'
$dllSHA='F6E4B6004BA3A6AA8D47F5D273E668123891DA09DD3D907CE29D4AAAE8BA984E'
$uri='https://web.archive.org/web/20040108202259id_/http://download.microsoft.com/download/whistler/dx/8.1/W982KMeXP/EN-US/DX81SDK_FULL.exe'
function Matches-Hash([string]$File,[string]$Hash){
    return ((Test-Path -LiteralPath $File -PathType Leaf) -and ((Get-FileHash -LiteralPath $File -Algorithm SHA256).Hash -eq $Hash))
}
. (Join-Path $PSScriptRoot 'Find-ZeroHour.ps1')
. (Join-Path $PSScriptRoot 'Set-CameraHeight.ps1')
. (Join-Path $PSScriptRoot 'Set-VisualAddons.ps1')
$interactive = !$GameDirectory
function Browse-ZeroHourDirectory {
    Add-Type -AssemblyName System.Windows.Forms
    $dialog=New-Object System.Windows.Forms.FolderBrowserDialog
    try {
        $dialog.Description='Select your Zero Hour installation folder (contains INIZH.big)'
        $dialog.ShowNewFolderButton=$false
        if($dialog.ShowDialog() -eq [Windows.Forms.DialogResult]::OK){return $dialog.SelectedPath}
    } finally {$dialog.Dispose()}
}
if(!$GameDirectory){
    Write-Host 'Looking for installed copies of Zero Hour (EA App, Steam and retail)...'
    $candidates=@(Find-ZeroHourInstallations)
    if($candidates.Count -eq 1){
        $GameDirectory=$candidates[0]
        Write-Host "Found: $GameDirectory"
    }elseif($candidates.Count -gt 1){
        Write-Host 'Multiple Zero Hour installations were found:'
        for($i=0;$i -lt $candidates.Count;$i++){Write-Host "$($i+1). $($candidates[$i])"}
        do {
            $answer=Read-Host 'Choose an installation number, B to browse, or Q to cancel'
            $index=0
            if($answer -eq 'Q'){return}
            if($answer -eq 'B'){$GameDirectory=Browse-ZeroHourDirectory;if(!$GameDirectory){return};break}
            if([int]::TryParse($answer,[ref]$index) -and $index -ge 1 -and $index -le $candidates.Count){
                $GameDirectory=$candidates[$index-1]
            }
        }while(!$GameDirectory)
    }else{
        Write-Host 'No installation was found automatically. Select your game folder.'
        $GameDirectory=Browse-ZeroHourDirectory
        if(!$GameDirectory){return}
    }
}
$GameDirectory=(Resolve-Path -LiteralPath $GameDirectory.Trim('"')).ProviderPath
if(!(Test-ZeroHourDirectory $GameDirectory)){throw "Not a Zero Hour game folder: $GameDirectory. Select the directory containing INIZH.big and the game executable."}
if(!$CameraHeight){
    $CameraHeight='Default'
    if($interactive){
        Write-Host 'Optional camera setting: update GameData.ini to MaxCameraHeight = 600.0, with a backup.'
        Write-Host 'All recovery-enabled players need matching game data; choose N to leave your current INI unchanged.'
        do {$choice=Read-Host 'Set MaxCameraHeight to 600 in GameData.ini? [Y/N]'}
        while($choice -notmatch '^(?i:y|yes|n|no)$')
        if($choice -match '^(?i:y|yes)$'){$CameraHeight='600'}
    }
}
if($CameraHeight -eq '600'){
    # Validate the editable INI before installing. No writes are made here.
    $null=Get-Camera600Change $GameDirectory
    Write-Host 'Camera choice: set GameData.ini MaxCameraHeight to 600.0 (backup existing file).'
}else{Write-Host 'Camera choice: leave the existing INI unchanged.'}
if(Get-Process 'generalszh-private-lan' -ErrorAction SilentlyContinue){throw 'Close the experimental game before installing/updating.'}
if(!$WidescreenArchive -and (Test-Path -LiteralPath (Join-Path $PSScriptRoot 'ZeroHourWidescreen.zip'))){$WidescreenArchive=Join-Path $PSScriptRoot 'ZeroHourWidescreen.zip'}
if($VisualAddons -eq 'Widescreen'){
    if(!$WidescreenArchive -and $interactive -and !(Test-Path (Join-Path "$env:USERPROFILE\Downloads" 'ZeroHourWidescreen.zip'))){
        Write-Host "Download ZeroHourWidescreen.zip from $script:WideUrl (the original ModDB page). Save it in Downloads."
        Start-Process $script:WideUrl
        $null=Read-Host 'Press Enter after the download finishes'
    }
    $WidescreenArchive=Resolve-VisualZip $WidescreenArchive 'ZeroHourWidescreen.zip' $script:WideHash $script:WideUrl $false
}
if($VisualAddons -eq 'Widescreen'){Write-Host 'Widescreen changes UI layouts; use matching widescreen selection on all re-sync peers. Camera height remains separate.'}
$manifest=Get-Content -LiteralPath (Join-Path $PSScriptRoot 'manifest.json') -Raw | ConvertFrom-Json
$sdkFree=($manifest.requiresLegacySdk -is [bool] -and $manifest.requiresLegacySdk -eq $false)
$files=@('generalszh-private-lan.exe','README.txt','LICENSE.md')
if(!$sdkFree){$files+=@('libwinpthread-1.dll','LICENSE-winpthreads.txt')}
foreach($file in $files){
    $expected=$manifest.files.PSObject.Properties[$file].Value
    if(!$expected -or !(Matches-Hash (Join-Path $PSScriptRoot $file) $expected)){throw "Package validation failed: $file"}
}
$dest=Join-Path $GameDirectory 'PrivateLANRecovery'
$stage=Join-Path $GameDirectory ('.PrivateLANRecovery.install-'+[Guid]::NewGuid().ToString('N').Substring(0,8))
$backup=$null
$shortcutName='Play Zero Hour - Private LAN.lnk'
function Set-WindowedScrollOptions {
    # Only the invoking user writes their own options, never the elevated child.
    if($ElevationChild){return}
    $folder=Join-Path $env:LOCALAPPDATA 'ZeroHourPrivateLAN\UserData'
    New-Item -ItemType Directory -Force -Path $folder|Out-Null
    $path=Join-Path $folder 'Options.ini'
    $encoding=[Text.Encoding]::GetEncoding(28591)
    $exists=Test-Path -LiteralPath $path -PathType Leaf
    $original=''
    if($exists){$original=$encoding.GetString([IO.File]::ReadAllBytes($path))}
    $new=$original
    $newline=[Environment]::NewLine
    if($original.Contains([string][char]10) -and !$original.Contains([string][char]13)){$newline=[string][char]10}
    foreach($key in 'ScreenEdgeScrollEnabledInWindowedApp','CursorCaptureEnabledInWindowedGame'){
        $pattern='(?im)^[ \t]*'+[regex]::Escape($key)+'[ \t]*=[^\r\n]*'
        if([regex]::IsMatch($new,$pattern)){$new=[regex]::Replace($new,$pattern,"$key = yes")}
        else{
            if($new.Length -gt 0 -and !$new.EndsWith([string][char]10)){$new+=$newline}
            $new+="$key = yes"+$newline
        }
    }
    # Default new widescreen profiles only; never override a chosen resolution.
    if($VisualAddons -eq 'Widescreen' -and $new -notmatch '(?im)^[ \t]*Resolution[ \t]*='){
        if($new.Length -gt 0 -and !$new.EndsWith([string][char]10)){$new+=$newline}
        $new+='Resolution = 1920 1080'+$newline
    }
    if($new -ne $original){
        $tag=[guid]::NewGuid().ToString('N').Substring(0,8)
        if($exists){Copy-Item -LiteralPath $path -Destination ($path+'.before-window-scroll-'+$tag+'.bak')}
        [IO.File]::WriteAllBytes($path,$encoding.GetBytes($new))
    }
    Write-Host "Windowed edge scrolling and game cursor capture enabled: $path"
}
function Add-DesktopShortcut {
    if($NoDesktopShortcut){return}
    if(!$DesktopShortcutDirectory){
        $DesktopShortcutDirectory=[Environment]::GetFolderPath([Environment+SpecialFolder]::DesktopDirectory)
    }
    if(!$DesktopShortcutDirectory -or !(Test-Path -LiteralPath $DesktopShortcutDirectory -PathType Container)){
        Write-Warning 'Desktop folder unavailable; use the shortcut inside PrivateLANRecovery instead.'
        return
    }
    $localShortcut=Join-Path $dest $shortcutName
    $desktopShortcut=Join-Path $DesktopShortcutDirectory $shortcutName
    try {
        if(Test-Path -LiteralPath $desktopShortcut -PathType Leaf){
            $previous=(New-Object -ComObject WScript.Shell).CreateShortcut($desktopShortcut)
            if($previous.TargetPath -ne (Join-Path $dest 'generalszh-private-lan.exe')){
                # Preserve an unrelated shortcut or one for another installation.
                # Reuse any existing shortcut that points to this installation.
                $shell=New-Object -ComObject WScript.Shell
                $matching=Get-ChildItem -LiteralPath $DesktopShortcutDirectory -Filter 'Play Zero Hour - Private LAN*.lnk' -File |
                    Where-Object { $shell.CreateShortcut($_.FullName).TargetPath -eq (Join-Path $dest 'generalszh-private-lan.exe') } |
                    Select-Object -First 1
                if($matching){$desktopShortcut=$matching.FullName}
                else{$desktopShortcut=Join-Path $DesktopShortcutDirectory ('Play Zero Hour - Private LAN ('+[guid]::NewGuid().ToString('N').Substring(0,8)+').lnk')}
            }
        }
        Copy-Item -LiteralPath $localShortcut -Destination $desktopShortcut -Force
        Write-Host "Desktop shortcut: $desktopShortcut"
    }catch{Write-Warning "Could not create desktop shortcut: $_. Open $localShortcut instead."}
}
# Test write access to the actual installation before changing anything.
$probe=Join-Path $GameDirectory ('.PrivateLANRecovery.write-test-'+[guid]::NewGuid().ToString('N').Substring(0,8))
$needsElevation=$false
try {
    $stream=[IO.File]::Open($probe,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None)
    $stream.Dispose()
    Remove-Item -LiteralPath $probe -Force
}catch [UnauthorizedAccessException]{$needsElevation=$true}
if($needsElevation){
    if($ElevationChild){throw "No write access to $GameDirectory even with elevation."}
    Write-Host 'Windows requires administrator permission to install in this folder.'
    # The elevated child installs only; the original user creates their desktop shortcut.
    $argsList=@('-NoProfile','-ExecutionPolicy','Bypass','-File',('"'+$PSCommandPath+'"'),
        '-GameDirectory',('"'+$GameDirectory.TrimEnd('\')+'"'),'-CameraHeight',$CameraHeight,
        '-NoDesktopShortcut','-ElevationChild','-VisualAddons',$VisualAddons)
    if($WidescreenArchive){$argsList+=@('-WidescreenArchive',('"'+$WidescreenArchive+'"'))}
    if($SdkArchive){$argsList+=@('-SdkArchive',('"'+(Resolve-Path -LiteralPath $SdkArchive).ProviderPath+'"'))}
    if($DownloadSdk){$argsList+='-DownloadSdk'}
    $child=Start-Process -FilePath 'powershell.exe' -Verb RunAs -ArgumentList $argsList -Wait -PassThru
    if($child.ExitCode -ne 0 -or !(Matches-Hash (Join-Path $dest 'generalszh-private-lan.exe') $manifest.files.'generalszh-private-lan.exe')){
        throw 'Elevated installation did not complete.'
    }
    Set-WindowedScrollOptions
    Add-DesktopShortcut
    Write-Host 'Private LAN recovery patch installed. Original game executable and BIG archives were not modified.'
    return
}
try {
    New-Item -ItemType Directory -Path $stage -ErrorAction Stop|Out-Null
    foreach($file in $files){Copy-Item -LiteralPath (Join-Path $PSScriptRoot $file) -Destination $stage}
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'manifest.json') -Destination $stage
    # Retain camera backups and restore notes when installing subsequent updates.
    if(Test-Path -LiteralPath $dest -PathType Container){
        Get-ChildItem -LiteralPath $dest -File | Where-Object {
            $_.Name -match '^(GameData\.ini\.before-camera600-[0-9a-f]{8}\.bak|camera-restore-[0-9a-f]{8}\.txt)$' -and
            !($_.Attributes -band [IO.FileAttributes]::ReparsePoint)
        } | ForEach-Object {Copy-Item -LiteralPath $_.FullName -Destination $stage}
    }
    if(!$sdkFree){
    $dx=Join-Path $stage 'd3dx8d.dll'
    # The headless test guard and all unknown DLLs are rejected by exact SHA-256.
    $existing=@((Join-Path $PSScriptRoot 'd3dx8d.dll'),(Join-Path $dest 'd3dx8d.dll'),(Join-Path $GameDirectory 'd3dx8d.dll'))|Where-Object {Matches-Hash $_ $dllSHA}|Select-Object -First 1
    if($existing){Copy-Item -LiteralPath $existing -Destination $dx}
    else {
        $cache=Join-Path $env:LOCALAPPDATA 'ZeroHourPrivateLAN\SDK'
        $cached=Join-Path $cache 'DX81SDK_FULL.exe'
        if(!$SdkArchive -and (Matches-Hash $cached $archiveSHA)){$SdkArchive=$cached}
        if(!$SdkArchive -and !$DownloadSdk){
            Write-Host 'This experimental build requires the original Microsoft DirectX 8.1 SDK runtime (166 MiB archive).'
            Write-Host 'It is extracted locally, not installed system-wide and not shipped in this patch.'
            $choice=Read-Host 'D = download a Microsoft-signed archived SDK; F = select an existing SDK archive; Q = cancel'
            switch($choice.ToUpperInvariant()){
                'D' {$DownloadSdk=$true}
                'F' {
                    Add-Type -AssemblyName System.Windows.Forms
                    $dlg=New-Object System.Windows.Forms.OpenFileDialog
                    $dlg.Filter='Microsoft SDK archive (EXE)|*.exe'
                    if($dlg.ShowDialog() -ne [Windows.Forms.DialogResult]::OK){throw 'SDK selection cancelled.'}
                    $SdkArchive=$dlg.FileName
                }
                default {throw 'Installation cancelled.'}
            }
        }
        if($DownloadSdk -and !$SdkArchive){
            New-Item -ItemType Directory -Path $cache -Force|Out-Null
            if(!(Matches-Hash $cached $archiveSHA)){
                $partial=$cached+'.partial'
                Write-Host 'Downloading the archived original Microsoft SDK; this may take several minutes.'
                & curl.exe --fail --location --retry 3 --retry-delay 3 --connect-timeout 30 --max-time 1200 --continue-at - --output $partial $uri
                if($LASTEXITCODE -ne 0 -or !(Matches-Hash $partial $archiveSHA)){throw 'SDK download or SHA-256 validation failed. Obtain the original Microsoft SDK archive and retry with -SdkArchive.'}
                Move-Item -LiteralPath $partial -Destination $cached -Force
            }
            $SdkArchive=$cached
        }
        if(!$SdkArchive -or !(Matches-Hash $SdkArchive $archiveSHA)){throw 'SDK archive hash is not the verified Microsoft DirectX 8.1 archive.'}
        $sig=Get-AuthenticodeSignature -FilePath $SdkArchive
        if($sig.Status -ne 'Valid' -or $sig.SignerCertificate.Subject -notlike 'CN=Microsoft Corporation,*'){throw 'SDK Microsoft Authenticode signature verification failed.'}
        Add-Type -AssemblyName System.IO.Compression
        Add-Type -AssemblyName System.IO.Compression.FileSystem
        $zip=[IO.Compression.ZipFile]::OpenRead((Resolve-Path -LiteralPath $SdkArchive).Path)
        try {
            $entry=$zip.GetEntry('DXF/System32/d3dx8d.dll')
            if(!$entry -or $entry.Length -ne 693248){throw 'Verified SDK entry not found.'}
            [IO.Compression.ZipFileExtensions]::ExtractToFile($entry,$dx,$false)
        } finally {$zip.Dispose()}
    }
    if(!(Matches-Hash $dx $dllSHA)){throw 'Microsoft graphics DLL verification failed.'}
    }else{
        Write-Host 'SDK-free Microsoft build: no legacy graphics DLL or SDK download needed.'
    }
    # The engine recursively auto-loads *.big; use an explicitly mounted archive
    # with a different extension to avoid affecting retail and backup installs.
    $visualPack=Join-Path $stage 'OptionalVisuals.pack'
    if($VisualAddons -eq 'Widescreen'){
        New-PrivateVisualPack $visualPack $WidescreenArchive
    }
    $shortcut = (New-Object -ComObject WScript.Shell).CreateShortcut((Join-Path $stage 'Play Zero Hour - Private LAN.lnk'))
    $shortcut.TargetPath = Join-Path $dest 'generalszh-private-lan.exe'
    $shortcut.WorkingDirectory = $GameDirectory
    $shortcut.Arguments = '-win -nologo -useCwd'
    if(Test-Path -LiteralPath $visualPack){$shortcut.Arguments+=' -mod "'+(Join-Path $dest 'OptionalVisuals.pack')+'"'}

    $shortcut.Description = 'Play experimental private LAN recovery'
    $shortcut.Save()
    if(Test-Path -LiteralPath $dest){
        $backup=$dest+'.backup-'+(Get-Date -Format 'yyyyMMdd-HHmmss')+'-'+[Guid]::NewGuid().ToString('N').Substring(0,8)
        Move-Item -LiteralPath $dest -Destination $backup
    }
    try {Move-Item -LiteralPath $stage -Destination $dest}
    catch {
        if($backup -and !(Test-Path -LiteralPath $dest)){Move-Item -LiteralPath $backup -Destination $dest}
        throw
    }
    # Preserve old visual packs but prevent recursive BIG discovery.
    Get-ChildItem -LiteralPath $GameDirectory -Directory -Filter 'PrivateLANRecovery.backup-*' |
        Where-Object { !($_.Attributes -band [IO.FileAttributes]::ReparsePoint) } |
        ForEach-Object {
            $legacy=Join-Path $_.FullName 'OptionalVisuals.big'
            if(Test-Path -LiteralPath $legacy -PathType Leaf){
                $disabled=$legacy+'.disabled-'+[guid]::NewGuid().ToString('N').Substring(0,8)
                Move-Item -LiteralPath $legacy -Destination $disabled
                Write-Host "Disabled legacy visual archive: $disabled"
            }
        }
    if($CameraHeight -eq '600'){Set-ZeroHourCamera600 $GameDirectory $dest}
    Set-WindowedScrollOptions
    Add-DesktopShortcut
    Write-Host 'Private LAN recovery patch installed. Original game executable and BIG archives were not modified.'
    Write-Host "Open: $(Join-Path $dest 'Play Zero Hour - Private LAN.lnk')"
    if($backup){Write-Host "Previous patch preserved: $backup"}
} finally {
    if(Test-Path -LiteralPath $stage){Remove-Item -LiteralPath $stage -Recurse -Force}
}
