[CmdletBinding()]
param([Parameter(Mandatory=$true)][string]$PackageDirectory)
$ErrorActionPreference='Stop'
$PackageDirectory=(Resolve-Path -LiteralPath $PackageDirectory).Path
$m=Get-Content (Join-Path $PackageDirectory 'manifest.json') -Raw|ConvertFrom-Json
foreach($f in $m.files.PSObject.Properties){
 if($f.Name -notmatch '^[A-Za-z0-9][A-Za-z0-9_.-]*$' -or (Get-FileHash -LiteralPath (Join-Path $PackageDirectory $f.Name)).Hash -ne $f.Value){throw "Invalid package file: $($f.Name)"}
}
$stage=Join-Path $env:TEMP ('salvage-publish-'+[Guid]::NewGuid())
try{
 & git clone --depth 1 --single-branch --branch salvage-player-release https://github.com/GITitdoneboi/GeneralsGameCode-resync.git $stage
 if($LASTEXITCODE){throw 'Clone failed'}
 & git -C $stage config core.autocrlf false
 & git -C $stage rm -r -- .
 if($LASTEXITCODE){throw 'Cannot replace staged release'}
 foreach($f in $m.files.PSObject.Properties){Copy-Item -LiteralPath (Join-Path $PackageDirectory $f.Name) -Destination $stage}
 Copy-Item -LiteralPath (Join-Path $PackageDirectory 'manifest.json') -Destination $stage
 & git -C $stage add -f .
 & git -C $stage diff --cached --quiet
 if($LASTEXITCODE -eq 0){Write-Host 'Release already current';return}
 & git -C $stage -c 'user.name=Operation Salvage Build' -c 'user.email=salvage-build@local' commit -m "Verified player release $($m.sourceRevision)"
 if($LASTEXITCODE){throw 'Commit failed'}
 & git -C $stage push origin HEAD:refs/heads/salvage-player-release
 if($LASTEXITCODE){throw 'Publish failed'}
}finally{if(Test-Path $stage){Remove-Item -LiteralPath $stage -Recurse -Force}}

