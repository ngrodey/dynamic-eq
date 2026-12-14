@echo off
rem UX2 (t_df5cb334) full battery runner - warm build-ux2-release/Release, direct exe runs per lane hygiene rule.
rem AC-PT10: full existing battery incl. eqx-u4-probe, unmodified, + new eqx-track-combo-probe.
setlocal enabledelayedexpansion
cd /d "H:\AI Projects\equinox-dpeq"
set TAG=%1
if "%TAG%"=="" set TAG=ux2_r1
for %%S in (eqx-tests eqx-analyzer-tests eqx-processor-tests eqx-gui-tests eqx-spectral-probe eqx-d1-probe eqx-ag-drag-probe eqx-cd-probe eqx-shelf-q-probe eqx-u2-probe eqx-u2b-probe eqx-u3-probe eqx-u3b-probe eqx-u4-probe eqx-u5-probe eqx-display-truth-probe eqx-track-combo-probe) do (
  "build-ux2-release\Release\%%S.exe" . > "review\evidence\_%TAG%%%S.txt" 2>&1
  echo SUITE %%S EXITCODE !ERRORLEVEL!
)
