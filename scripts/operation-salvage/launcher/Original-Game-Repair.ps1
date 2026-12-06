$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Windows.Forms
$root=Join-Path $env:LOCALAPPDATA 'OperationSalvageLauncher\original-backups'
$remember=Join-Path $env:LOCALAPPDATA 'OperationSalvageLAN\087f551ca\game-directory.txt'
function Message($text){[void][Windows.Forms.MessageBox]::Show($text,'Original game files')}
function Choose-Folder($title,$initial){$d=New-Object Windows.Forms.FolderBrowserDialog;$d.Description=$title;$d.ShowNewFolderButton=$false;if($initial -and (Test-Path $initial)){$d.SelectedPath=$initial};try{if($d.ShowDialog() -eq 'OK'){$d.SelectedPath}}finally{$d.Dispose()}}
try{
 if(Get-Process generalszh* -ErrorAction SilentlyContinue){throw 'Close the game before modifying original files.'}
 $initial=if(Test-Path $remember){(Get-Content $remember -Raw).Trim()}else{''}
 $game=Choose-Folder 'Select your original Zero Hour installation' $initial
 if(!$game){return}
 if(!(Test-Path (Join-Path $game 'INIZH.big'))){throw 'Not a Zero Hour installation: INIZH.big missing.'}
 $choice=[Windows.Forms.MessageBox]::Show('YES: scan and optionally quarantine loose INI overrides. NO: restore a previous backup. CANCEL: leave the original game untouched.','Original game files','YesNoCancel','Question')
 if($choice -eq 'Cancel'){return}
 if($choice -eq 'No'){
  $backup=Choose-Folder 'Choose the backup folder containing backup.json' $root
  if(!$backup){return}
  $m=Get-Content (Join-Path $backup 'backup.json') -Raw|ConvertFrom-Json
  foreach($f in $m.files){
   if($f.relative -notmatch '^Data\\INI\\' -or $f.relative -match '(^|\\)\.\.(\\|$)|:'){throw 'Unsafe backup path'}
   $src=Join-Path $backup $f.relative;$dst=Join-Path $game $f.relative
   if((Get-FileHash -LiteralPath $src).Hash -ne $f.hash){throw "Backup checksum mismatch: $($f.relative)"}
   if((Test-Path $dst) -and (Get-FileHash -LiteralPath $dst).Hash -ne $f.hash){throw "Existing different file: $dst. Restore aborted to avoid overwriting."}
  }
  if([Windows.Forms.MessageBox]::Show("Restore $(@($m.files).Count) original INI files to $game?",'Confirm restore','YesNo','Warning') -ne 'Yes'){return}
  foreach($f in $m.files){$dst=Join-Path $game $f.relative;New-Item -ItemType Directory -Force (Split-Path $dst -Parent)|Out-Null;Copy-Item -LiteralPath (Join-Path $backup $f.relative) -Destination $dst -Force}
  Message 'Backup restored.';return
 }
 $ini=Join-Path $game 'Data\INI'
 $files=@(if(Test-Path $ini){Get-ChildItem -LiteralPath $ini -Recurse -File -Filter '*.ini'|Where-Object {!($_.Attributes -band [IO.FileAttributes]::ReparsePoint)}})
 if(!$files.Count){Message 'No loose INI overrides found. Original archives are untouched.';return}
 $summary=($files|Select-Object -First 15|ForEach-Object {$_.FullName.Substring($game.Length).TrimStart('\')}) -join [Environment]::NewLine
 if([Windows.Forms.MessageBox]::Show("Found $($files.Count) loose INI overrides. These may cause LAN mismatches. Quarantine ALL loose INI overrides? This can disable other mods. A verified backup will be kept."+[Environment]::NewLine+$summary,'Confirm original game changes','YesNo','Warning') -ne 'Yes'){return}
 $backup=Join-Path $root ((Get-Date -Format 'yyyyMMdd-HHmmss')+'-'+[Guid]::NewGuid().ToString('N').Substring(0,8))
 New-Item -ItemType Directory -Force $backup|Out-Null
 $entries=@(foreach($f in $files){$rel=$f.FullName.Substring($game.Length).TrimStart('\');$dst=Join-Path $backup $rel;New-Item -ItemType Directory -Force (Split-Path $dst -Parent)|Out-Null;Copy-Item -LiteralPath $f.FullName -Destination $dst;$hash=(Get-FileHash -LiteralPath $f.FullName).Hash;if((Get-FileHash -LiteralPath $dst).Hash -ne $hash){throw 'Backup verification failed'};@{relative=$rel;hash=$hash}})
 @{originalDirectory=$game;files=$entries}|ConvertTo-Json -Depth 5|Set-Content (Join-Path $backup 'backup.json') -Encoding UTF8
 foreach($f in $entries){$path=Join-Path $game $f.relative;if((Get-FileHash -LiteralPath $path).Hash -ne $f.hash){throw "File changed during repair: $path"};Remove-Item -LiteralPath $path -Force}
 Message "Quarantined $($entries.Count) loose INI overrides. Backup: $backup"
}catch{Message $_.Exception.Message}

