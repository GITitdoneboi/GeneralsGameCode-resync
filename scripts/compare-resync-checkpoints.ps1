param(
    [ValidateRange(1,2147483647)][uint32]$Frame = 120,
    [ValidateRange(1,10000)][uint32]$FollowFrames = 300,
    [string]$Map = 'Maps\MD_USA01\MD_USA01.map',
    [uint32]$TraceFrame = 0
)
$ErrorActionPreference = 'Stop'
$runner = Join-Path $PSScriptRoot 'run-resync-checkpoint.ps1'
function Run-Checkpoint([bool]$Baseline) {
    $arguments = @('-NoProfile','-ExecutionPolicy','Bypass','-File',$runner,'-Frame',"$Frame",'-FollowFrames',"$FollowFrames",'-Map',$Map,'-TraceFrame',"$TraceFrame")
    if ($Baseline) { $arguments += '-Baseline' }
    $output = & powershell.exe @arguments
    $code = $LASTEXITCODE
    $output | ForEach-Object { Write-Host $_ }
    $resultLine = $output | Where-Object { $_ -like 'Results: *' } | Select-Object -Last 1
    if ($code -ne 0 -or !$resultLine) { throw "Checkpoint run failed (baseline=$Baseline, code=$code)." }
    $resultLine.Substring('Results: '.Length)
}
$control = Run-Checkpoint $true
$restored = Run-Checkpoint $false
$expected = [int]$FollowFrames + 1
$a = @(Get-Content (Join-Path $control 'checkpoint-frames.txt'))
$b = @(Get-Content (Join-Path $restored 'checkpoint-frames.txt'))
if ($a.Count -ne $expected -or $b.Count -ne $expected) {
    throw "Unexpected frame counts: control=$($a.Count), restored=$($b.Count), expected=$expected."
}
for ($i=0; $i -lt $expected; $i++) {
    if ($a[$i] -ne $b[$i]) {
        Write-Host "CONSISTENCY_DIVERGED at frame $($Frame+$i)"
        Write-Host "Control:  $($a[$i])"
        Write-Host "Restored: $($b[$i])"
        exit 2
    }
}
Write-Host "CONSISTENCY_PASS: $expected identical frame and RNG checksums, frames $Frame-$($Frame+$FollowFrames)."
exit 0
