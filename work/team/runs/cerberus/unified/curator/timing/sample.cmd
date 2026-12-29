@echo off
setlocal
set "src=%~f1"
set "TEMP=%~f2"
cd /d "%TEMP%" || exit /b 1
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
cl.exe /nologo /std:c++20 /utf-8 /EHsc /O2 /MT /guard:cf /DUNICODE /D_UNICODE /D_WIN32_WINNT=0x0A00 /I"%src%\src" /Fo"%TEMP%\timing.obj" "%~dp0sample.cpp" user32.lib gdi32.lib gdiplus.lib winmm.lib xinput9_1_0.lib shell32.lib ole32.lib uuid.lib windowscodecs.lib bcrypt.lib /link /SUBSYSTEM:CONSOLE /OUT:"%TEMP%\sample.exe"
