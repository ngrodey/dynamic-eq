@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0"
cl /nologo /std:c++17 /O2 /EHsc /I..\..\src\DSP probe22_acceptance.cpp /Fe:probe22.exe /Fop22.obj 2>&1
probe22.exe > probe22_out.txt 2>&1
echo RUN_DONE %ERRORLEVEL%
