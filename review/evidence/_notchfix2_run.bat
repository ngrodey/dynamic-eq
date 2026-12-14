@echo off
rem FIX-CDG battery launcher: runs _notchfix2_battery.ps1 with %1 as -OutFile
powershell -NoProfile -ExecutionPolicy Bypass -File "review\evidence\_notchfix2_battery.ps1" -OutFile %1
