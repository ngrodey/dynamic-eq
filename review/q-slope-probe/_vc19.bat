@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0"
cl /nologo /std:c++17 /O2 /EHsc /I..\..\src\DSP probe19_qfix_candidates.cpp /Fe:probe19.exe /Foprobing19.obj 2>&1
probe19.exe > probe19_out.txt 2>&1
echo RUN_DONE %ERRORLEVEL%
