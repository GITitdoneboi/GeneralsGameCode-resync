[CmdletBinding()]
param(
    [string]$GameDirectory,
    [string]$InstallRoot=(Join-Path $env:LOCALAPPDATA 'ZeroHourVulkanPrivateLAN'),
    [string]$WidescreenArchive,
    [ValidateSet('Widescreen','None')][string]$VisualAddons='Widescreen',
    [switch]$NoDesktopShortcut,
    [switch]$SmokeTest
)
$ErrorActionPreference='Stop'
if($SmokeTest -and (!$GameDirectory -or !$NoDesktopShortcut -or $InstallRoot -notlike '*\build\*')){throw 'Smoke test requires an isolated build directory and no shortcuts'}
Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing
[Windows.Forms.Application]::EnableVisualStyles()
. (Join-Path $PSScriptRoot 'Find-ZeroHour.ps1')
. (Join-Path $PSScriptRoot 'Set-VisualAddons.ps1')
function Color([string]$hex){[Drawing.ColorTranslator]::FromHtml($hex)}
$bg=Color '#111827';$surface=Color '#1F2937';$line=Color '#374151';$ink=Color '#F9FAFB';$muted=Color '#CBD5E1';$accent=Color '#F4C45C';$field=Color '#FFFFFF'
$form=New-Object Windows.Forms.Form
$form.Text='Zero Hour | Private LAN Setup'
$form.ClientSize=New-Object Drawing.Size(790,733)
$form.StartPosition='CenterScreen';$form.FormBorderStyle='FixedDialog';$form.MaximizeBox=$false
$form.AutoScaleMode='Dpi';$form.BackColor=$bg;$form.ForeColor=$ink
$form.Font=New-Object Drawing.Font('Segoe UI',10)
function Rect($x,$y,$w,$h){New-Object Drawing.Rectangle($x,$y,$w,$h)}
function Add-Label($parent,$text,$x,$y,$w,$h,$size=10,$color=$ink,$bold=$false){
    $c=New-Object Windows.Forms.Label;$c.Text=$text;$c.Bounds=Rect $x $y $w $h
    $c.ForeColor=$color;$c.BackColor=[Drawing.Color]::Transparent
    $style=if($bold){[Drawing.FontStyle]::Bold}else{[Drawing.FontStyle]::Regular}
    $c.Font=New-Object Drawing.Font('Segoe UI',[single]$size,$style)
    $parent.Controls.Add($c);return $c
}
function Add-Panel($x,$y,$w,$h,$color){
    $c=New-Object Windows.Forms.Panel;$c.Bounds=Rect $x $y $w $h;$c.BackColor=$color;$form.Controls.Add($c);return $c
}
function Add-Button($parent,$text,$x,$y,$w,$h,$primary=$false){
    $c=New-Object Windows.Forms.Button;$c.Text=$text;$c.Bounds=Rect $x $y $w $h;$c.FlatStyle='Flat'
    $c.FlatAppearance.BorderColor=$line;$c.FlatAppearance.BorderSize=1
    $c.BackColor=if($primary){$accent}else{$surface};$c.ForeColor=if($primary){$bg}else{$ink}
    $c.Font=New-Object Drawing.Font('Segoe UI',10,[Drawing.FontStyle]::Bold)
    $c.UseVisualStyleBackColor=$false;$parent.Controls.Add($c);return $c
}
function Add-Text($parent,$x,$y,$w,$h){
    $c=New-Object Windows.Forms.TextBox;$c.Bounds=Rect $x $y $w $h;$c.BackColor=$field;$c.ForeColor=$bg
    $c.BorderStyle='FixedSingle';$parent.Controls.Add($c);return $c
}
function Add-Check($parent,$text,$x,$y,$w,$h,$checked){
    $c=New-Object Windows.Forms.CheckBox;$c.Text=$text;$c.Bounds=Rect $x $y $w $h
    $c.ForeColor=$ink;$c.BackColor=[Drawing.Color]::Transparent;$c.Checked=$checked
    $parent.Controls.Add($c);return $c
}
function Browse-Folder($title,$current,$allowNew=$false){
    $d=New-Object Windows.Forms.FolderBrowserDialog
    $d.Description=$title;$d.ShowNewFolderButton=$allowNew
    if(Test-Path -LiteralPath $current -PathType Container){$d.SelectedPath=$current}
    try{if($d.ShowDialog($form) -eq 'OK'){return $d.SelectedPath}}finally{$d.Dispose()}
}
function Complete-Game($path){
    try{
        foreach($name in 'INIZH.big','WindowZH.big','TexturesZH.big','W3DZH.big','Data\Cursors\sccpointer.ani'){
            if(!(Test-Path -LiteralPath (Join-Path $path $name) -PathType Leaf)){return $false}
        }
        return $true
    }catch{return $false}
}
function Find-Wide{
    foreach($p in @($WidescreenArchive,(Join-Path $PSScriptRoot 'ZeroHourWidescreen.zip'),(Join-Path $env:USERPROFILE 'Downloads\ZeroHourWidescreen.zip'),(Join-Path $target.Text 'Downloads\ZeroHourWidescreen.zip'))){
        if($p -and (Test-Path -LiteralPath $p -PathType Leaf)){
            if((Get-FileHash -LiteralPath $p).Hash -eq $script:WideHash){return (Resolve-Path -LiteralPath $p).Path}
        }
    }
}
function Quote-Arg([string]$s){if($s.Contains('"')){throw 'Invalid quote in path'};return '"'+($s -replace '(\\+)$','$1$1')+'"'}
$head=Add-Panel 0 0 790 108 $surface
$null=Add-Label $head 'ZERO HOUR' 26 12 420 40 25 $accent $true
$null=Add-Label $head 'PRIVATE LAN / VULKAN x64' 28 55 440 25 12 $ink $true
$null=Add-Label $head 'EXPERIMENTAL PREVIEW' 536 25 227 24 11 $accent $true
$null=Add-Label $head 'Separate install. Original game untouched.' 524 55 236 36 9 $muted
$null=Add-Panel 0 106 790 3 $accent
$gamePanel=Add-Panel 22 124 746 155 $surface
$null=Add-Label $gamePanel '01  GAME & INSTALL LOCATION' 16 8 700 24 11 $accent $true
$null=Add-Label $gamePanel 'Existing Zero Hour installation' 16 36 700 21 10 $ink
$game=New-Object Windows.Forms.ComboBox;$game.Bounds=Rect 16 59 595 28
$game.DropDownStyle='DropDown';$game.BackColor=$field;$game.ForeColor=$bg;$gamePanel.Controls.Add($game)
$browseGame=Add-Button $gamePanel 'Browse...' 623 57 106 30
$null=Add-Label $gamePanel 'Private LAN installation folder' 16 94 700 21 10 $ink
$target=Add-Text $gamePanel 16 116 595 27;$target.Text=$InstallRoot
$browseTarget=Add-Button $gamePanel 'Browse...' 623 113 106 30
$visualPanel=Add-Panel 22 292 746 147 $surface
$null=Add-Label $visualPanel '02  DISPLAY & SHORTCUTS' 16 8 700 24 11 $accent $true
$wide=Add-Check $visualPanel 'Install widescreen (recommended)' 16 36 425 24 ($VisualAddons -eq 'Widescreen')
$null=Add-Label $visualPanel 'Original ZIP, verified before install. No ControlBar HD.' 17 62 700 22 9 $muted
$archive=Add-Text $visualPanel 16 84 476 27
$browseArchive=Add-Button $visualPanel 'Browse...' 504 82 106 30
$download=Add-Button $visualPanel 'Get ZIP' 622 82 106 30
$shortcuts=Add-Check $visualPanel 'Create both desktop shortcuts (standard + reconnect preview)' 16 115 700 25 (!$NoDesktopShortcut)
$info=Add-Panel 22 452 746 83 $surface
$null=Add-Label $info '03  CRASH RECONNECT PREVIEW' 16 8 700 24 11 $accent $true
$null=Add-Label $info 'Optional separate launcher. All players must use it and enable private LAN re-sync. After a guest crash, reopen it and select Reconnect to Match. Cross-PC testing is still required.' 16 35 712 41 10 $muted
$progressPanel=Add-Panel 22 548 746 116 $surface
$state=Add-Label $progressPanel 'Ready to install' 16 8 710 24 11 $ink $true
$bar=New-Object Windows.Forms.ProgressBar;$bar.Bounds=Rect 16 36 714 10;$bar.Style='Continuous';$progressPanel.Controls.Add($bar)
$log=New-Object Windows.Forms.TextBox;$log.Bounds=Rect 16 52 714 54;$log.Multiline=$true;$log.ReadOnly=$true;$log.ScrollBars='Vertical'
$log.BackColor=$bg;$log.ForeColor=$muted;$log.BorderStyle='FixedSingle';$log.Font=New-Object Drawing.Font('Consolas',9);$progressPanel.Controls.Add($log)
$null=Add-Label $form 'Unsigned preview | Follow your normal Windows security policy.' 23 680 470 39 9 $muted
$close=Add-Button $form 'Close' 504 677 104 38
$install=Add-Button $form 'Install' 620 677 148 38 $true
$form.AcceptButton=$install
$script:worker=$null;$script:result=1;$script:logs=$null;$script:err=$null
$allInputs=@($game,$target,$browseGame,$browseTarget,$wide,$archive,$browseArchive,$download,$shortcuts,$install)
$browseGame.Add_Click({$p=Browse-Folder 'Select the complete Zero Hour installation' $game.Text;if($p){$game.Text=$p}})
$browseTarget.Add_Click({$p=Browse-Folder 'Select the private LAN installation folder' $target.Text $true;if($p){$target.Text=$p}})
$browseArchive.Add_Click({
    $d=New-Object Windows.Forms.OpenFileDialog
    $d.Title='Select the original ZeroHourWidescreen.zip';$d.Filter='Widescreen ZIP (*.zip)|*.zip';$d.InitialDirectory=Join-Path $env:USERPROFILE 'Downloads'
    try{if($d.ShowDialog($form) -eq 'OK'){$archive.Text=$d.FileName}}finally{$d.Dispose()}
})
$download.Add_Click({Start-Process 'https://www.moddb.com/addons/start/58972';$state.Text='Download the original ZIP, then click Install or Browse.'})
$wide.Add_CheckedChanged({foreach($c in $archive,$browseArchive,$download){$c.Enabled=$wide.Checked}})
$close.Add_Click({$form.Close()})
$form.Add_FormClosing({param($sender,$e) if($script:worker -and !$script:worker.HasExited){$e.Cancel=$true}})
$timer=New-Object Windows.Forms.Timer;$timer.Interval=250
$timer.Add_Tick({
    if(!$script:worker){return}
    $lines=@(Get-Content -LiteralPath $script:logs -Tail 12 -ErrorAction SilentlyContinue)
    $errors=@(Get-Content -LiteralPath $script:err -Tail 8 -ErrorAction SilentlyContinue)
    $log.Text=($lines+$errors) -join [Environment]::NewLine;$log.SelectionStart=$log.TextLength;$log.ScrollToCaret()
    if(!$script:worker.HasExited){return}
    $timer.Stop();$script:worker.WaitForExit();$code=$script:worker.ExitCode;if($null -eq $code){$code=999};$script:worker.Dispose();$script:worker=$null
    $bar.Style='Continuous';$bar.Value=if($code -eq 0){100}else{0}
    $close.Enabled=$true
    if($code -eq 0){
        $state.Text='Installation complete. Both launchers are ready.';$state.ForeColor=$accent
        $install.Text='Installed';$script:result=0
        if($SmokeTest){Write-Host "GUI_INSTALL_PASS output=$($target.Text)";$form.Close()}
    }else{
        $state.Text="Installation failed (exit $code). Review details and try again.";$state.ForeColor=Color '#FDA4AF'
        foreach($c in $allInputs){$c.Enabled=$true}
        foreach($c in $archive,$browseArchive,$download){$c.Enabled=$wide.Checked}
        if($SmokeTest){Write-Host "GUI_INSTALL_FAILED exit=$code";Write-Host $log.Text;$form.Close()}
    }
})
$install.Add_Click({
    try{
        if(!(Complete-Game $game.Text)){throw 'Choose a complete Zero Hour installation with its original BIG files.'}
        $gameDir=(Resolve-Path -LiteralPath $game.Text).Path;$installDir=[IO.Path]::GetFullPath($target.Text)
        $base=$gameDir.TrimEnd('\')
        if($installDir.TrimEnd('\').Equals($base,[StringComparison]::OrdinalIgnoreCase) -or $installDir.StartsWith($base+'\',[StringComparison]::OrdinalIgnoreCase)){throw 'Select a separate installation folder, outside the original game.'}
        $args=@('-NoProfile','-ExecutionPolicy','Bypass','-File',(Quote-Arg (Join-Path $PSScriptRoot 'Install-ZeroHour-Vulkan.ps1')),'-GameDirectory',(Quote-Arg $gameDir),'-InstallRoot',(Quote-Arg $installDir),'-VisualAddons')
        if($wide.Checked){
            $zip=$archive.Text
            if(!$zip){$zip=Find-Wide}
            if(!$zip -or !(Test-Path -LiteralPath $zip -PathType Leaf)){throw 'Download or browse to the original widescreen ZIP, or uncheck widescreen.'}
            if((Get-FileHash -LiteralPath $zip).Hash -ne $script:WideHash){throw 'The widescreen ZIP checksum does not match the original release.'}
            $archive.Text=$zip;$args+=@('Widescreen','-WidescreenArchive',(Quote-Arg $zip))
        }else{$args+='None'}
        if(!$shortcuts.Checked){$args+='-NoDesktopShortcut'}
        $id=[guid]::NewGuid().ToString('N');$script:logs=Join-Path $env:TEMP "ZeroHour-setup-$id.log";$script:err=Join-Path $env:TEMP "ZeroHour-setup-$id.err"
        foreach($c in $allInputs){$c.Enabled=$false};$close.Enabled=$false
        $state.ForeColor=$ink;$state.Text='Verifying package and installing...';$bar.Style='Marquee';$bar.MarqueeAnimationSpeed=20;$log.Text='Starting verified installer...'
        $script:worker=Start-Process powershell.exe -ArgumentList $args -WindowStyle Hidden -RedirectStandardOutput $script:logs -RedirectStandardError $script:err -PassThru
        $null=$script:worker.Handle
        $timer.Start()
    }catch{
        $state.Text=$_.Exception.Message;$state.ForeColor=Color '#FDA4AF'
        $log.Text=$_.Exception.Message;$bar.Style='Continuous';$close.Enabled=$true
        foreach($c in $allInputs){$c.Enabled=$true}
        foreach($c in $archive,$browseArchive,$download){$c.Enabled=$wide.Checked}
        if($SmokeTest){Write-Host "GUI_INSTALL_FAILED $($_.Exception.Message)";$form.Close()}
    }
})
$found=@(Find-ZeroHourInstallations|Where-Object {Complete-Game $_})
foreach($candidate in $found){$null=$game.Items.Add($candidate)}
if($GameDirectory){$game.Text=$GameDirectory}elseif($found.Count -eq 1){$game.SelectedIndex=0}elseif($found.Count -gt 1){$state.Text="Found $($found.Count) installations - choose one"}else{$state.Text='No installation detected. Browse to your game folder.'}
$archive.Text=if($WidescreenArchive){$WidescreenArchive}else{Find-Wide}
foreach($c in $archive,$browseArchive,$download){$c.Enabled=$wide.Checked}
if($found.Count -eq 1){$log.Text='Automatically detected: '+$found[0]}
if($SmokeTest){$form.Add_Shown({$install.PerformClick()})}
try{[void]$form.ShowDialog()}finally{$timer.Dispose();$form.Dispose()}
exit $script:result