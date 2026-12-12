param([switch]$Repair,[switch]$SmokeTest)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Windows.Forms,System.Drawing
. (Join-Path $PSScriptRoot 'Find-ZeroHour.ps1')
[Windows.Forms.Application]::EnableVisualStyles()
$root=Join-Path $env:LOCALAPPDATA 'OperationSalvageLauncher'
$profile=Join-Path $env:LOCALAPPDATA 'OperationSalvageLAN\087f551ca'
New-Item -ItemType Directory -Force $root|Out-Null
$form=New-Object Windows.Forms.Form
$form.Text='Operation Salvage | Launcher'; $form.ClientSize=New-Object Drawing.Size(760,570)
$form.MinimumSize=New-Object Drawing.Size(776,609); $form.StartPosition='CenterScreen'
$form.BackColor=[Drawing.Color]::FromArgb(24,27,29); $form.ForeColor=[Drawing.Color]::Gainsboro
$form.Font=New-Object Drawing.Font('Segoe UI',10)
function Label($text,$x,$y,$w,$h){$c=New-Object Windows.Forms.Label;$c.Text=$text;$c.SetBounds($x,$y,$w,$h);$form.Controls.Add($c);$c}
function Button($text,$x,$y,$w,$h){$c=New-Object Windows.Forms.Button;$c.Text=$text;$c.SetBounds($x,$y,$w,$h);$c.FlatStyle='Flat';$c.BackColor=[Drawing.Color]::FromArgb(51,57,60);$c.ForeColor=[Drawing.Color]::White;$form.Controls.Add($c);$c}
$heading=Label 'OPERATION SALVAGE' 22 18 700 42
$heading.Font=New-Object Drawing.Font('Segoe UI Semibold',25)
$sub=Label 'LAN CO-OP  //  UPDATE & INTEGRITY' 24 65 700 24
$sub.ForeColor=[Drawing.Color]::FromArgb(164,188,161)
$status=Label 'Checking for updates...' 24 108 710 25
$bar=New-Object Windows.Forms.ProgressBar;$bar.SetBounds(24,139,710,22);$form.Controls.Add($bar)
$version=Label 'Installed release: checking' 24 168 710 25
# TheSuperHackers @feature Copilot 12/12/2026 Offer launcher updates separately from game updates.
$launcherUpdate=New-Object Windows.Forms.LinkLabel;$launcherUpdate.Text='Launcher update: checking';$launcherUpdate.SetBounds(24,546,710,20);$launcherUpdate.LinkColor=[Drawing.Color]::LightGreen;$launcherUpdate.Enabled=$false;$form.Controls.Add($launcherUpdate)
$play=Button 'PLAY' 24 205 155 43;$play.BackColor=[Drawing.Color]::FromArgb(66,101,66)
$check=Button 'Check for updates' 190 205 172 43
$fix=Button 'Verify / repair' 373 205 160 43
$base=Button 'Original game files...' 544 205 190 43
$display=New-Object Windows.Forms.ComboBox;$display.DropDownStyle='DropDownList';$display.SetBounds(24,263,260,27);[void]$display.Items.AddRange(@('Fullscreen (default)','Windowed','Compatibility mode','Safe menu'));$display.SelectedIndex=0;$form.Controls.Add($display)
$offline=New-Object Windows.Forms.CheckBox;$offline.Text='Offline mode';$offline.SetBounds(308,263,180,27);$form.Controls.Add($offline)
# TheSuperHackers @feature Copilot 12/12/2026 Allow opt-in experimental diagnostics for the next game launch.
$diagnostics=New-Object Windows.Forms.CheckBox;$diagnostics.Text='Enable diagnostics (experimental)';$diagnostics.SetBounds(24,300,350,27);$form.Controls.Add($diagnostics)
# TheSuperHackers @feature Copilot 13/12/2026 Explain the experimental recorder before opting in.
$diagnostics.Add_CheckedChanged({
 if($diagnostics.Checked){[void][Windows.Forms.MessageBox]::Show($form,'This also enables the experimental traffic incident recorder. It may add overhead, and its effects on multiplayer performance and determinism are unverified. Recordings are incomplete and may miss events.','Experimental diagnostics',[Windows.Forms.MessageBoxButtons]::OK,[Windows.Forms.MessageBoxIcon]::Warning)}
})
$log=New-Object Windows.Forms.TextBox;$log.Multiline=$true;$log.ReadOnly=$true;$log.ScrollBars='Vertical';$log.SetBounds(24,338,710,206);$log.BackColor=[Drawing.Color]::FromArgb(15,18,20);$log.ForeColor=[Drawing.Color]::Gainsboro;$log.Font=New-Object Drawing.Font('Consolas',9);$log.Anchor='Top,Bottom,Left,Right';$form.Controls.Add($log)
$artPath=Join-Path $PSScriptRoot 'LauncherBackground.jpg'
if(Test-Path $artPath){
 $form.ClientSize=New-Object Drawing.Size(1180,570)
 $form.MinimumSize=New-Object Drawing.Size(1196,609)
 $form.FormBorderStyle='FixedSingle';$form.MaximizeBox=$false
 $picture=New-Object Windows.Forms.PictureBox
 $picture.SetBounds(0,0,756,570);$picture.SizeMode='Zoom';$picture.Image=[Drawing.Image]::FromFile($artPath);$form.Controls.Add($picture);$picture.SendToBack()
 $heading.SetBounds(773,18,400,44);$heading.Font=New-Object Drawing.Font('Segoe UI Semibold',22)
 $sub.SetBounds(775,65,390,24)
 $status.SetBounds(775,105,390,34);$bar.SetBounds(775,143,390,22)
 $version.SetBounds(775,173,390,25)
 $play.SetBounds(775,205,390,42);$check.SetBounds(775,254,190,37);$fix.SetBounds(975,254,190,37)
 $base.SetBounds(775,298,390,37)
 $display.SetBounds(775,344,245,27);$offline.SetBounds(1027,344,138,27)
 $diagnostics.SetBounds(775,379,390,27)
 $log.SetBounds(775,414,390,134)
 $launcherUpdate.SetBounds(775,550,390,20)
}

