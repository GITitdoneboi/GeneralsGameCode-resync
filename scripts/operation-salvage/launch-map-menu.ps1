[CmdletBinding()]
param(
 [Parameter(Mandatory=$true)][string]$Binary,
 [Parameter(Mandatory=$true)][string]$Runtime,
 [Parameter(Mandatory=$true)][string]$ProfileRoot,
 [string]$SourceOptions,
 [switch]$Check
)
$ErrorActionPreference='Stop'
$launcher=Join-Path $PSScriptRoot 'launch-solo-preview.ps1'
$maps=@(
 @{Id='Test';Name='Original Salvage test map';Description='Compact desert training ground'},
 @{Id='USA05';Name='USA Mission 5';Description='Large terrain with bridges and open areas'},
 @{Id='GLA03';Name='GLA Mission 3';Description='Coastal and industrial terrain'},
 @{Id='GLA05';Name='GLA Mission 5';Description='Large terrain with dense urban areas'}
)
function Assert-Ready {
 foreach($path in @($Binary,$launcher,(Join-Path $Runtime 'MapsZH.big'))) {
  if(!(Test-Path -LiteralPath $path -PathType Leaf)){throw "Missing file: $path"}
 }
 if($ProfileRoot -notlike '*\build\*'){throw 'Select an isolated build profile directory.'}
}
Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing
[Windows.Forms.Application]::EnableVisualStyles()
try {
 Assert-Ready
 $form=New-Object Windows.Forms.Form
 $form.Text='Operation: Salvage - Playtest'
 $form.ClientSize=New-Object Drawing.Size(480,320)
 $form.StartPosition='CenterScreen'
 $form.FormBorderStyle='FixedDialog'
 $form.MaximizeBox=$false
 $form.MinimizeBox=$false
 $title=New-Object Windows.Forms.Label
 $title.Text='Choose a map'
 $title.Font=New-Object Drawing.Font('Segoe UI',16,[Drawing.FontStyle]::Bold)
 $title.Location=New-Object Drawing.Point(20,15)
 $title.Size=New-Object Drawing.Size(435,32)
 $form.Controls.Add($title)
 $list=New-Object Windows.Forms.ListBox
 $list.Location=New-Object Drawing.Point(20,55)
 $list.Size=New-Object Drawing.Size(440,108)
 $list.Font=New-Object Drawing.Font('Segoe UI',11)
 foreach($map in $maps){[void]$list.Items.Add($map.Name)}
 $form.Controls.Add($list)
 $description=New-Object Windows.Forms.Label
 $description.Location=New-Object Drawing.Point(20,170)
 $description.Size=New-Object Drawing.Size(440,42)
 $description.Font=New-Object Drawing.Font('Segoe UI',10)
 $form.Controls.Add($description)
 $list.Add_SelectedIndexChanged({if($list.SelectedIndex -ge 0){$description.Text=$maps[$list.SelectedIndex].Description+' | Solo preview'}})
 $list.SelectedIndex=2
 $observe=New-Object Windows.Forms.CheckBox
 $observe.Text='Reveal map and record enemy AI (solo testing)'
 $observe.Location=New-Object Drawing.Point(20,215)
 $observe.Size=New-Object Drawing.Size(440,28)
 $observe.Checked=$true
 $form.Controls.Add($observe)
 $play=New-Object Windows.Forms.Button
 $play.Text='Play'
 $play.Size=New-Object Drawing.Size(108,36)
 $play.Location=New-Object Drawing.Point(232,265)
 $play.DialogResult=[Windows.Forms.DialogResult]::OK
 $form.Controls.Add($play)
 $cancel=New-Object Windows.Forms.Button
 $cancel.Text='Cancel'
 $cancel.Size=New-Object Drawing.Size(108,36)
 $cancel.Location=New-Object Drawing.Point(352,265)
 $cancel.DialogResult=[Windows.Forms.DialogResult]::Cancel
 $form.Controls.Add($cancel)
 $form.AcceptButton=$play
 $form.CancelButton=$cancel
 $list.Add_DoubleClick({$form.DialogResult=[Windows.Forms.DialogResult]::OK;$form.Close()})
 if($Check){
  $form.Dispose()
  Write-Output ('Ready: '+(($maps | ForEach-Object {$_.Id}) -join ', '))
  return
 }
 if($form.ShowDialog() -ne [Windows.Forms.DialogResult]::OK){return}
 $selected=$maps[$list.SelectedIndex].Id
 $observeAI=$observe.Checked
 $form.Dispose()
 if(Get-Process 'generalszh-salvage-playtest-*' -ErrorAction SilentlyContinue){
  throw 'Please close the current Salvage playtest before starting another.'
 }
 $profile=Join-Path $ProfileRoot $selected
 New-Item -ItemType Directory -Path $profile -Force | Out-Null
 $options=Join-Path $profile 'Options.ini'
 if($SourceOptions -and !(Test-Path -LiteralPath $options) -and (Test-Path -LiteralPath $SourceOptions)){
  Copy-Item -LiteralPath $SourceOptions -Destination $options
 }
 & $launcher -Binary $Binary -Runtime $Runtime -Profile $profile -Map $selected -ObserveAI:$observeAI | Out-Null
} catch {
 if($Check){throw}
 [void][Windows.Forms.MessageBox]::Show($_.Exception.Message,'Operation: Salvage - launch error',[Windows.Forms.MessageBoxButtons]::OK,[Windows.Forms.MessageBoxIcon]::Error)
}
