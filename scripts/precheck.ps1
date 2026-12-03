# The Windows half of a benchmark slot's preconditions (PROTOCOL.md section 6.6): total CPU use
# averaged over 60 one-second samples of typeperf below 10.00%, and mains power. Values are compared
# as integers in hundredths of a percent. scripts/precheck.sh reads the file this writes.
# Usage: pwsh -NoProfile -File scripts/precheck.ps1 -Out PATH [-Samples 60]
# Exit status: 0 both checks pass, 1 a check fails, 2 typeperf gave too few samples.
param(
    [Parameter(Mandatory = $true)][string]$Out,
    [int]$Samples = 60
)
$ErrorActionPreference = 'Stop'

$start = (Get-Date).ToUniversalTime().ToString('yyyy-MM-ddTHH:mm:ssZ')
$lines = typeperf '\Processor(_Total)\% Processor Time' -si 1 -sc $Samples
$hundredths = @()
foreach ($line in $lines) {
    # Data lines are "time","value"; the value is read as text so that no rounding enters.
    if ($line -match '^"[^"]+","(\d+)(?:[.,](\d*))?"$') {
        $fraction = ($Matches[2] + '00').Substring(0, 2)
        $hundredths += [int64]$Matches[1] * 100 + [int64]$fraction
    }
}
$n = $hundredths.Count
$sum = [int64]0
foreach ($v in $hundredths) { $sum += $v }
$cpuPass = $n -ge ($Samples - 1) -and $sum -lt [int64]1000 * $n

# BatteryStatus 1 is discharging; any other value, or no battery, is mains power.
$battery = @(Get-CimInstance -ClassName Win32_Battery)
$statuses = @($battery | ForEach-Object { $_.BatteryStatus })
$powerPass = -not ($statuses -contains 1)

$end = (Get-Date).ToUniversalTime().ToString('yyyy-MM-ddTHH:mm:ssZ')
$report = @(
    "windows precheck"
    "start_utc: $start"
    "utc: $end"
    "cpu samples: $n of $Samples"
    "cpu sum hundredths: $sum (pass below $([int64]1000 * $n))"
    "cpu: $(if ($cpuPass) { 'PASS' } else { 'FAIL' })"
    "battery status: $(if ($statuses.Count -eq 0) { 'no battery' } else { $statuses -join ',' })"
    "power: $(if ($powerPass) { 'PASS' } else { 'FAIL' })"
    "result: $(if ($cpuPass -and $powerPass) { 'PASS' } else { 'FAIL' })"
)
[System.IO.File]::WriteAllLines($Out, [string[]]$report)
$report | Write-Output
if ($n -lt $Samples - 1) { exit 2 }
if ($cpuPass -and $powerPass) { exit 0 }
exit 1
