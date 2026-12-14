@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0"
cl /nologo /std:c++17 /O2 /EHsc /I..\..\..\src\DSP kernfix.cpp /Fe:kernfix.exe /Fokernfix.obj 2>&1
