$ErrorActionPreference='Stop'
$launcher=Join-Path $PSScriptRoot 'launcher'
$source=Get-Content -LiteralPath (Join-Path $launcher 'Operation-Salvage-Launcher.ps1') -Raw
$tokens=$null;$errors=$null
$ast=[Management.Automation.Language.Parser]::ParseInput($source,[ref]$tokens,[ref]$errors)
if($errors.Count){throw "Worker parse failed: $errors"}
foreach($name in 'Hash-Matches','Test-LauncherUpdate'){
 $function=$ast.Find({param($node) $node -is [Management.Automation.Language.FunctionDefinitionAst] -and $node.Name -eq $name},$true)
 if(!$function){throw "Missing function $name"}
 . ([scriptblock]::Create($function.Extent.Text))
}
$root=Join-Path ([IO.Path]::GetTempPath()) ('salvage-launcher-test-'+[Guid]::NewGuid().ToString('N'))
try{
 New-Item -ItemType Directory -Path $root|Out-Null
 $names=@('Operation-Salvage-GUI.ps1','Operation-Salvage-Launcher.ps1','Operation-Salvage-Launcher.cmd','Find-ZeroHour.ps1','Original-Game-Repair.ps1','LauncherBackground.jpg','OperationSalvage.ico','LauncherInstaller.cs')
 $hashes=[ordered]@{}
 foreach($name in $names){
  $path=Join-Path $root $name
  Set-Content -LiteralPath $path -Value $name
  $hashes[$name]=(Get-FileHash -LiteralPath $path).Hash
 }
 $manifest=Join-Path $root 'manifest.json'
 function Save-Manifest { @{files=$hashes}|ConvertTo-Json|Set-Content -LiteralPath $manifest }
 Save-Manifest
 if((Test-LauncherUpdate $root $manifest) -ne 'current'){throw 'Matching files must be current'}
 Set-Content -LiteralPath (Join-Path $root $names[0]) -Value 'changed'
 if((Test-LauncherUpdate $root $manifest) -ne 'available'){throw 'Changed file must offer update'}
 Remove-Item -LiteralPath (Join-Path $root $names[0])
 if((Test-LauncherUpdate $root $manifest) -ne 'available'){throw 'Missing file must offer update'}
 $hashes[$names[0]]='invalid';Save-Manifest
 $failed=$false;try{Test-LauncherUpdate $root $manifest}catch{$failed=$true}
 if(!$failed){throw 'Malformed hashes must fail'}
 $hashes[$names[0]]=('A'*64);$hashes['unexpected']=('B'*64);Save-Manifest
 $failed=$false;try{Test-LauncherUpdate $root $manifest}catch{$failed=$true}
 if(!$failed){throw 'Unexpected entries must fail'}
 $install=Join-Path $root 'install';$release=Join-Path $root 'release'
 New-Item -ItemType Directory -Path $install,$release|Out-Null
 foreach($name in $names){Copy-Item -LiteralPath (Join-Path $launcher $name) -Destination $install}
 $hashes=[ordered]@{}
 foreach($name in $names){$hashes[$name]=(Get-FileHash -LiteralPath (Join-Path $install $name)).Hash}
 @{files=$hashes}|ConvertTo-Json|Set-Content -LiteralPath (Join-Path $release 'launcher-manifest.json')
 $gameFiles=[ordered]@{}
 foreach($name in 'generalszh-salvage-lan.exe','Play-Operation-Salvage.ps1','Find-ZeroHour.ps1','SalvageTitle.tga','SalvageLogo.tga','SalvageMenuTheme.mp3','SLV_CROSSBOW.w3d'){
  Set-Content -LiteralPath (Join-Path $release $name) -Value $name
  $gameFiles[$name]=(Get-FileHash -LiteralPath (Join-Path $release $name)).Hash
 }
 @{files=$gameFiles}|ConvertTo-Json|Set-Content -LiteralPath (Join-Path $release 'manifest.json')
 $originalLocal=$env:LOCALAPPDATA
 $env:LOCALAPPDATA=Join-Path $root 'local'
 function Get-Process { param($Name,[object]$ErrorAction) }
 function Invoke-RestMethod { param($Uri,$Headers,$TimeoutSec) @{sha=('a'*40)} }
 function Invoke-WebRequest {
  param([switch]$UseBasicParsing,$Uri,$OutFile,$TimeoutSec)
  $name=($Uri -split '/')[-1]
  Copy-Item -LiteralPath (Join-Path $release $name) -Destination $OutFile
 }
 $worker=Join-Path $install 'Operation-Salvage-Launcher.ps1'
 $output=@(& $worker -Mode Check 6>&1 3>&1)|Out-String
 if($output -notmatch 'LAUNCHER-UPDATE\|current\|a{40}' -or $output -notmatch 'Package verified'){throw "Online check failed: $output"}
 Set-Content -LiteralPath (Join-Path $install 'LauncherInstaller.cs') -Value 'older'
 $output=@(& $worker -Mode Check 6>&1 3>&1)|Out-String
 if($output -notmatch 'LAUNCHER-UPDATE\|available\|a{40}' -or $output -notmatch 'Package verified'){throw "Update detection failed: $output"}
 Remove-Item -LiteralPath (Join-Path $release 'launcher-manifest.json')
 $output=@(& $worker -Mode Check 6>&1 3>&1)|Out-String
 if($output -notmatch 'LAUNCHER-UPDATE\|unavailable\|' -or $output -notmatch 'Package verified'){throw "Unavailable manifest disrupted game update: $output"}
 $output=@(& $worker -Mode Check -Offline 6>&1 3>&1)|Out-String
 if($output -notmatch 'LAUNCHER-UPDATE\|unavailable\|' -or $output -notmatch 'Package verified'){throw "Offline cached game check failed: $output"}
 Write-Host 'Launcher update checks passed'
}finally{
 if($null -ne $originalLocal){$env:LOCALAPPDATA=$originalLocal}
 if(Test-Path -LiteralPath $root){Remove-Item -LiteralPath $root -Recurse -Force}
}
