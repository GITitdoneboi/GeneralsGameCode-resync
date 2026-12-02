# Keep the original engine's INI setting, without redistributing game assets.
function Read-BigUInt32([byte[]]$Bytes,[int]$Offset) {
    if($Offset -lt 0 -or ([long]$Offset+4) -gt $Bytes.LongLength){throw 'Truncated BIG archive index'}
    return (([uint64]$Bytes[$Offset] -shl 24) -bor
            ([uint64]$Bytes[$Offset+1] -shl 16) -bor
            ([uint64]$Bytes[$Offset+2] -shl 8) -bor [uint64]$Bytes[$Offset+3])
}
function Read-BigGameDataIni([string]$ArchivePath) {
    $archive=[IO.File]::ReadAllBytes($ArchivePath)
    if($archive.Length -lt 16 -or [Text.Encoding]::ASCII.GetString($archive,0,4) -notin 'BIGF','BIG4'){
        throw 'Not a supported Zero Hour BIG archive.'
    }
    $count=Read-BigUInt32 $archive 8
    if($count -gt 1000000 -or $count -gt (($archive.LongLength-16)/9)){throw 'Invalid BIG archive entry count'}
    $offset=16
    $result=$null
    for($i=0;$i -lt $count;$i++){
        $start=Read-BigUInt32 $archive $offset
        $size=Read-BigUInt32 $archive ($offset+4)
        $nameStart=$offset+8
        if($nameStart -ge $archive.Length){throw 'Truncated BIG archive name'}
        $end=[Array]::IndexOf($archive,[byte]0,$nameStart)
        if($end -lt 0){throw 'Unterminated BIG archive name'}
        $name=[Text.Encoding]::ASCII.GetString($archive,$nameStart,$end-$nameStart).Replace('/','\')
        $offset=$end+1
        if($start -gt $archive.LongLength -or $size -gt ($archive.LongLength-$start)){throw 'BIG archive entry is out of bounds'}
        if($name -ieq 'Data\INI\GameData.ini'){
            if($null -ne $result){throw 'Multiple GameData.ini entries found'}
            if($size -eq 0 -or $size -gt 16777216){throw 'Unexpected GameData.ini size'}
            $result=New-Object byte[] ([int]$size)
            [Array]::Copy($archive,[long]$start,$result,0,[long]$size)
        }
    }
    if($null -eq $result){throw 'GameData.ini was not found in INIZH.big.'}
    return ,$result
}
function Get-Camera600Change([string]$GameDirectory) {
    $path=Join-Path $GameDirectory 'Data\INI\GameData.ini'
    foreach($relative in 'Data','Data\INI'){
        $parent=Join-Path $GameDirectory $relative
        if((Test-Path -LiteralPath $parent) -and ((Get-Item -LiteralPath $parent).Attributes -band [IO.FileAttributes]::ReparsePoint)){
            throw "$relative is linked to another directory; edit GameData.ini manually instead."
        }
    }
    $loose=Test-Path -LiteralPath $path -PathType Leaf
    if($loose){
        if((Get-Item -LiteralPath $path).Attributes -band [IO.FileAttributes]::ReparsePoint){throw 'GameData.ini is a link; edit it manually instead.'}
        $original=[IO.File]::ReadAllBytes($path)
    }else{$original=Read-BigGameDataIni (Join-Path $GameDirectory 'INIZH.big')}
    # Latin-1 is a one-to-one byte mapping. Preserve line endings, comments,
    # existing non-ASCII bytes and all fields except the one numeric value.
    $encoding=[Text.Encoding]::GetEncoding(28591)
    $text=$encoding.GetString($original)
    $regex=[regex]'(?im)^([ \t]*MaxCameraHeight[ \t]*=[ \t]*)([0-9]+(?:\.[0-9]+)?)(?=[ \t]*(?:;|//|\r?$))'
    $matches=$regex.Matches($text)
    if($matches.Count -ne 1){throw 'Expected exactly one simple MaxCameraHeight value; no INI files were changed.'}
    $value=$matches[0].Groups[2]
    $changed=($value.Value -notmatch '^600(?:\.0+)?$')
    $updated=$original
    if($changed){
        $updated=$encoding.GetBytes($text.Substring(0,$value.Index)+'600.0'+$text.Substring($value.Index+$value.Length))
    }
    [pscustomobject]@{Path=$path;ExistingLoose=[bool]$loose;Original=$original;Updated=$updated;Changed=$changed;OldHeight=$value.Value}
}
function Set-ZeroHourCamera600([string]$GameDirectory,[string]$BackupDirectory) {
    $change=Get-Camera600Change $GameDirectory
    if(!$change.Changed){
        Write-Host 'MaxCameraHeight is already 600; no INI change required.'
        return
    }
    $folder=Split-Path $change.Path -Parent
    New-Item -ItemType Directory -Path $folder -Force|Out-Null
    $tag=[guid]::NewGuid().ToString('N').Substring(0,8)
    $temp=Join-Path $folder ('.camera-'+$tag+'.tmp')
    $backup=Join-Path $BackupDirectory ('GameData.ini.before-camera600-'+$tag+'.bak')
    if(Test-Path -LiteralPath $backup){throw 'Camera backup already exists'}
    try{
        [IO.File]::WriteAllBytes($temp,$change.Updated)
        if($change.ExistingLoose){
            # Atomically replace the loose file while preserving the original.
            $current=[IO.File]::ReadAllBytes($change.Path)
            if([Convert]::ToBase64String($current) -ne [Convert]::ToBase64String($change.Original)){
                throw 'GameData.ini changed during installation; retry.'
            }
            [IO.File]::Replace($temp,$change.Path,$backup)
            $restore="To restore your previous setting, copy $backup over $($change.Path)."
        }else{
            # The packed archive remains intact; store a local backup of its INI.
            [IO.File]::WriteAllBytes($backup,$change.Original)
            [IO.File]::Move($temp,$change.Path)
            $restore="No loose GameData.ini existed before installation. Delete the newly created $($change.Path) to return to the archived original, only if you have made no subsequent changes."
        }
        Write-Host "MaxCameraHeight changed from $($change.OldHeight) to 600.0 in $($change.Path)."
        Write-Host "Backup: $backup"
        $restore | Set-Content -LiteralPath (Join-Path $BackupDirectory ('camera-restore-'+$tag+'.txt')) -Encoding UTF8
        Write-Host 'For recovery-enabled multiplayer, all participants must use matching game data.'
    }finally{
        if(Test-Path -LiteralPath $temp){Remove-Item -LiteralPath $temp -Force}
    }
}
