@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0"
cl /nologo /std:c++17 /O2 /EHsc /I..\..\src\DSP probe20_final_design.cpp /Fe:probe20.exe /Fop20.obj 2>&1
probe20.exe > probe20_out.txt 2>&1
echo RUN_DONE %ERRORLEVEL%