$script:job=$null;$script:mode='';$script:outFile=$null;$script:errFile=$null;$script:seen=0;$script:errSeen=0;$script:launcherRevision=$null
function Log($s){$log.AppendText($s+[Environment]::NewLine)}
function SetBusy($busy){foreach($c in @($play,$check,$fix,$base,$display,$offline,$diagnostics)){$c.Enabled=!$busy}}
function Start-Task($mode){
 if($script:job){return}
 if($mode -eq 'Check'){$script:launcherRevision=$null;$launcherUpdate.Enabled=$false;$launcherUpdate.Text='Launcher update: checking'}
 $script:mode=$mode;SetBusy $true;$bar.Value=0;$bar.Style='Marquee';$status.Text='Starting '+$mode.ToLower()+'...'
 $id=[Guid]::NewGuid().ToString('N');$script:outFile=Join-Path $root "$id.out";$script:errFile=Join-Path $root "$id.err";$script:seen=0;$script:errSeen=0
 $worker=Join-Path $PSScriptRoot 'Operation-Salvage-Launcher.ps1'
 $args="-NoProfile -ExecutionPolicy Bypass -File "+'"'+$worker+'"'+" -Mode $mode"
 if($mode -ne 'Check'){
  $remember=Join-Path $profile 'game-directory.txt'
  $game=if(Test-Path $remember){(Get-Content $remember -Raw).Trim()}else{''}
  if(!(Test-ZeroHourDirectory $game)){
   $status.Text='Searching for Zero Hour installations...';$form.Refresh()
   $candidates=@(Find-ZeroHourInstallations)
   if($candidates.Count -eq 1){$game=$candidates[0];Log "Automatically detected: $game"}
   elseif($candidates.Count -gt 1){
    $pick=New-Object Windows.Forms.Form;$pick.Text='Select Zero Hour installation';$pick.ClientSize=New-Object Drawing.Size(720,180);$pick.StartPosition='CenterParent'
    $list=New-Object Windows.Forms.ListBox;$list.SetBounds(12,12,696,110);$list.HorizontalScrollbar=$true
    [void]$list.Items.AddRange([object[]]$candidates);$list.SelectedIndex=0;$pick.Controls.Add($list)
    $ok=New-Object Windows.Forms.Button;$ok.Text='Use selected';$ok.SetBounds(12,130,130,34);$ok.DialogResult='OK';$pick.Controls.Add($ok);$pick.AcceptButton=$ok
    $browse=New-Object Windows.Forms.Button;$browse.Text='Browse...';$browse.SetBounds(155,130,120,34);$browse.DialogResult='Cancel';$pick.Controls.Add($browse)
    try{if($pick.ShowDialog($form) -eq 'OK'){$game=[string]$list.SelectedItem}else{$game=''}}finally{$pick.Dispose()}
   }
  }

  if(!(Test-ZeroHourDirectory $game)){
   $dialog=New-Object Windows.Forms.FolderBrowserDialog
   $dialog.Description='Select the Zero Hour installation containing INIZH.big'
   try{if($dialog.ShowDialog() -ne 'OK'){SetBusy $false;return};$game=$dialog.SelectedPath}finally{$dialog.Dispose()}
   if(!(Test-ZeroHourDirectory $game)){[void][Windows.Forms.MessageBox]::Show('Choose the folder containing INIZH.big.');SetBusy $false;return}
  }
  $args+=' -GameDirectory "'+$game+'"'
 }

 if($offline.Checked){$args+=' -Offline'}
 if($mode -eq 'Play' -and $diagnostics.Checked){$args+=' -Diagnostics'}
 switch($display.SelectedIndex){1{$args+=' -Windowed'}2{$args+=' -Classic'}3{$args+=' -SafeMenu'}}
 try{$script:job=Start-Process powershell.exe -ArgumentList $args -WindowStyle Hidden -RedirectStandardOutput $script:outFile -RedirectStandardError $script:errFile -PassThru; $null=$script:job.Handle}
 catch{Log $_.Exception.Message;$status.Text='Could not start worker';SetBusy $false}
}
function Read-Log($path,[ref]$seen){
 if(!(Test-Path $path)){return}
 try{$lines=@(Get-Content -LiteralPath $path -ErrorAction Stop)}catch{return}
 for($i=$seen.Value;$i -lt $lines.Count;$i++){
  $line=$lines[$i]
  if($line -match '^PROGRESS\|(\d+)\|(.*)$'){
   $n=[Math]::Min(100,[int]$Matches[1]);$status.Text=$Matches[2]
   if($n -eq 5 -or $n -eq 10){$bar.Style='Marquee'}else{$bar.Style='Continuous';$bar.Value=$n}
  }elseif($line -match '^LAUNCHER-UPDATE\|(available|current|unavailable)\|([a-f0-9]{40})?$'){
   $script:launcherRevision=if($Matches[1] -eq 'available'){$Matches[2]}else{$null}
   $launcherUpdate.Enabled=!!$script:launcherRevision
   $launcherUpdate.Text=switch($Matches[1]){'available'{'Launcher update available - download setup'}'current'{'Launcher is up to date'}default{'Launcher update check unavailable'}}
  }else{Log $line}
 }
 $seen.Value=$lines.Count
}
$timer=New-Object Windows.Forms.Timer;$timer.Interval=250
$timer.Add_Tick({
 if(!$script:job){return}
 Read-Log $script:outFile ([ref]$script:seen);Read-Log $script:errFile ([ref]$script:errSeen)
 $script:job.Refresh()
 if($script:job.HasExited){
  Read-Log $script:outFile ([ref]$script:seen);Read-Log $script:errFile ([ref]$script:errSeen)
  $script:job.WaitForExit();$code=$script:job.ExitCode;$script:job.Dispose();$script:job=$null;$bar.Style='Continuous'
  if($code -eq 0){$bar.Value=100;$status.Text=if($script:mode -eq 'Play'){'Game closed'}else{'Ready - validation successful'}}
  else{$bar.Value=0;$status.Text='Action failed - see details below'}
  if($script:mode -eq 'Check' -and $launcherUpdate.Text -eq 'Launcher update: checking'){$launcherUpdate.Text='Launcher update check unavailable'}
  $marker=Join-Path $root 'verified-release.txt';if(Test-Path $marker){$v=(Get-Content $marker -Raw).Trim();$version.Text='Installed release: '+$v.Substring(0,[Math]::Min(9,$v.Length))}
  SetBusy $false
  if($SmokeTest){$status.Text|Set-Content (Join-Path $root 'gui-smoke-test.txt');$form.Close()}
 }
})
$play.Add_Click({Start-Task 'Play'});$check.Add_Click({Start-Task 'Check'});$fix.Add_Click({Start-Task 'Repair'})
$launcherUpdate.Add_LinkClicked({
 if($script:job -or !$script:launcherRevision){return}
 try{
  Start-Process "https://github.com/GITitdoneboi/Operation-Salvage/raw/$($script:launcherRevision)/Operation-Salvage-Setup.exe"
  Log 'Download opened in your browser. Close the launcher and game before running setup.'
 }catch{Log "Could not open launcher download: $($_.Exception.Message)"}
})
$base.Add_Click({
 $b=Join-Path $PSScriptRoot 'Original-Game-Repair.ps1'
 & $b
})
$form.Add_FormClosing({param($sender,$e) if($script:job){$e.Cancel=$true;[void][Windows.Forms.MessageBox]::Show('Wait for the current operation or close the game first.','Operation Salvage')}})
$form.Add_Shown({$timer.Start();if($SmokeTest){$offline.Checked=$true};if($Repair){Start-Task 'Repair'}else{Start-Task 'Check'}})
[void]$form.ShowDialog();$timer.Stop();$timer.Dispose();$form.Dispose()





