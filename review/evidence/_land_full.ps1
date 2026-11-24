# UX1 land FULL regression battery (t_24bb7d2c): warm build-ux1-release/Release,
# all tracked suites + display-truth AC battery, transcripts + exit codes.
# usage: powershell -NoProfile -File review\evidence\_land_full.ps1 -Tag land_f1
param([string]$Tag)
$root = "H:\AI Projects\equinox-dpeq"
Set-Location $root
$bin = Join-Path $root "build-ux1-release\Release"
$suites = @(
  'eqx-display-truth-probe',
  'eqx-tests',
  'eqx-gui-tests',
  'eqx-processor-tests',
  'eqx-analyzer-tests',
  'eqx-spectral-probe',
  'eqx-ag-drag-probe',
  'eqx-cd-probe',
  'eqx-d1-probe',
  'eqx-shelf-q-probe',
  'eqx-u2-probe',
  'eqx-u2b-probe',
  'eqx-u3-probe',
  'eqx-u3b-probe',
  'eqx-u4-probe',
  'eqx-u5-probe'
)
foreach ($s in $suites) {
  $exe = Join-Path $bin "$s.exe"
  if (-not (Test-Path $exe)) { Write-Output "MISSING_EXE $s"; exit 99 }
  $out = Join-Path $root "review\evidence\_${Tag}_$s.txt"
  & $exe . 2>&1 | Set-Content -Encoding UTF8 $out
  Write-Output "SUITE $s EXITCODE $LASTEXITCODE -> $out"
}
