@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0"
cl /nologo /std:c++17 /O2 /EHsc /I..\..\src\DSP probe41_acceptance.cpp /Fe:..\..\review\q-slope-probe\probe41.exe /FoC:\Users\ngrod\AppData\Local\hermes\profiles\debugger\cache\scratch\p41.obj 2>&1
probe41.exe > probe41_out.txt 2>&1
echo RUN_DONE %ERRORLEVEL%
