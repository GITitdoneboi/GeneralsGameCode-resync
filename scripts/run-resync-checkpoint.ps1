param(
    [ValidateRange(1,2147483647)][uint32]$Frame = 30,
    [string]$Map = 'Maps\MD_USA01\MD_USA01.map',
    [ValidateRange(0,10000)][uint32]$FollowFrames = 0,
    [switch]$Baseline,
    [uint32]$TraceFrame = 0
)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$runtime = Join-Path $root 'build\runtime'
$binary = Join-Path $root 'build\resync\GeneralsMD\generalszh.exe'
if (!(Test-Path $binary)) { throw "Experimental engine not built: $binary" }
if (!(Test-Path (Join-Path $runtime 'INIZH.big'))) { throw 'Stage the owned game data in build\runtime first.' }
# This local guard is only needed because the MinGW build imports a debug DX8
# DLL. It terminates the process on every graphics call, never returns fake results.
$guard = Join-Path $runtime 'd3dx8d.dll'
if (!(Test-Path $guard)) {
    & 'C:\msys64\mingw32\bin\gcc.exe' -shared -O2 -o $guard (Join-Path $PSScriptRoot 'checkpoint-headless-dx8-guard.c')
    if ($LASTEXITCODE -ne 0) { throw 'Could not build the headless-only DX8 guard.' }
}
Copy-Item 'C:\msys64\mingw32\bin\libwinpthread-1.dll' $runtime -Force
$exe = Join-Path $runtime 'generalszh-resync.exe'
Copy-Item $binary $exe -Force
$userdata = Join-Path $root ("build\checkpoint-tests\" + (Get-Date -Format 'yyyyMMdd-HHmmss') + '-' + [Guid]::NewGuid().ToString('N').Substring(0,8))
New-Item -ItemType Directory -Force $userdata | Out-Null
$oldFrame = $env:GENERALS_RESYNC_TEST_FRAME
$oldData = $env:GENERALS_RESYNC_TEST_USERDATA
$oldMap = $env:GENERALS_RESYNC_TEST_MAP
$oldFollow = $env:GENERALS_RESYNC_TEST_FOLLOW
$oldBaseline = $env:GENERALS_RESYNC_TEST_BASELINE
$oldTrace = $env:GENERALS_RESYNC_TEST_TRACE_FRAME
$oldPath = $env:PATH
try {
    $env:GENERALS_RESYNC_TEST_FRAME = "$Frame"
    $env:GENERALS_RESYNC_TEST_USERDATA = $userdata
    $env:GENERALS_RESYNC_TEST_MAP = $Map
    $env:GENERALS_RESYNC_TEST_FOLLOW = "$FollowFrames"
    $env:GENERALS_RESYNC_TEST_BASELINE = if ($Baseline) {"1"} else {$null}
    $env:GENERALS_RESYNC_TEST_TRACE_FRAME = "$TraceFrame"
    $env:PATH = 'C:\msys64\mingw32\bin;' + $oldPath
    $mode = '-headless'
    $arguments = $mode + ' -useCwd'
    Write-Output "Runtime: $runtime"
    Write-Output "Results: $userdata"
    Write-Output "Arguments: $arguments; map: $Map; frame: $Frame"
    $p = Start-Process -FilePath $exe -WorkingDirectory $runtime -ArgumentList $arguments -PassThru -RedirectStandardOutput (Join-Path $userdata 'stdout.txt') -RedirectStandardError (Join-Path $userdata 'stderr.txt')
    if (!$p.WaitForExit([Math]::Max(120000,($FollowFrames+90)*1000/10))) {
        Stop-Process -Id $p.Id -Force
        throw "Checkpoint probe timed out. Inspect $userdata"
    }
    Write-Output "Engine exit code: $($p.ExitCode)"
    $result = Join-Path $userdata 'checkpoint-result.txt'
    if (!(Test-Path $result)) { throw "Probe did not reach frame $Frame. Inspect $userdata" }
    Get-Content $result
        $resultText = Get-Content $result -Raw
    $passed = if ($Baseline) { $resultText -match 'BASELINE_READY' } else { $resultText -match 'ROUNDTRIP_PASS' }
    if ($FollowFrames -gt 0) { $passed = $passed -and ($resultText -match 'FOLLOWUP_COMPLETE') }
    if ($passed) { exit 0 }
    exit 2
} finally {
    $env:GENERALS_RESYNC_TEST_FRAME = $oldFrame
    $env:GENERALS_RESYNC_TEST_USERDATA = $oldData
    $env:GENERALS_RESYNC_TEST_MAP = $oldMap
    $env:GENERALS_RESYNC_TEST_FOLLOW = $oldFollow
    $env:GENERALS_RESYNC_TEST_BASELINE = $oldBaseline
    $env:GENERALS_RESYNC_TEST_TRACE_FRAME = $oldTrace
    $env:PATH = $oldPath
}
