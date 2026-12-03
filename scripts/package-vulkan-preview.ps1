[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$Binary,
    [Parameter(Mandatory=$true)][string]$RarToolDirectory,
    [Parameter(Mandatory=$true)][string]$OutputDirectory
)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$revision=(& git -C $root rev-parse HEAD).Trim()
if($LASTEXITCODE -ne 0){throw 'Cannot identify revision'}
$dirty=@(& git -C $root status --porcelain --untracked-files=normal)
if($LASTEXITCODE -ne 0 -or $dirty.Count){throw 'Commit all source files before packaging'}
$version=$revision.Substring(0,9)
$prefix="ZeroHour-Vulkan-PrivateLAN-$version"
$Binary=(Resolve-Path $Binary).Path
$RarToolDirectory=(Resolve-Path $RarToolDirectory).Path
$bytes=[IO.File]::ReadAllBytes($Binary)
$pe=[BitConverter]::ToInt32($bytes,60)
if($bytes[0] -ne 77 -or $bytes[1] -ne 90 -or [BitConverter]::ToUInt32($bytes,$pe) -ne 17744 -or [BitConverter]::ToUInt16($bytes,$pe+4) -ne 0x8664){throw 'Expected x64 Windows executable'}
$rar=Join-Path $RarToolDirectory 'Rar.exe'
$unrar=Join-Path $RarToolDirectory 'UnRAR.exe'
$sfx=Join-Path $RarToolDirectory 'Default.SFX'
foreach($file in $rar,$unrar,$sfx){if(!(Test-Path -LiteralPath $file -PathType Leaf)){throw "Missing archiver component: $file"}}
if(Test-Path -LiteralPath $OutputDirectory){throw "Output directory already exists: $OutputDirectory"}
New-Item -ItemType Directory -Path $OutputDirectory|Out-Null
$OutputDirectory=(Resolve-Path $OutputDirectory).Path
$stage=Join-Path $OutputDirectory 'stage'
$dist=Join-Path $OutputDirectory 'dist'
$extract=Join-Path $OutputDirectory 'verified-extraction'
New-Item -ItemType Directory -Path $stage,$dist,$extract|Out-Null
foreach($name in 'Install-ZeroHour-Vulkan.cmd','Install-ZeroHour-Vulkan.ps1','Install-ZeroHour-Vulkan-GUI.ps1','Launch-ZeroHour-Vulkan.cmd','Launch-ZeroHour-Reconnect-Preview.cmd','README.txt'){
    Copy-Item -LiteralPath (Join-Path "$PSScriptRoot\vulkan-release" $name) -Destination $stage
}
foreach($name in 'Find-ZeroHour.ps1','Set-VisualAddons.ps1'){
    Copy-Item -LiteralPath (Join-Path "$PSScriptRoot\drop-in" $name) -Destination $stage
}
foreach($name in 'LICENSE.md','THIRD_PARTY_NOTICES.md'){Copy-Item -LiteralPath (Join-Path $root $name) -Destination $stage}
Copy-Item -LiteralPath $Binary -Destination (Join-Path $stage 'generalszh.exe')
$source=Join-Path $dist "$prefix-source.zip"
& git -C $root archive --format=zip "--output=$source" HEAD
if($LASTEXITCODE -ne 0){throw 'Source archive failed'}
Copy-Item -LiteralPath $source -Destination (Join-Path $stage 'source.zip')
$files=@(Get-ChildItem -LiteralPath $stage -File|Sort-Object Name|ForEach-Object{
    [ordered]@{name=$_.Name;size=$_.Length;sha256=(Get-FileHash -LiteralPath $_.FullName).Hash}
})
[ordered]@{revision=$revision;edition='experimental-x64-vulkan-private-lan';reconnectPreview='opt-in';files=$files}|ConvertTo-Json -Depth 5|Set-Content (Join-Path $stage 'manifest.json') -Encoding ascii
$archive=Join-Path $dist "$prefix.rar"
$setup=Join-Path $dist "$prefix-Setup.exe"
$comment=Join-Path $OutputDirectory 'sfx-comment.txt'
@"
Path=%USERPROFILE%\Downloads\$prefix
Title=Zero Hour Private LAN - Vulkan x64 preview
Text
{
Automatically locates Zero Hour and installs widescreen from a verified original ZIP.
The original game and settings remain separate.
Crash reconnect is opt-in via the separate Reconnect Preview shortcut.
PowerShell execution policy is overridden only for this installer process.
}
Setup=powershell.exe -NoProfile -WindowStyle Hidden -ExecutionPolicy Bypass -File Install-ZeroHour-Vulkan-GUI.ps1
"@|Set-Content -LiteralPath $comment -Encoding ascii
Push-Location $stage
try{
    & $rar a -ma5 -m5 -ep1 $archive '*'
    if($LASTEXITCODE -ne 0){throw 'RAR creation failed'}
    & $rar a -ma5 -m5 -ep1 "-sfx$sfx" "-z$comment" $setup '*'
    if($LASTEXITCODE -ne 0){throw 'SFX creation failed'}
}finally{Pop-Location}
foreach($package in $archive,$setup){
    & $unrar t -inul $package
    if($LASTEXITCODE -ne 0){throw "Archive integrity test failed: $package"}
    $dest=Join-Path $extract ([IO.Path]::GetExtension($package).TrimStart('.'))
    New-Item -ItemType Directory -Path $dest|Out-Null
    & $unrar x -inul -o+ $package ($dest+'\')
    if($LASTEXITCODE -ne 0){throw "Archive extraction failed: $package"}
    $all=@(Get-ChildItem -LiteralPath $stage -File)
    if(@(Get-ChildItem -LiteralPath $dest -File).Count -ne $all.Count){throw 'Extracted file count differs'}
    foreach($file in $all){
        $copy=Join-Path $dest $file.Name
        if(!(Test-Path -LiteralPath $copy -PathType Leaf) -or (Get-FileHash -LiteralPath $copy).Hash -ne (Get-FileHash -LiteralPath $file.FullName).Hash){throw "Extracted file differs: $($file.Name)"}
    }
}
Get-ChildItem -LiteralPath $dist -File|Sort-Object Name|ForEach-Object {"$((Get-FileHash -LiteralPath $_.FullName).Hash) *$($_.Name)"}|Set-Content -LiteralPath (Join-Path $dist "$prefix-SHA256SUMS.txt") -Encoding ASCII
Write-Host "VULKAN_RELEASE_ARCHIVES_VERIFIED revision=$revision output=$dist"