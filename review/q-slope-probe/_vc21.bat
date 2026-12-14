@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0"
cl /nologo /std:c++17 /O2 /EHsc /I..\..\src\DSP probe21_acceptance.cpp /Fe:probe21.exe /Fop21.obj 2>&1
probe21.exe > probe21_out.txt 2>&1
echo RUN_DONE %ERRORLEVEL%
