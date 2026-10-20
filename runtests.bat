@echo off
"C:\Users\ngrod\equinox-dpeq\build\Debug\eqx-tests.exe" > "C:\Users\ngrod\equinox-dpeq\testout.txt" 2>&1
echo EXITCODE=%ERRORLEVEL%>> "C:\Users\ngrod\equinox-dpeq\testout.txt"
