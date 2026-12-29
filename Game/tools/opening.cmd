@echo off
setlocal
cd /d "%~dp0"
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
cl.exe /nologo /std:c++20 /utf-8 /EHsc /O2 /MT pictures.cpp /Fe:"%TEMP%\rcjill-pictures.exe" /Fo"%TEMP%\rcjill-pictures.obj" || exit /b 1
python -B screens.py || exit /b 1
python -B opening.py "%TEMP%\rcjill-pictures.exe"
