[CmdletBinding()]
param([string]$PackageDirectory,[string]$Binary='D:\GeneralsGameCode-resync\build\vulkan-x64-msvc\GeneralsMD\generalszh.exe')
$ErrorActionPreference='Stop'
$repo=Split-Path (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent) -Parent
$stage=Join-Path $env:TEMP ('salvage-publish-'+[Guid]::NewGuid())
$remote='https://github.com/GITitdoneboi/Operation-Salvage.git'
try{
 & git clone --depth 1 --single-branch --branch salvage-player-release $remote $stage
 if($LASTEXITCODE){throw 'Clone failed'}
 & git -C $stage config core.autocrlf false
 $old=Get-Content (Join-Path $stage 'manifest.json') -Raw|ConvertFrom-Json
 if($PackageDirectory){
  $PackageDirectory=(Resolve-Path -LiteralPath $PackageDirectory).Path
  $m=Get-Content (Join-Path $PackageDirectory 'manifest.json') -Raw|ConvertFrom-Json
  foreach($f in $m.files.PSObject.Properties){
   if($f.Name -notmatch '^[A-Za-z0-9][A-Za-z0-9_.-]*$' -or (Get-FileHash -LiteralPath (Join-Path $PackageDirectory $f.Name)).Hash -ne $f.Value){throw "Invalid package file: $($f.Name)"}
  }
  # TheSuperHackers @bugfix Copilot 12/12/2026 Reject packages with a launch script from a different source revision.
  if($m.sourceRevision -notmatch '^[a-f0-9]{40}$' -or !$m.files.PSObject.Properties['Play-Operation-Salvage.ps1']){throw 'Package must identify its source revision and game launch script'}
  $sourcePath='scripts/operation-salvage/lan-release/Play-Operation-Salvage.ps1'
  $expected=& git -C $repo rev-parse --verify "$($m.sourceRevision):$sourcePath"
  if($LASTEXITCODE -ne 0 -or $expected -notmatch '^[a-f0-9]{40}$'){throw "Cannot verify game launch script at source revision $($m.sourceRevision)"}
  $actual=& git -C $repo hash-object "--path=$sourcePath" (Join-Path $PackageDirectory 'Play-Operation-Salvage.ps1')
  if($LASTEXITCODE -ne 0 -or $actual -ne $expected){throw "Game launch script does not match source revision $($m.sourceRevision)"}
  # TheSuperHackers @feature Copilot 12/12/2026 Preserve the separately published launcher when updating game packages.
  foreach($f in $m.files.PSObject.Properties){if($f.Name -notin @('Operation-Salvage-Setup.exe','launcher-manifest.json')){Copy-Item -LiteralPath (Join-Path $PackageDirectory $f.Name) -Destination $stage -Force}}
  foreach($f in $old.files.PSObject.Properties){if($f.Name -notin $m.files.PSObject.Properties.Name -and $f.Name -notin @('Operation-Salvage-Setup.exe','launcher-manifest.json')){Remove-Item -LiteralPath (Join-Path $stage $f.Name)}}
  $m.files.PSObject.Properties.Remove('launcher-manifest.json')
  $setup=Join-Path $stage 'Operation-Salvage-Setup.exe'
  if(!(Test-Path -LiteralPath $setup -PathType Leaf)){throw 'Published launcher installer is missing'}
  $setupHash=(Get-FileHash -LiteralPath $setup).Hash
  if($m.files.PSObject.Properties['Operation-Salvage-Setup.exe']){$m.files.'Operation-Salvage-Setup.exe'=$setupHash}
  else{$m.files|Add-Member -NotePropertyName 'Operation-Salvage-Setup.exe' -NotePropertyValue $setupHash}
 }else{
  $Binary=(Resolve-Path -LiteralPath $Binary).Path
  $revision=& git -C $repo rev-parse HEAD
  if($LASTEXITCODE -ne 0 -or $revision -notmatch '^[a-f0-9]{40}$'){throw 'Cannot identify source revision'}
  $changes=& git --no-optional-locks -C $repo status --porcelain --untracked-files=no
  if($LASTEXITCODE -ne 0 -or $changes){throw 'Publish requires a clean tracked source checkout'}
  $binaryText=[Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($Binary))
  if(!$binaryText.Contains($revision)){throw "Executable does not identify source revision $revision. Build it from the clean checkout before publishing."}
  & python (Join-Path $repo 'scripts\inspect-private-lan-imports.py') $Binary --sdk-free
  if($LASTEXITCODE){throw 'Executable dependency audit failed'}
  Copy-Item -LiteralPath $Binary -Destination (Join-Path $stage 'generalszh-salvage-lan.exe') -Force
  Copy-Item (Join-Path $repo 'scripts\operation-salvage\lan-release\*') $stage -Force
  Copy-Item (Join-Path $repo 'scripts\drop-in\Find-ZeroHour.ps1') $stage -Force
  # TheSuperHackers @feature Copilot 12/12/2026 Include the experimental read-only diagnostics monitor.
  Copy-Item (Join-Path $repo 'scripts\operation-salvage\monitor\salvage_monitor.py') $stage -Force
  Copy-Item (Join-Path $repo 'scripts\operation-salvage\monitor\traffic_record.py') $stage -Force
  Copy-Item (Join-Path $repo 'scripts\operation-salvage\monitor\README.md') (Join-Path $stage 'Salvage-Diagnostics-README.md') -Force
  Copy-Item (Join-Path $repo 'LICENSE.md'),(Join-Path $repo 'THIRD_PARTY_NOTICES.md') $stage -Force
  $files=[ordered]@{}
  Get-ChildItem -LiteralPath $stage -File | Where-Object {$_.Name -notin @('manifest.json','launcher-manifest.json')} | Sort-Object Name | ForEach-Object {$files[$_.Name]=(Get-FileHash -LiteralPath $_.FullName).Hash}
  $changed=@($files.Keys|Where-Object {$old.files.$_ -ne $files[$_]})
  if(!$changed.Count -and $files.Count -eq @($old.files.PSObject.Properties).Count){Write-Host 'Latest player files already published.';return}

  $m=[ordered]@{sourceRevision=$revision;maps=@('USA05','CHI04','GLA05','CHI05');files=$files}
  Write-Host ('Changed files: '+($changed -join ', '))
 }
 $m|ConvertTo-Json -Depth 5|Set-Content (Join-Path $stage 'manifest.json') -Encoding ASCII
 & git -C $stage add -f .
 & git -C $stage diff --cached --quiet
 if($LASTEXITCODE -eq 0){Write-Host 'Release already current';return}
 & git -C $stage -c 'user.name=Operation Salvage Build' -c 'user.email=salvage-build@local' commit -m "Verified player update $($m.sourceRevision)"
 if($LASTEXITCODE){throw 'Commit failed'}
 & git -C $stage push origin HEAD:refs/heads/salvage-player-release
 if($LASTEXITCODE){throw 'Publish failed'}
 Write-Host 'Player update published. Launchers will download only changed files.'
}finally{if(Test-Path $stage){Remove-Item -LiteralPath $stage -Recurse -Force}}

