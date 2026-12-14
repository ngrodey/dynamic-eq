# V4-REINSTALL battery runner (t_175977ff): full 17-suite battery on fresh
# build-v4-release/Release, suite list identical to _notchfix2_battery.ps1 /
# _fvnotchfix_truth recipe.
# usage: powershell -NoProfile -File review\evidence\_v4_reinstall_battery.ps1 -OutFile review\evidence\_v4_reinstall_bat1.txt
param([Parameter(Mandatory=$true)][string]$OutFile)
$root = "H:\AI Projects\equinox-dpeq"
Set-Location $root
$bin = Join-Path $root "build-v4-release\Release"
$suites = @(
  'eqx-tests','eqx-processor-tests','eqx-analyzer-tests','eqx-spectral-probe',
  'eqx-ag-drag-probe','eqx-cd-probe','eqx-d1-probe','eqx-shelf-q-probe',
  'eqx-display-truth-probe','eqx-u2-probe','eqx-u2b-probe','eqx-u3-probe',
  'eqx-u3b-probe','eqx-u4-probe','eqx-u5-probe','eqx-track-combo-probe','eqx-gui-tests'
)
$fail = 0
$lines = @()
$lines += "V4-REINSTALL BATTERY $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')  HEAD=$(git -C $root rev-parse HEAD)"
foreach ($s in $suites) {
  $exe = Join-Path $bin "$s.exe"
  if (-not (Test-Path $exe)) {
    $lines += "=== $s.exe MISSING_EXE"
    $fail++
    continue
  }
  $out = & $exe . 2>&1
  $code = $LASTEXITCODE
  if ($code -ne 0) { $fail++ }
  $lines += "=== $s.exe exit=$code"
  $lines += ($out | Out-String).TrimEnd() -split "`r?`n"
}
$lines += "BATTERY_SUMMARY fail_suites=$fail"
$lines | Set-Content -Encoding UTF8 (Join-Path $root $OutFile)
Write-Output "BATTERY_SUMMARY fail_suites=$fail -> $OutFile"
