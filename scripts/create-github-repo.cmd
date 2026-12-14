@echo off
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0create-github-repo.ps1" %*
