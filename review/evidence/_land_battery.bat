@echo off
rem UX1 land battery runner (t_24bb7d2c) - warm build-ux1-release/Release, direct exe runs per lane hygiene rule.
cd /d "H:\AI Projects\equinox-dpeq"
set TAG=%1
if "%TAG%"=="" set TAG=land_r1
"build-ux1-release\Release\eqx-display-truth-probe.exe" . > "review\evidence\_%TAG%_eqx-display-truth-probe.txt" 2>&1
echo SUITE eqx-display-truth-probe EXITCODE %ERRORLEVEL%
