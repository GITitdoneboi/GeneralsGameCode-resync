[CmdletBinding()]
param([string]$GameDirectory,[string]$SdkArchive,[switch]$DownloadSdk)
$ErrorActionPreference='Stop'
$archiveSHA='73F6791E0AE7F8A1D74F71D8EBE517A79C0CBF03FD344424696FD7A3816D2D02'
$dllSHA='F6E4B6004BA3A6AA8D47F5D273E668123891DA09DD3D907CE29D4AAAE8BA984E'
$uri='https://web.archive.org/web/20040108202259id_/http://download.microsoft.com/download/whistler/dx/8.1/W982KMeXP/EN-US/DX81SDK_FULL.exe'
function Matches-Hash([string]$File,[string]$Hash){
    return ((Test-Path -LiteralPath $File -PathType Leaf) -and ((Get-FileHash -LiteralPath $File -Algorithm SHA256).Hash -eq $Hash))
}
if(!$GameDirectory){
    Write-Host 'Select the existing Zero Hour game folder (the folder containing INIZH.big).'
    Add-Type -AssemblyName System.Windows.Forms
    $dialog=New-Object System.Windows.Forms.FolderBrowserDialog
    $dialog.Description='Select your Zero Hour installation folder (contains INIZH.big)'
    $dialog.ShowNewFolderButton=$false
    if($dialog.ShowDialog() -ne [Windows.Forms.DialogResult]::OK){return}
    $GameDirectory=$dialog.SelectedPath
}
$GameDirectory=(Resolve-Path -LiteralPath $GameDirectory.Trim('"')).Path
if(!(Test-Path -LiteralPath (Join-Path $GameDirectory 'INIZH.big') -PathType Leaf)){throw "Not a Zero Hour game folder: $GameDirectory. Select the folder containing INIZH.big."}
if(Get-Process 'generalszh-private-lan' -ErrorAction SilentlyContinue){throw 'Close the experimental game before installing/updating.'}
$manifest=Get-Content -LiteralPath (Join-Path $PSScriptRoot 'manifest.json') -Raw | ConvertFrom-Json
$sdkFree=($manifest.requiresLegacySdk -is [bool] -and $manifest.requiresLegacySdk -eq $false)
$files=@('generalszh-private-lan.exe','README.txt','LICENSE.md','Report-Mismatch.ps1','report-intake.json')
if(!$sdkFree){$files+=@('libwinpthread-1.dll','LICENSE-winpthreads.txt')}
foreach($file in $files){
    $expected=$manifest.files.PSObject.Properties[$file].Value
    if(!$expected -or !(Matches-Hash (Join-Path $PSScriptRoot $file) $expected)){throw "Package validation failed: $file"}
}
$dest=Join-Path $GameDirectory 'PrivateLANRecovery'
$stage=Join-Path $GameDirectory ('.PrivateLANRecovery.install-'+[Guid]::NewGuid().ToString('N'))
$backup=$null
try {
    New-Item -ItemType Directory -Path $stage -ErrorAction Stop|Out-Null
    foreach($file in $files){Copy-Item -LiteralPath (Join-Path $PSScriptRoot $file) -Destination $stage}
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'manifest.json') -Destination $stage
    if(!$sdkFree){
    $dx=Join-Path $stage 'd3dx8d.dll'
    # The headless test guard and all unknown DLLs are rejected by exact SHA-256.
    $existing=@((Join-Path $dest 'd3dx8d.dll'),(Join-Path $GameDirectory 'd3dx8d.dll'))|Where-Object {Matches-Hash $_ $dllSHA}|Select-Object -First 1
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
    $shortcut = (New-Object -ComObject WScript.Shell).CreateShortcut((Join-Path $stage 'Play Zero Hour - Private LAN.lnk'))
    $shortcut.TargetPath = Join-Path $dest 'generalszh-private-lan.exe'
    $shortcut.WorkingDirectory = $GameDirectory
    $shortcut.Arguments = '-win -nologo -noshellmap'
    $shortcut.Description = 'Play experimental private LAN recovery'
    $shortcut.Save()
    $reportShortcut=(New-Object -ComObject WScript.Shell).CreateShortcut((Join-Path $stage 'Submit Mismatch Report.lnk'))
    $reportShortcut.TargetPath=Join-Path $PSHOME 'powershell.exe'
    $reportShortcut.Arguments='-NoProfile -STA -ExecutionPolicy Bypass -File "'+(Join-Path $dest 'Report-Mismatch.ps1')+'"'
    $reportShortcut.WorkingDirectory=$dest
    $reportShortcut.Description='Preview and export a post-match mismatch report'
    $reportShortcut.Save()
    if(Test-Path -LiteralPath $dest){
        $backup=$dest+'.backup-'+(Get-Date -Format 'yyyyMMdd-HHmmss')+'-'+[Guid]::NewGuid().ToString('N').Substring(0,8)
        Move-Item -LiteralPath $dest -Destination $backup
    }
    try {Move-Item -LiteralPath $stage -Destination $dest}
    catch {
        if($backup -and !(Test-Path -LiteralPath $dest)){Move-Item -LiteralPath $backup -Destination $dest}
        throw
    }
    Write-Host 'Private LAN recovery patch installed. Original game files were not modified.'
    Write-Host "Open: $(Join-Path $dest 'Play Zero Hour - Private LAN.lnk')"
    if($backup){Write-Host "Previous patch preserved: $backup"}
} finally {
    if(Test-Path -LiteralPath $stage){Remove-Item -LiteralPath $stage -Recurse -Force}
}
