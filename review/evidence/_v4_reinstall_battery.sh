#!/bin/bash
# V4-REINSTALL battery runner (t_175977ff) — bash twin of _v4_reinstall_battery.ps1.
# 17-suite list identical to _notchfix2_battery.ps1 / _fvnotchfix_truth recipe.
root="H:/AI Projects/equinox-dpeq"
cd "$root" || exit 2
bin="$root/build-v4-release/Release"
out="review/evidence/_v4_reinstall_bat1.txt"
suites="eqx-tests eqx-processor-tests eqx-analyzer-tests eqx-spectral-probe eqx-ag-drag-probe eqx-cd-probe eqx-d1-probe eqx-shelf-q-probe eqx-display-truth-probe eqx-u2-probe eqx-u2b-probe eqx-u3-probe eqx-u3b-probe eqx-u4-probe eqx-u5-probe eqx-track-combo-probe eqx-gui-tests"
fail=0
echo "V4-REINSTALL BATTERY $(date '+%Y-%m-%d %H:%M:%S')  HEAD=$(git rev-parse HEAD)" > "$out"
for s in $suites; do
  exe="$bin/$s.exe"
  if [ ! -f "$exe" ]; then
    echo "=== $s.exe MISSING_EXE" >> "$out"
    fail=$((fail+1)); continue
  fi
  o=$("$exe" . 2>&1); code=$?
  if [ $code -ne 0 ]; then fail=$((fail+1)); fi
  { echo "=== $s.exe exit=$code"; printf '%s\n' "$o"; } >> "$out"
done
echo "BATTERY_SUMMARY fail_suites=$fail" >> "$out"
echo "BATTERY_SUMMARY fail_suites=$fail -> $out"
