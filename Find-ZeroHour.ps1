# Find existing installations without scanning entire drives.
function Test-ZeroHourDirectory([string]$Directory) {
    if (!$Directory -or !(Test-Path -LiteralPath $Directory -PathType Container)) { return $false }
    if (!(Test-Path -LiteralPath (Join-Path $Directory 'INIZH.big') -PathType Leaf)) { return $false }
    foreach ($exe in 'generals.exe','generalszh.exe','game.dat') {
        if (Test-Path -LiteralPath (Join-Path $Directory $exe) -PathType Leaf) { return $true }
    }
    return $false
}

function Get-SteamLibraryRoots([string]$SteamRoot) {
    if (!$SteamRoot -or !(Test-Path -LiteralPath $SteamRoot -PathType Container)) { return }
    $SteamRoot
    $vdf = Join-Path $SteamRoot 'steamapps\libraryfolders.vdf'
    if (!(Test-Path -LiteralPath $vdf -PathType Leaf)) { return }
    # Both current ("path") and older (numeric key) library folder formats.
    foreach ($line in Get-Content -LiteralPath $vdf -ErrorAction SilentlyContinue) {
        if ($line -match '^\s*"(?:path|\d+)"\s+"([^"]+)"\s*$') {
            $path = $Matches[1].Replace('\\','\')
            if ([IO.Path]::IsPathRooted($path) -and (Test-Path -LiteralPath $path -PathType Container)) {
                $path
            }
        }
    }
}

function Find-ZeroHourInstallations {
    [CmdletBinding()]
    param([string[]]$AdditionalRoots=@(),[switch]$SkipSystemDiscovery)
    $roots = [System.Collections.Generic.List[string]]::new()
    $steamRoots = [System.Collections.Generic.List[string]]::new()
    function Add-Root([string]$Path) {
        if ($Path) {
            $Path = [Environment]::ExpandEnvironmentVariables($Path.Trim('"'))
            if ([IO.Path]::IsPathRooted($Path)) { $roots.Add($Path) }
        }
    }
    foreach ($p in $AdditionalRoots) { Add-Root $p }
    if (!$SkipSystemDiscovery) {
        $registryBases = @('HKLM:\SOFTWARE','HKLM:\SOFTWARE\WOW6432Node','HKCU:\SOFTWARE','HKCU:\SOFTWARE\WOW6432Node')
        foreach ($base in $registryBases) {
            foreach ($vendor in 'EA Games','Electronic Arts\EA Games','Electronic Arts') {
                $key = Join-Path $base $vendor
                foreach ($entry in Get-ChildItem -LiteralPath $key -ErrorAction SilentlyContinue) {
                    if ($entry.PSChildName -notmatch '(?i)generals|zero\s*hour|ultimate\s*collection') { continue }
                    $value = Get-ItemProperty -LiteralPath $entry.PSPath -ErrorAction SilentlyContinue
                    foreach ($name in 'Install Dir','InstallPath','InstallDir','InstallLocation','Path') {
                        Add-Root $value.$name
                    }
                }
            }
            $uninstall = Join-Path $base 'Microsoft\Windows\CurrentVersion\Uninstall'
            foreach ($entry in Get-ChildItem -LiteralPath $uninstall -ErrorAction SilentlyContinue) {
                $value = Get-ItemProperty -LiteralPath $entry.PSPath -ErrorAction SilentlyContinue
                if ($value.DisplayName -match '(?i)generals|zero\s*hour|command.*conquer.*ultimate\s*collection') {
                    Add-Root $value.InstallLocation
                }
            }
            $steam = Get-ItemProperty -LiteralPath (Join-Path $base 'Valve\Steam') -ErrorAction SilentlyContinue
            foreach ($name in 'SteamPath','InstallPath') {
                if ($steam.$name) { $steamRoots.Add($steam.$name) }
            }
        }
        foreach ($pf in @($env:ProgramFiles, ${env:ProgramFiles(x86)}, $env:ProgramW6432) | Where-Object { $_ } | Select-Object -Unique) {
            foreach ($vendor in 'EA Games','Electronic Arts','Origin Games') { Add-Root (Join-Path $pf $vendor) }
            $steamRoots.Add((Join-Path $pf 'Steam'))
        }
        foreach ($steam in $steamRoots | Select-Object -Unique) {
            foreach ($library in Get-SteamLibraryRoots $steam) {
                Add-Root (Join-Path $library 'steamapps\common')
            }
        }
    }

    $found = [System.Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    foreach ($root in $roots | Select-Object -Unique) {
        if (!(Test-Path -LiteralPath $root -PathType Container)) { continue }
        # The registered launcher may be one directory above the actual game.
        $queue = @([pscustomobject]@{Path=$root;Depth=0})
        while ($queue.Count) {
            $entry = $queue[0]
            $queue = @($queue | Select-Object -Skip 1)
            if (Test-ZeroHourDirectory $entry.Path) {
                $resolved = (Resolve-Path -LiteralPath $entry.Path).ProviderPath.TrimEnd('\','/')
                $null = $found.Add($resolved)
                continue
            }
            if ($entry.Depth -ge 3) { continue }
            foreach ($child in Get-ChildItem -LiteralPath $entry.Path -Directory -ErrorAction SilentlyContinue) {
                if (($child.Attributes -band [IO.FileAttributes]::ReparsePoint) -and !($child.Name -match '(?i)generals|zero.?hour|command.*conquer')) { continue }
                if ($child.Name -match '(?i)generals|zero.?hour|command.*conquer|ultimate.?collection|cnc') {
                    $queue += [pscustomobject]@{Path=$child.FullName;Depth=($entry.Depth+1)}
                }
            }
        }
    }
    $found | Sort-Object
}
