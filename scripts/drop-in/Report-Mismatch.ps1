[CmdletBinding()]
param([string]$ReportDirectory,[string]$ExportPath,[switch]$IncludeFullState)
$ErrorActionPreference='Stop'
$reportRoot=Join-Path $env:LOCALAPPDATA 'ZeroHourPrivateLAN\UserData\MismatchReports'
$intakeConfig=Join-Path $PSScriptRoot 'report-intake.json'
$endpoint=$null
$allowFullUpload=$false
if(Test-Path -LiteralPath $intakeConfig -PathType Leaf){
    $config=Get-Content -LiteralPath $intakeConfig -Raw | ConvertFrom-Json
    if($config.endpoint){
        $uri=[uri]$config.endpoint
        if(!$uri.IsAbsoluteUri -or $uri.Scheme -ne 'https' -or $uri.UserInfo -or $uri.Query -or $uri.Fragment -or $uri.AbsolutePath -ne '/v1/reports'){throw 'Report intake must be an HTTPS /v1/reports URL without credentials.'}
        $endpoint=$uri
        $allowFullUpload=($config.allowFullState -is [bool] -and $config.allowFullState)
    }
}
function Read-ReportFile([string]$directory,[string]$name,[long]$limit){
    $item=Get-Item -LiteralPath (Join-Path $directory $name) -ErrorAction Stop
    if($item.PSIsContainer -or ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) -or $item.Length -gt $limit -or $item.Length -eq 0){throw "Invalid or oversized report file: $name"}
    $item
}
function Get-ReportSummary([string]$directory){
    $dir=Get-Item -LiteralPath $directory -ErrorAction Stop
    if(!$dir.PSIsContainer -or ($dir.Attributes -band [IO.FileAttributes]::ReparsePoint)){throw 'Invalid report directory.'}
    $state=Read-ReportFile $dir.FullName 'state.txt' 16MB
    $kept=@(Get-Content -LiteralPath $state.FullName | Where-Object {
        $_ -cmatch '^(format|frame|slot|humans|next_object_id|object_count)=\d+$' -or
        $_ -cmatch '^(crc|rng|object_crc|player_crc|partition_crc|ai_crc)=[0-9A-F]{8}$' -or
        $_ -cmatch '^object_id=\d+ crc=[0-9A-F]{8}$' -or
        $_ -cmatch '^PRIVATE_LAN_CRC_HISTORY_(BEGIN count=\d+|END)$' -or
        $_ -cmatch '^CRC_SAMPLE source=\d+ observed=\d+ first_seen=\d+ expected=[0-9A-F]{2} received=[0-9A-F]{2} outcome=(agreed|different|incomplete)( slot[1-8]=[0-9A-F]{8}){0,8}$' -or
        $_ -cmatch '^recent_commands=(saved|unavailable)$'
    })
    foreach($key in 'format','frame','slot','humans','crc','rng'){
        if(@($kept | Where-Object {$_ -match "^$key="}).Count -ne 1){throw "Report missing or has ambiguous $key"}
    }
    if($kept -notcontains 'format=1'){throw 'Unsupported report format.'}
    $frame=($kept | Where-Object {$_ -match '^frame='}).Substring(6)
    $slot=($kept | Where-Object {$_ -match '^slot='}).Substring(5)
    $diff=@($kept | Where-Object {$_ -match '^CRC_SAMPLE .* outcome=different '}) | Select-Object -Last 1
    $fingerprint='unavailable'
    if($diff){
        $src=[regex]::Match($diff,'source=\d+').Value
        $pairs=@([regex]::Matches($diff,'slot[1-8]=[0-9A-F]{8}') | ForEach-Object {$_.Value} | Sort-Object)
        if($pairs.Count -ge 2){
            $sha=[Security.Cryptography.SHA256]::Create()
            try{$fingerprint=([BitConverter]::ToString($sha.ComputeHash([Text.Encoding]::ASCII.GetBytes($src+' '+($pairs -join ' '))))).Replace('-','').Substring(0,24)}finally{$sha.Dispose()}
        }
    }
    $outcome='unknown'
    if(Test-Path -LiteralPath (Join-Path $dir.FullName 'recovery.txt') -PathType Leaf){
        $f=Read-ReportFile $dir.FullName 'recovery.txt' 2MB
        $lines=Get-Content -LiteralPath $f.FullName
        if($lines -match '^PRIVATE_LAN_RECOVERY_PASS\b'){$outcome='passed'}
        elseif($lines -match '^PRIVATE_LAN_RECOVERY_FAIL\b'){$outcome='failed'}
    }
    [pscustomobject]@{Directory=$dir.FullName;Frame=$frame;Slot=$slot;Fingerprint=$fingerprint;Outcome=$outcome;State=($kept -join [Environment]::NewLine)}
}
function Export-MismatchReport([string]$directory,[string]$destination,[bool]$full){
    if(Get-Process -Name 'generalszh-private-lan' -ErrorAction SilentlyContinue){throw 'Close the game before exporting a report.'}
    $report=Get-ReportSummary $directory
    $destination=[IO.Path]::GetFullPath($destination)
    if([IO.Path]::GetExtension($destination) -ne '.zip'){throw 'Choose a .zip file.'}
    if(Test-Path -LiteralPath $destination){throw 'The destination already exists. Choose a new filename.'}
    $files=@()
    if($full){
        foreach($name in 'state.txt','recent-commands.bin','pre-recovery.sav','recovery.txt'){$files+=Read-ReportFile $report.Directory $name 128MB}
    }
    Add-Type -AssemblyName System.IO.Compression
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $temporary=$destination+'.'+[guid]::NewGuid().ToString('N')+'.partial'
    $zip=$null
    try{
        $zip=[IO.Compression.ZipFile]::Open($temporary,[IO.Compression.ZipArchiveMode]::Create)
        $manifest=[ordered]@{format=1;scope=$(if($full){'full'}else{'sanitized-metadata'});frame=[int]$report.Frame;slot=[int]$report.Slot;correlationHint=$report.Fingerprint;recovery=$report.Outcome;exporterRevision='unknown';createdUtc=[DateTime]::UtcNow.ToString('o');files=[ordered]@{}}
        $installedManifest=Join-Path $PSScriptRoot 'manifest.json'
        if(Test-Path -LiteralPath $installedManifest -PathType Leaf){
            $rev=(Get-Content -LiteralPath $installedManifest -Raw | ConvertFrom-Json).sourceRevision
            if($rev -cmatch '^[0-9a-f]{40}$'){$manifest.exporterRevision=$rev}
        }
        $safe=[Text.Encoding]::UTF8.GetBytes($report.State)
        $entry=$zip.CreateEntry('diagnostic-state.txt')
        $stream=$entry.Open()
        try{$stream.Write($safe,0,$safe.Length)}finally{$stream.Dispose()}
        $sha=[Security.Cryptography.SHA256]::Create()
        try{$manifest.files['diagnostic-state.txt']=([BitConverter]::ToString($sha.ComputeHash($safe))).Replace('-','')}finally{$sha.Dispose()}
        foreach($file in $files){
            $e=$zip.CreateEntry($file.Name,[IO.Compression.CompressionLevel]::Optimal)
            $out=$e.Open()
            $in=[IO.File]::Open($file.FullName,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
            $hasher=[Security.Cryptography.SHA256]::Create()
            try{
                $buffer=New-Object byte[] 65536
                while(($n=$in.Read($buffer,0,$buffer.Length)) -gt 0){
                    [void]$hasher.TransformBlock($buffer,0,$n,$null,0)
                    $out.Write($buffer,0,$n)
                }
                [void]$hasher.TransformFinalBlock([byte[]]@(),0,0)
                $manifest.files[$file.Name]=([BitConverter]::ToString($hasher.Hash)).Replace('-','')
            }finally{$hasher.Dispose();$in.Dispose();$out.Dispose()}
        }
        $entry=$zip.CreateEntry('report.json')
        $w=New-Object IO.StreamWriter($entry.Open(),(New-Object Text.UTF8Encoding($false)))
        try{$w.Write(($manifest | ConvertTo-Json -Depth 5))}finally{$w.Dispose()}
        $zip.Dispose();$zip=$null
        [IO.File]::Move($temporary,$destination)
    }finally{
        if($zip){$zip.Dispose()}
        if(Test-Path -LiteralPath $temporary){Remove-Item -LiteralPath $temporary -Force}
    }
    $destination
}
function Send-MismatchArchive([string]$archive,[uri]$destination){
    if(!$destination.IsAbsoluteUri -or $destination.Scheme -ne 'https' -or $destination.UserInfo -or $destination.Query -or $destination.Fragment -or $destination.AbsolutePath -ne '/v1/reports'){throw 'Only credential-free HTTPS report endpoints are supported.'}
    $file=Get-Item -LiteralPath $archive
    if($file.PSIsContainer -or ($file.Attributes -band [IO.FileAttributes]::ReparsePoint) -or $file.Length -gt 32MB -or $file.Length -eq 0){throw 'Report ZIP too large or invalid.'}
    Add-Type -AssemblyName System.Net.Http
    $handler=New-Object Net.Http.HttpClientHandler
    $handler.AllowAutoRedirect=$false
    $handler.UseDefaultCredentials=$false
    $handler.UseCookies=$false
    $client=New-Object Net.Http.HttpClient($handler)
    $client.Timeout=[TimeSpan]::FromSeconds(45)
    $client.MaxResponseContentBufferSize=4096
    $stream=$null;$content=$null;$res=$null
    try{
        $stream=[IO.File]::OpenRead($file.FullName)
        $content=New-Object Net.Http.StreamContent($stream)
        $content.Headers.ContentType=New-Object Net.Http.Headers.MediaTypeHeaderValue('application/zip')
        $content.Headers.ContentLength=$file.Length
        $res=$client.PostAsync($destination,$content).GetAwaiter().GetResult()
        if([int]$res.StatusCode -notin 200,201){throw "Report service refused the upload (HTTP $([int]$res.StatusCode)). No report receipt was returned."}
        $body=$res.Content.ReadAsStringAsync().GetAwaiter().GetResult()
        $receipt=$body | ConvertFrom-Json
        if($receipt.receipt -cnotmatch '^[0-9a-f]{64}$' -or $receipt.duplicate -isnot [bool]){throw 'Invalid report service receipt.'}
        return $receipt
    }finally{
        if($res){$res.Dispose()}
        if($content){$content.Dispose()}
        if($stream){$stream.Dispose()}
        $client.Dispose()
    }
}
if($ExportPath -or $ReportDirectory){
    if(!$ExportPath -or !$ReportDirectory){throw 'Supply both -ReportDirectory and -ExportPath.'}
    Export-MismatchReport $ReportDirectory $ExportPath $IncludeFullState.IsPresent
    return
}
Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing
[Windows.Forms.Application]::EnableVisualStyles()
$form=New-Object Windows.Forms.Form
$form.Text='Zero Hour - Mismatch Reports'
$form.ClientSize=New-Object Drawing.Size(680,510)
$form.FormBorderStyle='FixedDialog'
$form.MaximizeBox=$false
$form.StartPosition='CenterScreen'
function Add-Label($text,$x,$y,$width,$height){
    $l=New-Object Windows.Forms.Label
    $l.Text=$text;$l.SetBounds($x,$y,$width,$height)
    $form.Controls.Add($l)
}
Add-Label 'Select a locally captured incident. Export a report only after the match.' 16 16 640 34
$list=New-Object Windows.Forms.ComboBox
$list.DropDownStyle='DropDownList'
$list.SetBounds(16,55,648,28)
$form.Controls.Add($list)
$reports=@()
if(Test-Path -LiteralPath $reportRoot -PathType Container){
    $reports=@(Get-ChildItem -LiteralPath $reportRoot -Directory | Where-Object {!(($_.Attributes -band [IO.FileAttributes]::ReparsePoint)) -and (Test-Path -LiteralPath (Join-Path $_.FullName 'state.txt') -PathType Leaf)} | Sort-Object Name -Descending)
}
foreach($r in $reports){[void]$list.Items.Add($r.Name)}
$preview=New-Object Windows.Forms.TextBox
$preview.Multiline=$true;$preview.ReadOnly=$true;$preview.ScrollBars='Vertical'
$preview.SetBounds(16,94,648,225)
$form.Controls.Add($preview)
$full=New-Object Windows.Forms.CheckBox
$full.Text='Include full original save, recent commands and raw recovery log'
$full.SetBounds(16,327,648,27)
$form.Controls.Add($full)
Add-Label 'Default: filtered checksums only. Full reports may contain player names, paths and gameplay data. Only share with the private development team and with other players'' permission.' 16 360 648 54
$export=New-Object Windows.Forms.Button
$export.Text='Export ZIP...';$export.SetBounds(16,426,160,35)
$form.Controls.Add($export)
$open=New-Object Windows.Forms.Button
$open.Text='Send mismatch report';$open.SetBounds(182,426,230,35)
$open.Enabled=$false
$form.Controls.Add($open)
$folder=New-Object Windows.Forms.Button
$folder.Text='Open exported ZIP folder';$folder.SetBounds(418,426,246,35)
$folder.Enabled=$false
$form.Controls.Add($folder)
$status=New-Object Windows.Forms.Label
$status.Text=if($endpoint){'Nothing is uploaded automatically.'}else{'Report server not configured; local export is available.'};$status.SetBounds(16,470,648,34)
$form.Controls.Add($status)
$script:exported=$null
$list.Add_SelectedIndexChanged({
    $export.Enabled=$false
    $open.Enabled=$false
    try{
        $s=Get-ReportSummary $reports[$list.SelectedIndex].FullName
        $preview.Text="Frame: $($s.Frame)   Slot: $($s.Slot)   Recovery: $($s.Outcome)" + [Environment]::NewLine+"Correlation hint: $($s.Fingerprint)"+[Environment]::NewLine+[Environment]::NewLine+$s.State
        $export.Enabled=$true
        $open.Enabled=($null -ne $endpoint)
    }catch{$preview.Text=$_.Exception.Message}
})
$export.Add_Click({
    try{
        $s=Get-ReportSummary $reports[$list.SelectedIndex].FullName
        if($full.Checked){
            $choice=[Windows.Forms.MessageBox]::Show('This includes unredacted game state and logs. Confirm you have permission to share this data. Continue?','Full diagnostic export','YesNo','Warning')
            if($choice -ne 'Yes'){return}
        }
        $dialog=New-Object Windows.Forms.SaveFileDialog
        $dialog.Filter='ZIP archive (*.zip)|*.zip'
        $dialog.FileName="ZeroHour-mismatch-frame$($s.Frame)-slot$($s.Slot)-$([guid]::NewGuid().ToString('N').Substring(0,8)).zip"
        $dialog.OverwritePrompt=$true
        if($dialog.ShowDialog() -ne 'OK'){return}
        $script:exported=Export-MismatchReport $s.Directory $dialog.FileName $full.Checked
        $folder.Enabled=$true
        $status.Text='ZIP ready. Review its contents or share it privately.'
    }catch{[void][Windows.Forms.MessageBox]::Show($_.Exception.Message,'Export failed')}
})
$open.Add_Click({
    if(!$endpoint){return}
    $sendFull=$full.Checked
    if($sendFull -and !$allowFullUpload){[void][Windows.Forms.MessageBox]::Show('This server accepts filtered diagnostics only. Uncheck full state or export it locally.','Report scope');return}
    $scope=if($sendFull){'Original save, raw command history and logs, which may contain player names or paths. Confirm other players have agreed.'}else{'Filtered checksums, frame, slots and recovery outcome.'}
    $confirm="Send to $($endpoint.Host)? $scope No account or sign-in is needed. The receiving service may observe your IP address."
    if([Windows.Forms.MessageBox]::Show($confirm,'Send mismatch report','YesNo','Question') -ne 'Yes'){return}
    $zip=Join-Path ([IO.Path]::GetTempPath()) ('mismatch-'+[guid]::NewGuid().ToString('N')+'.zip')
    try{
        $open.Enabled=$false
        $status.Text='Sending report...'
        $form.Refresh()
        $s=Get-ReportSummary $reports[$list.SelectedIndex].FullName
        $null=Export-MismatchReport $s.Directory $zip $sendFull
        $receipt=Send-MismatchArchive $zip $endpoint
        $status.Text="Report accepted. Receipt: $($receipt.receipt.Substring(0,12))"
        [void][Windows.Forms.MessageBox]::Show("Report received. Receipt: $($receipt.receipt)",'Report submitted')
    }catch{
        $status.Text='Submission failed. Original local report is preserved.'
        [void][Windows.Forms.MessageBox]::Show($_.Exception.Message,'Submission failed')
    }finally{
        if(Test-Path -LiteralPath $zip){Remove-Item -LiteralPath $zip -Force}
        $open.Enabled=($null -ne $endpoint)
    }
})
$folder.Add_Click({if($script:exported){Start-Process explorer.exe -ArgumentList ('/select,"'+$script:exported+'"')}})
if($list.Items.Count){$list.SelectedIndex=0}else{$preview.Text='No completed mismatch reports were found.';$export.Enabled=$false}
[void]$form.ShowDialog()
