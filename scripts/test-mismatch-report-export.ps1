$ErrorActionPreference='Stop'
$tool=Join-Path $PSScriptRoot 'drop-in\Report-Mismatch.ps1'
$root=Join-Path ([IO.Path]::GetTempPath()) ('mismatch-report-test-'+[guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory $root | Out-Null
Add-Type -AssemblyName System.IO.Compression.FileSystem
function Read-ZipItem($zip,$name){
    $entry=$zip.GetEntry($name)
    if(!$entry){throw "ZIP missing $name"}
    $reader=New-Object IO.StreamReader($entry.Open())
    try{$reader.ReadToEnd()}finally{$reader.Dispose()}
}
function Expect-Failure([scriptblock]$action){
    $failed=$false
    try{& $action | Out-Null}catch{$failed=$true}
    if(!$failed){throw 'Expected export to fail safely'}
}
try{
    $a=Join-Path $root 'a'; $b=Join-Path $root 'b'
    foreach($r in @($a,$b)){
        New-Item -ItemType Directory $r | Out-Null
        $slot=if($r -eq $a){1}else{2}
        $crc=if($slot -eq 1){'11111111'}else{'22222222'}
        @("format=1","frame=210","slot=$slot","humans=2","crc=$crc","rng=ABCDEF01","object_count=1","object_id=5 crc=ABCDEF12","CRC_SAMPLE source=200 observed=209 first_seen=209 expected=03 received=03 outcome=different slot1=11111111 slot2=22222222","ip=192.0.2.10","name=TEST_PRIVATE_NAME","path=C:\Private\TEST_PRIVATE_PATH","recent_commands=saved") | Set-Content (Join-Path $r 'state.txt') -Encoding ASCII
        'TEST_PRIVATE_SAVE' | Set-Content (Join-Path $r 'pre-recovery.sav')
        'TEST_PRIVATE_COMMANDS' | Set-Content (Join-Path $r 'recent-commands.bin')
        'PRIVATE_LAN_RECOVERY_PASS frame=400','TEST_PRIVATE_LOG' | Set-Content (Join-Path $r 'recovery.txt')
        'TEST_PRIVATE_UNRELATED' | Set-Content (Join-Path $r 'unrelated.txt')
    }
    $zips=@((Join-Path $root 'a.zip'),(Join-Path $root 'b.zip'),(Join-Path $root 'full.zip'))
    & $tool -ReportDirectory $a -ExportPath $zips[0] | Out-Null
    & $tool -ReportDirectory $b -ExportPath $zips[1] | Out-Null
    & $tool -ReportDirectory $a -ExportPath $zips[2] -IncludeFullState | Out-Null
    $hints=@()
    foreach($p in $zips){
        $zip=[IO.Compression.ZipFile]::OpenRead($p)
        try{
            $m=Read-ZipItem $zip 'report.json' | ConvertFrom-Json
            $hints+=$m.correlationHint
            if($m.recovery -ne 'passed'){throw 'Recovery result lost'}
            if((Read-ZipItem $zip 'diagnostic-state.txt') -match 'TEST_PRIVATE|192\.0\.2\.10'){throw 'Private data leaked into metadata'}
            if($zip.GetEntry('unrelated.txt')){throw 'Unrelated file included'}
            $expected=if($m.scope -eq 'full'){6}else{2}
            if($zip.Entries.Count -ne $expected){throw 'Incorrect export scope'}
            foreach($f in $m.files.PSObject.Properties){
                $stream=$zip.GetEntry($f.Name).Open()
                $sha=[Security.Cryptography.SHA256]::Create()
                try{$hash=([BitConverter]::ToString($sha.ComputeHash($stream))).Replace('-','')}finally{$sha.Dispose();$stream.Dispose()}
                if($hash -ne $f.Value){throw 'Archive checksum mismatch'}
            }
        }finally{$zip.Dispose()}
    }
    if(@($hints|Select-Object -Unique).Count -ne 1 -or $hints[0] -eq 'unavailable'){throw 'Client correlation failed'}
    $original=(Get-FileHash $zips[0]).Hash
    Expect-Failure {& $tool -ReportDirectory $a -ExportPath $zips[0]}
    if((Get-FileHash $zips[0]).Hash -ne $original){throw 'Existing data overwritten'}
    Remove-Item (Join-Path $a 'recent-commands.bin')
    Expect-Failure {& $tool -ReportDirectory $a -ExportPath (Join-Path $root 'missing.zip') -IncludeFullState}
    if(Test-Path (Join-Path $root 'missing.zip')){throw 'Incomplete ZIP written'}
    Add-Content (Join-Path $b 'state.txt') 'frame=999'
    Expect-Failure {& $tool -ReportDirectory $b -ExportPath (Join-Path $root 'ambiguous.zip')}
    if(@(Get-ChildItem $root -Filter '*.partial').Count){throw 'Partial output left behind'}
    'MISMATCH_REPORT_PRIVACY_EXPORT_TESTS_PASS'
}finally{Remove-Item -LiteralPath $root -Recurse -Force}
