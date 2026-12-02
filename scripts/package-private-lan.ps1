[CmdletBinding()]
param(
    [string]$Binary,
    [string]$Pthread,
    [string]$PthreadLicense,
    [string]$OutputDirectory,
    [switch]$SdkFree
)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
if(!$Binary){$Binary=Join-Path $root 'build\resync\GeneralsMD\generalszh.exe'}
if(!$Pthread){$Pthread='C:\msys64\mingw32\bin\libwinpthread-1.dll'}
if(!$PthreadLicense){$PthreadLicense='C:\msys64\mingw32\share\licenses\libwinpthread\COPYING'}
if(!$OutputDirectory){$OutputDirectory=Join-Path $root 'build\packages'}
$commit=(& git -C $root rev-parse HEAD).Trim()
if($LASTEXITCODE -ne 0){throw 'Cannot identify source revision.'}
& git -C $root diff --quiet HEAD -- .
if($LASTEXITCODE -ne 0){throw 'Commit tracked changes before packaging, so source.zip matches the package.'}
$required=@($Binary)
if(!$SdkFree){$required+=@($Pthread,$PthreadLicense)}
foreach($f in $required){if(!(Test-Path -LiteralPath $f -PathType Leaf)){throw "Required file not found: $f"}}
$imports=[Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes((Resolve-Path -LiteralPath $Binary).Path))
if($SdkFree){
    & python (Join-Path $PSScriptRoot 'inspect-private-lan-imports.py') (Resolve-Path -LiteralPath $Binary).Path --sdk-free
    if($LASTEXITCODE -ne 0){throw 'SDK-free PE import audit failed'}
}else{
    if($imports -notmatch 'd3dx8d\.dll' -or $imports -notmatch 'libwinpthread-1\.dll'){throw 'This packaging script is for the validated GNU Windows build.'}
}
$version=$commit.Substring(0,9)
New-Item -ItemType Directory -Path $OutputDirectory -Force|Out-Null
$OutputDirectory=(Resolve-Path -LiteralPath $OutputDirectory).Path
$stage=Join-Path $OutputDirectory ("ZeroHour-PrivateLAN-$version")
$zip=$stage+'.zip'
if(Test-Path $stage){throw "Package staging already exists: $stage. Remove or rename it explicitly before rebuilding."}
if(Test-Path $zip){throw "Package archive already exists: $zip"}
New-Item -ItemType Directory -Path $stage|Out-Null
Copy-Item -Path (Join-Path $PSScriptRoot 'drop-in\*') -Destination $stage
Copy-Item -LiteralPath $Binary -Destination (Join-Path $stage 'generalszh-private-lan.exe')
if($SdkFree){
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'drop-in-msvc-readme.txt') -Destination (Join-Path $stage 'README.txt') -Force
}else{
    Copy-Item -LiteralPath $Pthread -Destination (Join-Path $stage 'libwinpthread-1.dll')
    Copy-Item -LiteralPath $PthreadLicense -Destination (Join-Path $stage 'LICENSE-winpthreads.txt')
}
Copy-Item -LiteralPath (Join-Path $root 'LICENSE.md') -Destination $stage
& git -C $root archive --format=zip "--output=$(Join-Path $stage 'source.zip')" HEAD
if($LASTEXITCODE -ne 0){throw 'Could not create source archive.'}
$hashes=[ordered]@{}
Get-ChildItem -LiteralPath $stage -File | Sort-Object Name|ForEach-Object {$hashes[$_.Name]=(Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash}
[ordered]@{sourceRevision=$commit;requiresLegacySdk=(!$SdkFree.IsPresent);files=$hashes}|ConvertTo-Json -Depth 4|Set-Content (Join-Path $stage 'manifest.json') -Encoding ASCII
Compress-Archive -LiteralPath $stage -DestinationPath $zip -CompressionLevel Optimal
Get-FileHash -LiteralPath $zip -Algorithm SHA256
Write-Host "Patch archive: $zip"
Write-Host "Source revision: $commit"
