# Verified upstream downloads; widescreen original ZIP included for local personal use.
$script:WideUrl='https://www.moddb.com/groups/cc-generals-lovers/addons/widescreen-for-zero-hour'
$script:WideHash='5C28DB2001F5ECC277E351CF39945A20BEA05FC08E898F53F3DAC1FE68C1263A'
function Resolve-VisualZip([string]$Path,[string]$Name,[string]$Hash,[string]$Url,[bool]$Download) {
    if(!$Path){
        $Path=Join-Path "$env:USERPROFILE\Downloads" $Name
        if(!(Test-Path -LiteralPath $Path)){
            if(!$Download){throw "Download $Name from $Url to your Downloads folder and rerun the installer."}
            $cache=Join-Path $env:LOCALAPPDATA 'ZeroHourPrivateLAN\Downloads'
            New-Item -ItemType Directory $cache -Force|Out-Null
            $Path=Join-Path $cache $Name
            if(!(Test-Path -LiteralPath $Path)){
                $temp=$Path+'.'+[guid]::NewGuid().ToString('N')+'.partial'
                try{
                    & curl.exe --fail --location --retry 2 --connect-timeout 20 --max-time 180 --output $temp $Url
                    if($LASTEXITCODE -ne 0 -or (Get-FileHash -LiteralPath $temp).Hash -ne $Hash){throw 'Visual download failed hash verification'}
                    Move-Item -LiteralPath $temp -Destination $Path
                }finally{if(Test-Path -LiteralPath $temp){Remove-Item -LiteralPath $temp -Force}}
            }
        }
    }
    $Path=(Resolve-Path -LiteralPath $Path).ProviderPath
    if((Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash -ne $Hash){throw "Unexpected archive version or SHA-256: $Path"}
    return $Path
}
function Read-VisualBig([byte[]]$Bytes,[string]$Pack,[hashtable]$Entries){
    if($Bytes.Length -lt 16 -or [Text.Encoding]::ASCII.GetString($Bytes,0,4) -ne 'BIGF'){throw 'Unexpected visual BIG header'}
    $count=Read-BigUInt32 $Bytes 8
    if($count -gt 128){throw 'Unexpected visual BIG index size'}
    $offset=16
    for($i=0;$i -lt $count;$i++){
        $start=Read-BigUInt32 $Bytes $offset; $size=Read-BigUInt32 $Bytes ($offset+4)
        $end=[Array]::IndexOf($Bytes,[byte]0,$offset+8)
        if($end -lt 0 -or $start -gt $Bytes.Length -or $size -gt ($Bytes.Length-$start)){throw 'Invalid visual BIG entry'}
        $name=[Text.Encoding]::ASCII.GetString($Bytes,$offset+8,$end-$offset-8).Replace('/','\')
        $offset=$end+1
        if($name -imatch '(^|\\)\.\.?($|\\)|^[\\]|:'){throw 'Unsafe archive path'}
        # Never load GameData.ini, other simulation INIs, or backup files.
        $allowed=$name -imatch '^(Art\\Textures\\[^\\]+\.tga|window\\(?:Menus\\)?[^\\]+\.wnd|Data\\INI\\ControlBarScheme\.ini|Data\\INI\\MappedImages\\HandCreated\\HandCreatedMappedImages\.ini)$'
        if(!$allowed){continue}
        $data=New-Object byte[] ([int]$size)
        [Array]::Copy($Bytes,[long]$start,$data,0,[long]$size)
        $Entries[$name.ToLowerInvariant()]=[pscustomobject]@{Name=$name;Data=$data}
    }
}
function Read-VisualZipBig([string]$Zip,[string[]]$Names,[string]$Pack,[hashtable]$Entries){
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $z=[IO.Compression.ZipFile]::OpenRead($Zip)
    try{
        foreach($name in $Names){
            $entry=$z.GetEntry($name)
            if(!$entry -or $entry.Length -gt 64MB){throw "Missing or oversized visual archive: $name"}
            $s=$entry.Open();$m=New-Object IO.MemoryStream
            try{$s.CopyTo($m);Read-VisualBig $m.ToArray() $Pack $Entries}finally{$s.Dispose();$m.Dispose()}
        }
    }finally{$z.Dispose()}
}
function Write-VisualBig([string]$Path,[hashtable]$Entries){
    $sorted=@($Entries.Values|Sort-Object Name)
    $headerSize=16; foreach($entry in $sorted){$headerSize+=9+[Text.Encoding]::ASCII.GetByteCount($entry.Name)}
    $length=$headerSize;foreach($entry in $sorted){$length+=$entry.Data.Length}
    $stream=[IO.File]::Open($Path,[IO.FileMode]::CreateNew)
    $w=New-Object IO.BinaryWriter($stream)
    function Write-BE([uint32]$v){$b=[BitConverter]::GetBytes($v);[Array]::Reverse($b);$w.Write($b)}
    try{
        $w.Write([Text.Encoding]::ASCII.GetBytes('BIGF'));$w.Write([uint32]$length)
        Write-BE $sorted.Count;Write-BE $headerSize
        $pos=$headerSize
        foreach($entry in $sorted){Write-BE $pos;Write-BE $entry.Data.Length;$w.Write([Text.Encoding]::ASCII.GetBytes($entry.Name));$w.Write([byte]0);$pos+=$entry.Data.Length}
        foreach($entry in $sorted){$w.Write([byte[]]$entry.Data)}
    }finally{$w.Dispose()}
}
function New-PrivateVisualPack([string]$Path,[string]$WideZip){
    $entries=@{}
    if((Get-FileHash -LiteralPath $WideZip).Hash -ne $script:WideHash){throw 'Widescreen archive hash changed'}
    Read-VisualZipBig $WideZip @('0Widescreen.big') 'Widescreen' $entries
    if($entries.Count -ne 22){throw 'Unexpected widescreen file count'}
    Write-VisualBig $Path $entries
    Write-Host "Created widescreen-only visual pack: $($entries.Count) files. No GameData.ini included."
}
