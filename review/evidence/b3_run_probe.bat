@echo off
REM b3 evidence runner: runs one build/ exe with the repo root as arg, echoes exit code.
REM usage: b3_run_probe.bat <Config> <TargetExeName> <OutFile>
set REPO=C:\Users\ngrod\equinox-dpeq
"%REPO%\build\%1\%2.exe" "%REPO%" > "%REPO%\review\evidence\%3" 2>&1
echo EXITCODE=%ERRORLEVEL%>> "%REPO%\review\evidence\%3"
