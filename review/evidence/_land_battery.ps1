# UX1 land battery runner (t_24bb7d2c): runs the full tracked-pitch-display suite
# set on warm build-ux1-release/Release, captures transcripts + exit codes.
# usage: powershell -NoProfile -File review\evidence\_land_battery.ps1 -Tag land_r1
param([string]$Tag)
$root = "H:\AI Projects\equinox-dpeq"
Set-Location $root
$bin = Join-Path $root "build-ux1-release\Release"
# Core AC suite (AC-TP1..TP8 acceptance battery)
$suites = @('eqx-display-truth-probe')
foreach ($s in $suites) {
  $exe = Join-Path $bin "$s.exe"
  if (-not (Test-Path $exe)) { Write-Output "MISSING_EXE $s"; exit 99 }
  $out = Join-Path $root "review\evidence\_${Tag}_$s.txt"
  & $exe . 2>&1 | Set-Content -Encoding UTF8 $out
  Write-Output "SUITE $s EXITCODE $LASTEXITCODE -> $out"
}
