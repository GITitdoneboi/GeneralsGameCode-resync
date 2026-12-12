[CmdletBinding()]
param([Parameter(Mandatory=$true)][string]$Binary,[Parameter(Mandatory=$true)][string]$OutputDirectory,[switch]$PlayerOnly)
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$Binary=(Resolve-Path -LiteralPath $Binary).Path
$commit=(& git -C $root rev-parse HEAD).Trim()
if($LASTEXITCODE -ne 0){throw 'Cannot identify source revision'}
& git -C $root diff --quiet HEAD -- .
if($LASTEXITCODE -ne 0){throw 'Commit modifications before packaging'}
$bytes=[IO.File]::ReadAllBytes($Binary)
$pe=[BitConverter]::ToInt32($bytes,60)
if([BitConverter]::ToUInt16($bytes,$pe+4) -ne 0x8664){throw 'Expected Windows x64 executable'}
& python (Join-Path $root 'scripts\inspect-private-lan-imports.py') $Binary --sdk-free
if($LASTEXITCODE -ne 0){throw 'PE import audit failed'}
$version=$commit.Substring(0,9)
New-Item -ItemType Directory -Force $OutputDirectory|Out-Null
$stage=Join-Path $OutputDirectory "Operation-Salvage-USA5-LAN-Test-$version"
$zip=$stage+$(if($PlayerOnly){'-Player.zip'}else{'.zip'})
if((Test-Path $stage) -or (Test-Path $zip)){throw 'Staging or archive already exists'}
New-Item -ItemType Directory $stage|Out-Null
Copy-Item (Join-Path $PSScriptRoot 'lan-release\*') $stage
Copy-Item (Join-Path $root 'scripts\drop-in\Find-ZeroHour.ps1') $stage
# TheSuperHackers @feature Copilot 12/12/2026 Include the experimental read-only diagnostics monitor.
Copy-Item (Join-Path $PSScriptRoot 'monitor\salvage_monitor.py') $stage
Copy-Item (Join-Path $PSScriptRoot 'monitor\traffic_record.py') $stage
Copy-Item (Join-Path $PSScriptRoot 'monitor\README.md') (Join-Path $stage 'Salvage-Diagnostics-README.md')
Copy-Item $Binary (Join-Path $stage 'generalszh-salvage-lan.exe')
Copy-Item (Join-Path $root 'LICENSE.md'),(Join-Path $root 'THIRD_PARTY_NOTICES.md') $stage
$sourcePath=if($PlayerOnly){Join-Path $OutputDirectory "Operation-Salvage-USA5-Source-$version.zip"}else{Join-Path $stage 'source.zip'}
if(Test-Path $sourcePath){throw 'Corresponding source archive already exists'}
& git -C $root archive --format=zip "--output=$sourcePath" HEAD
if($LASTEXITCODE -ne 0){throw 'Source archive failed'}
$hashes=[ordered]@{}
Get-ChildItem -LiteralPath $stage -File|Sort-Object Name|ForEach-Object {$hashes[$_.Name]=(Get-FileHash $_.FullName).Hash}
[ordered]@{sourceRevision=$commit;map='USA05';files=$hashes}|ConvertTo-Json -Depth 4|Set-Content (Join-Path $stage 'manifest.json') -Encoding ASCII
Compress-Archive -LiteralPath $stage -DestinationPath $zip -CompressionLevel Optimal
$verify=Join-Path $OutputDirectory ('verify-'+$version)
Expand-Archive -LiteralPath $zip -DestinationPath $verify
$unpacked=Join-Path $verify (Split-Path $stage -Leaf)
foreach($file in $hashes.Keys){
 if((Get-FileHash (Join-Path $unpacked $file)).Hash -ne $hashes[$file]){throw "Extracted payload mismatch: $file"}
}
Write-Host "VERIFIED_ARCHIVE $zip"
Write-Host "EXTRACTED $unpacked"
Get-FileHash $zip
