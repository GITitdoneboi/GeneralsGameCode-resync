[CmdletBinding()]
param(
    [string]$GameDirectory,
    [string]$InstallRoot=(Join-Path $env:LOCALAPPDATA 'ZeroHourVulkanPrivateLAN'),
    [string]$WidescreenArchive,
    [ValidateSet('Widescreen','None')][string]$VisualAddons='Widescreen',
    [switch]$NoDesktopShortcut
)
$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'Find-ZeroHour.ps1')
. (Join-Path $PSScriptRoot 'Set-VisualAddons.ps1')
function Read-BigUInt32([byte[]]$Bytes,[int]$Offset) {
    if($Offset -lt 0 -or ([long]$Offset+4) -gt $Bytes.LongLength){throw 'Truncated BIG archive index'}
    return (([uint64]$Bytes[$Offset] -shl 24) -bor ([uint64]$Bytes[$Offset+1] -shl 16) -bor ([uint64]$Bytes[$Offset+2] -shl 8) -bor [uint64]$Bytes[$Offset+3])
}
function Test-FullInstallation([string]$Directory) {
    if(!$Directory -or !(Test-Path -LiteralPath $Directory -PathType Container)){return $false}
    foreach($file in 'INIZH.big','WindowZH.big','TexturesZH.big','W3DZH.big','Data\Cursors\sccpointer.ani'){
        if(!(Test-Path -LiteralPath (Join-Path $Directory $file) -PathType Leaf)){return $false}
    }
    return $true
}
function Browse-Game {
    Add-Type -AssemblyName System.Windows.Forms
    $dialog=New-Object Windows.Forms.FolderBrowserDialog
    $dialog.Description='Select the installed Zero Hour directory (contains INIZH.big)'
    $dialog.ShowNewFolderButton=$false
    try{if($dialog.ShowDialog() -eq 'OK'){return $dialog.SelectedPath}}finally{$dialog.Dispose()}
}
function Browse-Archive {
    Add-Type -AssemblyName System.Windows.Forms
    $dialog=New-Object Windows.Forms.OpenFileDialog
    $dialog.Title='Select the original ZeroHourWidescreen.zip'
    $dialog.Filter='Widescreen ZIP (*.zip)|*.zip'
    $dialog.InitialDirectory=Join-Path $env:USERPROFILE 'Downloads'
    try{if($dialog.ShowDialog() -eq 'OK'){return $dialog.FileName}}finally{$dialog.Dispose()}
}
function Get-VerifiedWideArchive {
    foreach($candidate in @($WidescreenArchive,(Join-Path $PSScriptRoot 'ZeroHourWidescreen.zip'),(Join-Path $env:USERPROFILE 'Downloads\ZeroHourWidescreen.zip'),(Join-Path $InstallRoot 'Downloads\ZeroHourWidescreen.zip'))){
        if($candidate -and (Test-Path -LiteralPath $candidate -PathType Leaf) -and (Get-FileHash -LiteralPath $candidate -Algorithm SHA256).Hash -eq $script:WideHash){return (Resolve-Path -LiteralPath $candidate).ProviderPath}
    }
}
Write-Host 'Zero Hour Private LAN - Vulkan x64 experimental preview'
Write-Host 'Looking for installed copies of Zero Hour (EA App, Steam and retail)...'
$interactive=(!$GameDirectory)
if(!$GameDirectory){
    $candidates=@(Find-ZeroHourInstallations | Where-Object {Test-FullInstallation $_})
    if($candidates.Count -eq 1){$GameDirectory=$candidates[0];Write-Host "Automatically located: $GameDirectory"}
    elseif($candidates.Count -gt 1){
        for($i=0;$i -lt $candidates.Count;$i++){Write-Host "$($i+1). $($candidates[$i])"}
        do{
            $answer=Read-Host 'Choose the installation number, or B to browse'
            if($answer -eq 'B'){$GameDirectory=Browse-Game;break}
            $index=0
            if([int]::TryParse($answer,[ref]$index) -and $index -ge 1 -and $index -le $candidates.Count){$GameDirectory=$candidates[$index-1]}
        }while(!$GameDirectory)
    }else{$GameDirectory=Browse-Game}
}
if(!(Test-FullInstallation $GameDirectory)){throw 'Select a complete Zero Hour installation with original BIG files and Data\Cursors.'}
$GameDirectory=(Resolve-Path -LiteralPath $GameDirectory).ProviderPath
$InstallRoot=[IO.Path]::GetFullPath($InstallRoot)
$gameBase=$GameDirectory.TrimEnd('\')
if($InstallRoot.TrimEnd('\').Equals($gameBase,[StringComparison]::OrdinalIgnoreCase) -or
   $InstallRoot.StartsWith($gameBase+'\',[StringComparison]::OrdinalIgnoreCase)){
    throw 'Installation folder must be separate from the original game.'
}
if((Get-Process generalszh -ErrorAction SilentlyContinue | Where-Object {$_.Path -eq (Join-Path $InstallRoot 'bin\generalszh.exe')})){throw 'Close the currently running Vulkan preview before installing.'}
$manifest=Get-Content -LiteralPath (Join-Path $PSScriptRoot 'manifest.json') -Raw | ConvertFrom-Json
foreach($file in $manifest.files){
    $path=Join-Path $PSScriptRoot $file.name
    if(!(Test-Path -LiteralPath $path -PathType Leaf) -or (Get-FileHash -LiteralPath $path).Hash -ne $file.sha256){throw "Release verification failed: $($file.name)"}
}
# Proprietary visual assets are acquired separately from the author's source.
$archive=$null
if($VisualAddons -eq 'Widescreen'){
    $archive=Get-VerifiedWideArchive
    if(!$archive -and !$interactive){throw 'Provide the verified original ZeroHourWidescreen.zip via -WidescreenArchive.'}
    if(!$archive){
        Write-Host 'Widescreen is selected by default. Download the original mod ZIP from the author page; it will be verified and installed automatically.'
        Write-Host "Download: $script:WideUrl"
        Start-Process 'https://www.moddb.com/addons/start/58972'
        do{
            $choice=Read-Host 'Press Enter after downloading, B to browse for ZIP, or N to install without widescreen'
            if($choice -eq 'N'){$VisualAddons='None';break}
            if($choice -eq 'B'){$WidescreenArchive=Browse-Archive}
            $archive=Get-VerifiedWideArchive
            if(!$archive){Write-Host 'Original archive not found or checksum differs. Keep the original filename, or browse for it.'}
        }while(!$archive)
    }
}
$visualDir=Join-Path $InstallRoot 'Visuals'
$userDir=Join-Path $InstallRoot 'UserData'
$bin=Join-Path $InstallRoot 'bin'
New-Item -ItemType Directory -Path $visualDir,$userDir,$bin -Force | Out-Null
$widePack=Join-Path $visualDir 'Widescreen.big'
if($VisualAddons -eq 'Widescreen'){
    $temp=Join-Path $visualDir ('Widescreen-'+[guid]::NewGuid().ToString('N')+'.tmp')
    try{
        New-PrivateVisualPack $temp $archive
        Move-Item -LiteralPath $temp -Destination $widePack -Force
        $cache=Join-Path $InstallRoot 'Downloads'
        New-Item -ItemType Directory -Path $cache -Force | Out-Null
        $cacheZip=Join-Path $cache 'ZeroHourWidescreen.zip'
        if($archive -ne $cacheZip){Copy-Item -LiteralPath $archive -Destination $cacheZip -Force}
    }finally{if(Test-Path -LiteralPath $temp){Remove-Item -LiteralPath $temp -Force}}
}else{
    if(Test-Path -LiteralPath $widePack){Remove-Item -LiteralPath $widePack -Force}
}
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'generalszh.exe') -Destination (Join-Path $bin 'generalszh.exe.new') -Force
Move-Item -LiteralPath (Join-Path $bin 'generalszh.exe.new') -Destination (Join-Path $bin 'generalszh.exe') -Force
foreach($name in 'Launch-ZeroHour-Vulkan.cmd','Launch-ZeroHour-Reconnect-Preview.cmd','README.txt','LICENSE.md','THIRD_PARTY_NOTICES.md','manifest.json'){
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot $name) -Destination (Join-Path $InstallRoot $name) -Force
}
Set-Content -LiteralPath (Join-Path $InstallRoot 'game-directory.txt') -Value ('"'+$GameDirectory+'"') -Encoding Default
$path=Join-Path $userDir 'Options.ini'
$encoding=[Text.Encoding]::GetEncoding(28591)
$original=if(Test-Path -LiteralPath $path){$encoding.GetString([IO.File]::ReadAllBytes($path))}else{''}
$new=$original
$nl=[Environment]::NewLine
if($new.Length -gt 0 -and !$new.EndsWith([string][char]10)){$new+=$nl}
foreach($key in 'ScreenEdgeScrollEnabledInWindowedApp','CursorCaptureEnabledInWindowedGame'){
    $pattern='(?im)^[ \t]*'+[regex]::Escape($key)+'[ \t]*=[^\r\n]*'
    if([regex]::IsMatch($new,$pattern)){$new=[regex]::Replace($new,$pattern,"$key = yes")}
    else{$new+="$key = yes"+$nl}
}
if($VisualAddons -eq 'Widescreen' -and $new -notmatch '(?im)^[ \t]*Resolution[ \t]*='){$new+='Resolution = 1920 1080'+$nl}
if($new -ne $original){
    if(Test-Path -LiteralPath $path){Copy-Item -LiteralPath $path -Destination ($path+'.before-install-'+[guid]::NewGuid().ToString('N').Substring(0,8)+'.bak')}
    [IO.File]::WriteAllBytes($path,$encoding.GetBytes($new))
}
if(!$NoDesktopShortcut){
    try{
        $w=New-Object -ComObject WScript.Shell
        $s=$w.CreateShortcut((Join-Path ($w.SpecialFolders.Item('Desktop')) 'Zero Hour Vulkan Private LAN.lnk'))
        $s.TargetPath=Join-Path $InstallRoot 'Launch-ZeroHour-Vulkan.cmd'
        $s.WorkingDirectory=$InstallRoot
        $s.IconLocation=(Join-Path $bin 'generalszh.exe')+',0'
        $s.Save()
        $r=$w.CreateShortcut((Join-Path ($w.SpecialFolders.Item('Desktop')) 'Zero Hour Reconnect Preview.lnk'))
        $r.TargetPath=Join-Path $InstallRoot 'Launch-ZeroHour-Reconnect-Preview.cmd'
        $r.WorkingDirectory=$InstallRoot
        $r.IconLocation=(Join-Path $bin 'generalszh.exe')+',0'
        $r.Save()
    }catch{Write-Warning 'Desktop shortcut could not be created; use launcher in the installation directory.'}
}
Write-Host "Installation complete: $InstallRoot"
Write-Host "Visual add-on: $VisualAddons (ControlBar HD not included)"
Write-Host "Launch: $InstallRoot\Launch-ZeroHour-Vulkan.cmd"
